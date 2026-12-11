#include <Arduino.h>
#include <M5Unified.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <WebSocketsClient.h>
#include <ArduinoJson.h>
#include <PubSubClient.h>
#include <time.h>

WiFiClientSecure camNet;
WebSocketsClient ws;
String cfgIp, cfgCode, cfgSerial;
String cfgSsid, cfgPass, cfgSsid2, cfgPass2;
String cfgRelayUrl, cfgRelayToken;
#include "setup_portal.h"
int SCR_W;
bool relay=false;
uint8_t* frame;
unsigned long frames=0;
WiFiClientSecure mqttNet;
PubSubClient mqtt(mqttNet);
String topic;
bool panel = false;
String state;
int pct = -1, minutes = -1, nozzle = -1;
unsigned long updated = 0, nextPaint = 0;

String filename, gcodeFile, lastState;
uint32_t errorCode = 0;
bool faultReported = false;
bool jobActive(const String& value){
  return value=="RUNNING" || value=="PREPARE" || value=="PAUSE" || value=="PAUSED";
}
enum SoundEvent { Finished, Fault };
QueueHandle_t sounds, keyEvents;
TaskHandle_t audioTask;
void playAlerts(void*){
  constexpr int tune[] = {523,659,784,988,880,784,659,587,523,659,784,1047,
                          988,880,784,659,698,880,1047,880,784,659,587,523};
  bool playing=false, alarm=false;
  uint32_t start=0, lastStep=UINT32_MAX;
  uint32_t heldSince=0;
  for(;;){
    if(digitalRead(12)==LOW){
      if(!heldSince) heldSince=millis();
      if(millis()-heldSince>=10000){ Preferences prefs; if(prefs.begin("p1s-monitor",false) && prefs.putBool("setup",true)){prefs.end(); ESP.restart();} heldSince=millis(); }
    }else heldSince=0;
    SoundEvent event;
    while(xQueueReceive(sounds,&event,0)==pdTRUE){
      if(playing && alarm && event==Finished) continue;
      alarm=event==Fault;
      playing=true;
      start=millis();
      lastStep=UINT32_MAX;
    }
    if(ulTaskNotifyTake(pdTRUE,0)){
      if(playing){
        M5.Speaker.stop();
        playing=false;
        Serial.println("Uyari onaylandi");
      }else{
        uint8_t key=1;
        xQueueSend(keyEvents,&key,0);
      }
    }
    if(playing){
      uint32_t t=millis()-start;
      if(!alarm && t>=60000){M5.Speaker.stop(); playing=false;}
      else if(!alarm || t%120000<60000){
        unsigned beat=alarm?500:375, step=t/beat;
        if(step!=lastStep){
          lastStep=step;
          M5.Speaker.tone(alarm?(step%2?880:1175):tune[step%24],beat*4/5,0);
        }
      }
    }
    delay(10);
  }
}

void ingest(JsonVariantConst p, bool remote){
  if(p.isNull()) return;
  auto field = [&](const char* lan, const char* wan){return p[remote ? wan : lan];};
  auto st = field("gcode_state","state");
  if(st.is<const char*>()) state = st.as<const char*>();
  auto pc = field("mc_percent","pct"), rem = field("mc_remaining_time","rem"), temp = field("nozzle_temper","noz");
  if(!pc.isNull()) pct = pc.as<int>();
  if(!rem.isNull()) minutes = rem.as<int>();
  if(!temp.isNull()) nozzle = lround(temp.as<float>());
  if(jobActive(state) && !jobActive(lastState) && st.is<const char*>()){
    filename=""; gcodeFile="";
  }
  auto name=field("subtask_name","file");
  if(name.is<const char*>()) filename=name.as<String>();
  if(p["gcode_file"].is<const char*>()) gcodeFile=p["gcode_file"].as<String>();
  auto err=field("print_error","err");
  if(!err.isNull()) errorCode=err.as<uint32_t>();
  bool fault=state=="FAILED" || errorCode!=0;
  SoundEvent event=Fault;
  if(fault && !faultReported) xQueueSend(sounds,&event,0);
  faultReported=fault;
  if(state=="FINISH" && jobActive(lastState)){
    event=Finished;
    if(!fault) xQueueSend(sounds,&event,0);
  }
  if(st.is<const char*>()) lastState=state;
  if(!updated) Serial.println("Baski verisi alindi");
  updated = millis();
}

