# StickS3 Bambu Monitor

[English](README.md) · Türkçe

M5Stack StickS3 (K150) üzerinde Bambu Lab yazıcının yerel kamera görüntüsünü ve baskı durumunu izler.

## Uyumluluk

P1S üzerinde kamera ve MQTT durum verisi doğrulandı. Firmware, kamerayla donatılmış P1P, A1 ve A1 mini için de aynı TLS/JPEG kamera (TCP 6000) ve MQTT (TCP 8883) bağlantısını kullanır. Bu üç model fiziksel cihazda henüz test edilmedi. Yazıcının yerel erişime izin vermesi gerekir. RTSPS/H.264 kamera kullanan modeller için doğrudan görüntü desteği yoktur.

## Kurulum

PlatformIO ile proje klasöründe `pio run -t upload` çalıştır. İlk açılışta veya yan tuşa 10 saniye basılı tuttuğunda StickS3 bir kurulum ağı açar. Telefon kamerasıyla QR kodu okut ve bu ağa katıl. Form açılmazsa tarayıcıya `http://192.168.4.1` yaz.

Ev ağının adını ve parolasını, yazıcının yerel IPv4 adresini, seri numarasını ve sekiz karakterli LAN erişim kodunu gir. İsteğe bağlı ikinci bir Wi-Fi ağı tanımlayabilirsin. Yerel bağlantı için kartın bulunduğu ağdan yazıcıya erişilebilmesi gerekir. Kaydettiğinde kart yeniden başlar. Ayarlar kartın NVS belleğinde saklanır. Elektrik kesintilerinden sonra yazıcı adresini korumak için yönlendiricide DHCP rezervasyonu kullan.

## Kullanım

Kısa tuş basışı kamera ile baskı bilgileri arasında geçiş yapar. Bilgi ekranı dosya adını, ilerlemeyi, kalan süreyi, Türkiye saatiyle tahmini bitişi ve nozul sıcaklığını gösterir. Saat eşitlemesi için internet gerekir. Hata alarmı bir dakika çalar ve bir dakika susar. Tuşa basınca onaylanır. Baskı tamamlandığında bir dakikalık melodi çalar.

## Ekran ve sesler

- Açılışta **ugurozer.ai** imzası görünür. Kamera görünümünde JPEG kareler ekranın en-boy oranı korunarak çizilir.
- Ön veya yan tuşa kısa basarak bilgi ekranını aç. En üstte baskı dosyasının adı yer alır. Uzun adlar kaydırılır. Altında baskı durumu, nozul sıcaklığı, tamamlanan yüzde, kalan süre ve tahmini bitiş saati görünür.
- Yeşil arka plan soldan sağa baskı yüzdesi kadar dolar. Duraklama, iptal veya başarısız baskıda dolgu kırmızı olur. Yazıcı boşta olduğunu bildirdiğinde tüm ekran sarıya döner.
- Saat eşitlenene kadar tahmini bitiş alanı iki çizgi gösterir. Yazıcıdan 90 saniye boyunca durum güncellemesi gelmezse panel canlı değerleri beklemeye alır.
- Yazıcı hata kodu veya başarısız baskı bildirdiğinde hoparlör bir dakika alarm verir, bir dakika susar ve bu döngüyü onaya kadar sürdürür. Sessiz arada da kısa tuş basışı alarmı onaylar. Aynı bildirimin tekrar gelmesi onaylanmış alarmı yeniden başlatmaz.
- İzlenen bir baskı tamamlandığında bir dakikalık melodi bir kez çalar. Kısa basış melodiyi erken bitirir. Sesli uyarılar ayrı bir görevde çalışır.
- Wi-Fi kesilirse kart kayıtlı ağları sırayla dener. Kamera ve baskı durumu için ayrı bağlantılar kurar. Önceden tanımlanmış bir WebSocket aktarıcısı olan kurulumlarda ikinci ağ üzerinden aktarıcıya bağlanabilir. Kurulum formu aktarıcı tanımlamaz.

## Kurulum ekranı ve veri saklama

QR kod, her kurulum oturumunda üretilen geçici Wi-Fi parolasını içerir. Mobil form doğrudan StickS3 üzerinde çalışır. Aynı ağı veya yazıcıyı düzenlerken parola ya da LAN kodunu boş bırakmak mevcut değeri korur. Yazıcı saat tahmini için ağ saatini, kamera ve telemetri için yerel bağlantıyı kullanır. TLS bağlantısında yazıcı sertifikası doğrulanmadığı için cihazı güvendiğin yerel ağda kullan.

**Geliştirici:** ugurozer.ai

## Cihaz üzerinde

![P1S kamera görüntüsü](docs/images/live-camera.jpg)

![Baskı yüzde 24, kalan süre 42 dakika ve tahmini bitiş 18.21](docs/images/print-status.jpg)

Fotoğraflar önceki Türkçe sürümden. Güncel firmware ve kurulum formu İngilizce.
