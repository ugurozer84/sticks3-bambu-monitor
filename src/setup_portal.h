#pragma once
#include <Preferences.h>
#include <DNSServer.h>
#include <WebServer.h>

const char* const settingsKeys[] = {"ssid","pass","ssid2","pass2","ip","serial","code","relay","token"};
String* const settingsValues[] = {&cfgSsid,&cfgPass,&cfgSsid2,&cfgPass2,&cfgIp,&cfgSerial,&cfgCode,&cfgRelayUrl,&cfgRelayToken};

bool saveSettings(JsonDocument& doc){
  String data;
  serializeJson(doc,data);
  Preferences prefs;
  if(!prefs.begin("p1s-monitor",false)) return false;
  return prefs.putString("settings",data)==data.length();
}

void loadSettings(){
  Preferences prefs;
  String data;
  if(prefs.begin("p1s-monitor",true)) data=prefs.getString("settings");
  prefs.end();
  JsonDocument doc;
  if(data.length() && !deserializeJson(doc,data)){
    for(size_t i=0;i<9;i++) *settingsValues[i]=doc[settingsKeys[i]].as<String>();

  }
}

const char setupPage[] PROGMEM=R"PAGE(<!doctype html><html lang="en"><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1"><title>StickS3 · Setup</title><style>
*{box-sizing:border-box}body{margin:0;background:#102421;color:#f2faf6;font:16px system-ui}main{max-width:440px;margin:auto;padding:28px 18px}h1{margin:0 0 24px;font-size:32px}fieldset{background:#18332e;border:1px solid #39524a;border-radius:16px;margin:0 0 20px;padding:14px 16px 18px}legend{font-weight:700;color:#a0edbc}label{display:block;margin-top:12px}input{width:100%;margin-top:5px;border:1px solid #668078;border-radius:8px;padding:11px;background:#102421;color:white;font:inherit}button{width:100%;border:0;border-radius:12px;background:#a0edbc;color:#102421;padding:15px;font:bold 16px system-ui}small{color:#c0d1ca}
</style><main><h1>Connect your StickS3</h1><form method="post" action="/save"><input type="hidden" name="nonce" value="@NONCE@"><fieldset><legend>Home network</legend>
<label>Wi-Fi name<input required maxlength="32" name="ssid" value="@SSID@"></label><label>Wi-Fi password<input type="password" name="pass" maxlength="63"></label><small>For the same network, leave blank to keep the saved password.</small></fieldset>
<fieldset><legend>Bambu Lab printer</legend><small>P1S · P1P · A1 · A1 mini</small><label>Printer IP address<input required name="ip" inputmode="decimal" value="@IP@"></label><label>Printer serial number<input required name="serial" maxlength="32" value="@SERIAL@"></label><label>LAN access code<input type="password" name="code" maxlength="8"></label><small>For the same printer, leave blank to keep the saved code.</small></fieldset>
<fieldset><legend>Second Wi-Fi network (optional)</legend><label>Wi-Fi name<input name="ssid2" maxlength="32" value="@SSID2@"></label><label>Wi-Fi password<input type="password" name="pass2" maxlength="63"></label></fieldset>
<button>Save and restart</button></form></main></html>)PAGE";

String htmlValue(String value){
  value.replace("&","&amp;"); value.replace("\"","&quot;"); value.replace("<","&lt;"); value.replace(">","&gt;");
  return value;
}

void runPortal(){
  WiFi.mode(WIFI_AP);
  char name[24],password[16],nonce[18];
  snprintf(name,sizeof(name),"StickS3-%04X",(unsigned)(ESP.getEfuseMac()&0xffff));
  snprintf(password,sizeof(password),"%08X%04X",esp_random(),esp_random()&0xffff);
  snprintf(nonce,sizeof(nonce),"%08X%08X",esp_random(),esp_random());
  if(!WiFi.softAP(name,password)){delay(1000);ESP.restart();}
  auto& lcd=M5.Display;
  lcd.fillScreen(TFT_WHITE);
  String qr=String("WIFI:T:WPA;S:")+name+";P:"+password+";;";
  lcd.qrcode(qr.c_str(),4,4,127,4,true);
  lcd.setTextColor(TFT_BLACK,TFT_WHITE);
  lcd.setTextSize(1);
  lcd.setCursor(138,26); lcd.print("Wi-Fi setup");
  lcd.setCursor(138,49); lcd.print("Scan QR code");
  lcd.setCursor(138,79); lcd.print("192.168.4.1");
  DNSServer dns;
  dns.start(53,"*",WiFi.softAPIP());
  WebServer http(80);
  uint32_t restartAt=0;
  http.on("/",HTTP_GET,[&](){
    String page=FPSTR(setupPage);
    page.replace("@NONCE@",nonce); page.replace("@IP@",htmlValue(cfgIp));
    page.replace("@SERIAL@",htmlValue(cfgSerial)); page.replace("@SSID2@",htmlValue(cfgSsid2)); page.replace("@SSID@",htmlValue(cfgSsid));
    http.sendHeader("Cache-Control","no-store"); http.send(200,"text/html; charset=utf-8",page);
  });
  http.on("/save",HTTP_POST,[&](){
    if(http.arg("nonce")!=nonce){http.send(403,"text/plain","Reopen the setup form.");return;}
    JsonDocument doc;
    for(size_t i=0;i<9;i++) doc[settingsKeys[i]]=*settingsValues[i];
    for(auto key:{"ssid","ssid2","ip","serial"}) doc[key]=http.arg(key);
    String serial=http.arg("serial"); serial.trim(); serial.toUpperCase(); doc["serial"]=serial;
    String pass=http.arg("pass"),pass2=http.arg("pass2"),code=http.arg("code");
    if(pass.isEmpty() && http.arg("ssid")==cfgSsid) pass=cfgPass;
    if(pass2.isEmpty() && http.arg("ssid2")==cfgSsid2) pass2=cfgPass2;
    if(code.isEmpty() && serial==cfgSerial) code=cfgCode;
    IPAddress ip;
    if(!http.arg("ssid").length() || http.arg("ssid").length()>32 || http.arg("ssid2").length()>32 ||
       !ip.fromString(http.arg("ip")) || !serial.length() || serial.length()>32 || code.length()!=8 ||
       pass.length()>63 || pass2.length()>63){
      http.send(400,"text/plain; charset=utf-8","Go back and check the network name, printer IP, serial number and eight-character LAN code.");return;
    }
    doc["pass"]=pass; doc["pass2"]=pass2; doc["code"]=code;
    if(!saveSettings(doc)){http.send(500,"text/plain","Could not save settings.");return;}
    http.send(200,"text/plain; charset=utf-8","Settings saved. Your StickS3 is restarting.");
    restartAt=millis()+800;
  });
  http.onNotFound([&](){http.sendHeader("Location","http://192.168.4.1/");http.send(302);});
  http.begin();
  while(!restartAt || (int32_t)(millis()-restartAt)<0){dns.processNextRequest();http.handleClient();delay(2);}
  ESP.restart();
}