// StickS3 KEY1 and KEY2 are active low. Latch short taps during JPEG decoding.
constexpr uint8_t panelKeys[] = {11, 12};

void IRAM_ATTR capturePress(){
  static uint32_t previous = 0;
  uint32_t tick = xTaskGetTickCountFromISR();
  if(tick - previous < pdMS_TO_TICKS(100)) return;
  previous = tick;
  vTaskNotifyGiveFromISR(audioTask,nullptr);
}
M5Canvas info(&M5.Display);

void servicePanel(){
  uint8_t press;
  if(xQueueReceive(keyEvents, &press, 0) == pdTRUE){
    panel = !panel;
    Serial.println(panel ? "Bilgi ekrani" : "Kamera ekrani");
    M5.Display.fillScreen(0);
    frames = 0;
    nextPaint = 0;
  }
  if(!panel || (int32_t)(millis()-nextPaint)<0) return;
  nextPaint = millis()+1000;

  bool live = updated && millis()-updated<90000;
  String progress = live && pct>=0 ? String(pct)+"%" : "--";
  String remaining = live && minutes>=0 ? String(minutes/60)+"sa "+String(minutes%60)+"dk" : "--";
  char eta[8]="--";
  time_t now = time(nullptr);
  if(live && minutes>=0 && now>1700000000 && (state=="RUNNING" || state=="PREPARE")){
    now += minutes*60;
    struct tm local;
    localtime_r(&now,&local);
    strftime(eta,sizeof eta,"%H:%M",&local);
  }
  int w = info.width(), h = info.height();
  bool idle = live && state == "IDLE";
  bool paused = state == "PAUSE" || state == "PAUSED";
  bool cancelled = state == "CANCELLED" || state == "CANCELED";
  bool interrupted = paused || cancelled || state == "FAILED";
  info.fillScreen(idle ? 0xF7C843U : 0x102123U);
  if(live && !idle && pct >= 0)
    info.fillRect(0, 0, w * constrain(pct, 0, 100) / 100, h,
                  interrupted ? 0xB12E37U : 0x087044U);

  String label = live && state.length() ? state : "Veri bekleniyor";
  if(state == "RUNNING" && live) label = "Baskida";
  if(state == "FINISH" && live) label = "Tamamlandi";
  if(paused && live) label = "Duraklatildi";
  if(cancelled && live) label = "Iptal edildi";
  if(state == "FAILED" && live) label = "Baski hatasi";
  if(idle){
    label = "Yazici hazir";
    progress = "Bosta";
    remaining = "--";
  }
  info.setTextDatum(middle_center);
  info.setTextColor(idle ? TFT_BLACK : TFT_WHITE);
  String title = live && !idle ? (filename.length()?filename:gcodeFile) : "";
  if(title.length()==0) title="Bambu Lab";
  info.setFont(&fonts::FreeSansBold9pt7b);
  int tw=info.textWidth(title);
  if(tw>w-6){
    info.setTextDatum(middle_left);
    int offset=(millis()/45)%(tw+32);
    info.drawString(title,4-offset,10);
    info.drawString(title,4-offset+tw+32,10);
    info.setTextDatum(middle_center);
    nextPaint=millis()+80;
  }else info.drawString(title,w/2,10);
  String temperature = live && nozzle >= 0 ? String(nozzle) + " C" : "--";
  info.setFont(&fonts::Font2);
  info.drawString(label + "   |   Nozul " + temperature, w/2, 31);
  info.setFont(&fonts::FreeSansBold18pt7b);
  info.drawString(progress, w/2, 57);
  info.setFont(&fonts::Font2);
  info.drawString("Kalan sure", w/4, 86);
  info.drawString("Tahmini bitis", 3*w/4, 86);
  info.setFont(&fonts::FreeSansBold12pt7b);
  if(info.textWidth(remaining) > w/2-4) info.setFont(&fonts::FreeSansBold9pt7b);
  info.drawString(remaining, w/4, 113);
  info.setFont(&fonts::FreeSansBold12pt7b);
  info.drawString(eta, 3*w/4, 113);
  info.pushSprite(0, 0);
}
void serviceMqtt(){
  static unsigned long attempt=0;
  if(!mqtt.connected() && (!attempt || millis()-attempt>6000)){
    attempt=millis();
    if(mqtt.connect(("stick-"+String((uint32_t)ESP.getEfuseMac(),HEX)).c_str(),"bblp",cfgCode.c_str())){
      mqtt.subscribe((topic+"/report").c_str());
      mqtt.publish((topic+"/request").c_str(),R"({"pushing":{"sequence_id":"0","command":"pushall"}})");
    }
  }
  mqtt.loop();
}
void status(const char* message){
  Serial.println(message);
  if(panel) return;
  M5.Display.fillScreen(0);
  M5.Display.setCursor(4,8);
  M5.Display.print(message);
}
void drawFrame(const uint8_t* data,size_t size){
  if(panel) return;
  // Read JPEG dimensions from its start-of-frame segment.
  size_t pos=2;
  while(pos+9<size && data[pos]==0xff){
    uint8_t marker=data[pos+1];
    size_t len=(data[pos+2]<<8)|data[pos+3];
    if(len<2 || pos+2+len>size) return;
    if(marker==0xc0 || marker==0xc2){
      int h=(data[pos+5]<<8)|data[pos+6], w=(data[pos+7]<<8)|data[pos+8];
      if(!w || !h) return;
      float scale=std::min(float(SCR_W)/w,float(M5.Display.height())/h);
      if(!frames) M5.Display.fillScreen(0);
      if(M5.Display.drawJpg(data,size,(SCR_W-int(w*scale))/2,(M5.Display.height()-int(h*scale))/2,0,0,0,0,scale,scale)){
        if(++frames%30==1) Serial.println("JPEG OK");
      }
      return;
    }
    pos+=2+len;
  }
}
void onWs(WStype_t type,uint8_t* data,size_t len){
  if(type==WStype_TEXT){
    JsonDocument doc;
    if(!deserializeJson(doc,data,len) && doc["mqtt"].as<bool>()) ingest(doc.as<JsonVariantConst>(),true);
  }
  if(type==WStype_BIN) drawFrame(data,len);
  if(type==WStype_DISCONNECTED){frames=0;status("Aktarici bekleniyor");}
}
static bool readExact(WiFiClientSecure& c, uint8_t* dst, size_t n, uint32_t timeoutMs) {
  size_t got = 0;
  unsigned long t0 = millis();
  while (got < n) {
    servicePanel();
    if (!c.connected()) return false;
    int avail = c.available();
    if (avail > 0) {
      int r = c.read(dst ? dst + got : nullptr, min((size_t)avail, n - got));
      if (r > 0) { got += r; t0 = millis(); continue; }
    }
    if (millis() - t0 > timeoutMs) return false;
    vTaskDelay(1);
  }
  return true;
}

static void put32(uint8_t* p, uint32_t v) { p[0]=v; p[1]=v>>8; p[2]=v>>16; p[3]=v>>24; }

bool camConnect() {
  camNet.setInsecure();
  camNet.setTimeout(10);
  Serial.println("Kamera baglaniyor...");
  if (!camNet.connect(cfgIp.c_str(), 6000)) { Serial.println("Kamera baglanamadi"); return false; }
  uint8_t auth[80] = {0};
  put32(auth + 0, 0x40);
  put32(auth + 4, 0x3000);
  strncpy((char*)auth + 16, "bblp", 32);
  strncpy((char*)auth + 48, cfgCode.c_str(), 32);
  camNet.write(auth, sizeof(auth));
  Serial.println("Kamera baglandi");
  return true;
}
bool startRelay() {
  // https://host:port/yol  ->  parçala
  String u = cfgRelayUrl;
  bool tls = u.startsWith("https://");
  u.replace("https://", ""); u.replace("http://", "");
  int slash = u.indexOf('/');
  String hostPort = slash < 0 ? u : u.substring(0, slash);
  String path = slash < 0 ? "" : u.substring(slash);
  if (path.endsWith("/")) path.remove(path.length() - 1);
  int colon = hostPort.indexOf(':');
  String host = colon < 0 ? hostPort : hostPort.substring(0, colon);
  uint16_t port = colon < 0 ? (tls ? 443 : 80) : hostPort.substring(colon + 1).toInt();
  if (host.isEmpty()) return false;
  String url = path + "/ws?w=" + String(SCR_W) + "&token=" + cfgRelayToken;
  Serial.printf("Aktarici: %s:%u%s\n", host.c_str(), port, path.c_str());
  if (tls) ws.beginSSL(host.c_str(), port, url.c_str());
  else     ws.begin(host.c_str(), port, url.c_str());
  ws.onEvent(onWs);
  ws.setReconnectInterval(5000);
  ws.enableHeartbeat(15000, 5000, 2);
  return true;
}

bool connectWifi(uint32_t perNetMs) {
  struct { String* ssid; String* pass; } nets[] = {{&cfgSsid, &cfgPass}, {&cfgSsid2, &cfgPass2}};
  for (auto& n : nets) {
    if (n.ssid->isEmpty()) continue;
#ifdef TEST_SKIP_HOME
    if (n.ssid == &cfgSsid) continue;            // test: ev ağını atla
#endif
    Serial.printf("WiFi deneniyor: %s\n", n.ssid->c_str());
    WiFi.disconnect();
    WiFi.begin(n.ssid->c_str(), n.pass->c_str());
    unsigned long t0 = millis();
    while (WiFi.status() != WL_CONNECTED && millis() - t0 < perNetMs) {
      delay(250);
    }
    if (WiFi.status() == WL_CONNECTED) return true;
  }
  return false;
}
void setup(){
  M5.begin(M5.config());
  Serial.begin(115200);
  M5.Display.setRotation(1);
  if(M5.Display.width()<M5.Display.height()) M5.Display.setRotation(0);
  SCR_W=M5.Display.width();
  auto& lcd = M5.Display;
  lcd.fillScreen(0x102421U);
  lcd.setTextColor(0xA0EDBCU);
  lcd.setTextDatum(middle_center);
  lcd.setFont(&fonts::FreeSansBold18pt7b);
  lcd.drawString("ugurozer.ai", SCR_W/2, lcd.height()/2);
  delay(1500);
  lcd.setFont(&fonts::Font0);
  lcd.setTextDatum(top_left);
  lcd.setTextColor(TFT_WHITE,TFT_BLACK);
  M5.Display.setTextSize(2);
  loadSettings();
  Preferences flags;
  flags.begin("p1s-monitor",false);
  bool requested=flags.getBool("setup",false);
  if(requested) flags.remove("setup");
  flags.end();
  if(requested || cfgSsid.isEmpty() || cfgCode.isEmpty()) runPortal();
  topic="device/"+cfgSerial;
  pinMode(12,INPUT_PULLUP);
  M5.Mic.end();
  M5.Speaker.begin();
  M5.Speaker.setVolume(190);
  sounds=xQueueCreate(8,sizeof(SoundEvent));
  keyEvents=xQueueCreate(4,sizeof(uint8_t));
  xTaskCreate(playAlerts,"printer_audio",4096,nullptr,2,&audioTask);
  for(auto pin : panelKeys){
    pinMode(pin, INPUT_PULLUP);
    attachInterrupt(pin, capturePress, FALLING);
  }
  info.setPsram(true);
  info.setColorDepth(16);
  info.createSprite(SCR_W, M5.Display.height());
  frame=(uint8_t*)ps_malloc(1000000);
  WiFi.mode(WIFI_STA);
  mqttNet.setInsecure();
  mqtt.setServer(cfgIp.c_str(),8883);
  mqtt.setBufferSize(16384);
  mqtt.setCallback([](char*,byte* data,unsigned len){
    JsonDocument doc;
    if(!deserializeJson(doc,data,len)) ingest(doc["print"],false);
  });
}
void loop(){
  servicePanel();
  if(WiFi.status()!=WL_CONNECTED){
    updated=0; state=""; pct=minutes=nozzle=-1;
    mqtt.disconnect(); ws.disconnect(); camNet.stop(); frames=0;
    status("WiFi araniyor");
    if(!connectWifi(12000)) return;
    configTzTime("TRT-3","pool.ntp.org","time.google.com");
    relay=WiFi.SSID()!=cfgSsid && cfgRelayUrl.length();
    status(relay?"Aktarici bekleniyor":"Yazici bekleniyor");
    if(relay) startRelay();
  }
  if(relay){ws.loop();delay(1);return;}
  serviceMqtt();
  if(!frame){status("PSRAM hatasi");delay(3000);return;}
  if(!camNet.connected()){
    static unsigned long attempt=0;
    if(attempt && millis()-attempt<3000){delay(2);return;}
    attempt=millis();
    frames=0;
    if(!camConnect()){status("Yazici bekleniyor");return;}
  }
  uint8_t hdr[16];
  if(readExact(camNet,hdr,16,12000)){
    uint32_t n; memcpy(&n,hdr,4);
    if(n && n<=1000000 && readExact(camNet,frame,n,6000)){drawFrame(frame,n);return;}
  }
  camNet.stop();
}
