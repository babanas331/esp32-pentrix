# ESP32 Pentrix: kendin yap çok modüllü el cihazı

[English](README.md) | **Türkçe**

<p align="center"><img src="docs/pentrix-front.jpg" height="420"> <img src="docs/pentrix-wiring.jpg" height="420"></p>
<p align="center"><i>Bitmiş cihaz (solda) ve kabloları açıkta ilk masa testi (sağda).</i></p>

<p align="center"><img src="docs/wiring.png" width="760"></p>

<p align="center"><b>Ucuz ve kolay bulunan modüllerle yapılan, Flipper benzeri çok radyolu bir cihaz. Her pini ve her tuzağı belgelendi.</b></p>

## Neden yapmalısın?

- 💰 **Ucuz.** Bütün parçalar yaygın hobi modülleri (ESP32-S3, CC1101, nRF24, PN532, ST7789); hazır cihazların fiyatının küçük bir kısmı.
- 📡 **Tek kutuda birçok radyo:** Wi-Fi, BLE, NFC, 433 MHz, 2,4 GHz, IR.
- 🧭 **İki yazılım seçeneği.** Sıfırdan yazılmış sade ve okunabilir menü yazılımı ya da hazır kart profiliyle tam **Bruce**.
- 🛡️ **Cebinde reklam engelleyici.** Menü yazılımı ev ağın için DNS süzgeci olur; Türkçe listeler dahil.
- 🪛 **Dürüst kurulum notları.** Gerçek sorunlar ve çözümleri: ortak SPI şeridi, RX'te susan CC1101, PSRAM ayarları, FastLED çakışması.

ESP32-S3 üzerine kurulu, renkli ekranlı, döner düğmeli (encoder) ve birden fazla radyo modülü olan (Wi-Fi, BLE, NFC, IR, 2,4 GHz, Sub-GHz) Pentrix benzeri bir el cihazı. Ya kendi menü yazılımımla (`sketchler/pentrix_menu`) ya da açık kaynak **Bruce** yazılımıyla, özel kart profiliyle (`bruce-kart-profili`) çalışıyor. Kutusu 3D baskı.

**Kapsam:** sadece pasif ve yasal kullanım (tarama, okuma, dinleme, kendi cihazlarını test etme). Sinyal karıştırma (jamming), deauth ya da başkalarının ağına saldırı yok. Yayın yapmadan önce bulunduğun yerin telsiz kurallarına bak.

## Donanım

| Parça | Kullanılan modül | Bağlantı (ESP32-S3 GPIO) |
|---|---|---|
| İşlemci | **ESP32-S3-N16R8** geliştirme kartı (16 MB flash, 8 MB PSRAM, CH343 + yerel USB) | — |
| Ekran | **2,0" ST7789V** 240×320 SPI TFT | CS 10, DC 11, RST 12, SDA 13, SCL 14 (arka ışık hep açık) |
| Giriş | **KY-040** basmalı döner enkoder | CLK 15, DT 16, SW 17 |
| NFC | **NXP PN532** (I2C modu) | SDA 7, SCL 6 |
| 2,4 GHz | **nRF24L01+** | SCK 39, MOSI 38, MISO 40, CSN 41, CE 4 |
| Sub-GHz | **TI CC1101** 433 MHz | SCK 3, MOSI 46, MISO 8, CSN 9, GDO0 18 |
| Hafıza | microSD SPI modülü (**3,3 V**'tan; kartın "5V" pini sadece giriş) | SCK 1, MOSI 2, MISO 5, CS 42 |
| IR | **VS1838B** alıcı + 940 nm IR LED | RX 21, TX 47 |
| 125 kHz RFID | **RDM6300** (planlı, takılmadı) | RX 48 |
| Güç | 1S LiPo + **TP4056** + **MT3608**, ya da basılan tutucuda 10.000 mAh powerbank | 5 V pini |

Her modülün **kendi kabloları** var, sadece 3V3 ve GND ortak. Pertinaks üzerinde ortak SPI şeridi denemesi başarısız oldu (kısa devre yapan MISO şeridi hattı sıfırda tuttu), bu yüzden ortak hat bırakıldı. **HopeRF RFM69HCW**'nin 2 mm aralıklı çıplak modülü elle bağlanamadığı için çıkarıldı.

## Yazılım 1: kendi menüm (`sketchler/pentrix_menu`)

Arduino-ESP32 **2.0.17**, **TFT_eSPI** (`USE_FSPI_PORT`, `TFT_RGB_ORDER TFT_BGR`), FQBN `esp32:esp32:esp32s3:FlashSize=16M,PSRAM=opi`. Çevir: seç, bas: gir, uzun bas: geri.

- Modül testi (her modül için VAR/YOK)
- Wi-Fi ve BLE tarayıcı
- NFC kart okuma (PN532 ham çerçevelerle)
- Sub-GHz sinyal gücü ölçer ve basit sinyal analizi (CC1101)
- nRF24 2,4 GHz kanal yoğunluğu taraması
- **Ağ reklam engelleyici:** ESP32 modeme bağlanır ve 53. portta DNS sunucusu çalıştırır. Reklam/izleyici alan adlarına `0.0.0.0` döner, gerisini 1.1.1.1'e iletir. Listeler: genel liste + Turkish-Ad-Hosts + Turk-AdFilter, PSRAM'de sıralı 64 bit özetler olarak tutulur. Wi-Fi kurulumu üç yolla yapılır: cihaz klavyesi, WPS ya da `Pentrix-Kurulum` kurulum sayfası. **Kullanmadan önce kurulum ağının şifresini kodda değiştir.**

`sketchler/` içindeki diğer klasörler, her modülü tek tek doğrulamak için yazılan deneme ve teşhis programları (pin teşhisi, CSN testi, ham SD erişimi, IR gönder/al vb.).

## Yazılım 2: özel kart profiliyle Bruce

[Bruce](https://github.com/pr3y/Bruce) 1.16.1, `bruce-kart-profili/boards/` içindeki profille PlatformIO'da derlenir. `pentrix-diy/` ve `_boards_json/pentrix-diy.json` dosyalarını Bruce kaynağına kopyala, `env:pentrix-diy` ortamını derle.

Çalışması için gerekenler:
- `-DBOARD_HAS_PSRAM=1` (yoksa PSRAM bulunmuyor)
- `USE_FSPI_PORT` yerine `USE_HSPI_PORT` (FSPI ile 3.x çekirdekte `tft.init()` sonsuza kadar takılıyordu)
- `-DARDUINO_USB_CDC_ON_BOOT=0` (açılış kayıtları CH343 portundan gelsin diye)
- `lib_ignore = FastLED` (FastLED'deki `FP` adı Bruce'un `#define FP 1` tanımıyla çakışıyor; kartta RGB LED de yok)
- `interface.cpp`: sadece enkoderle kontrol. Çevir: önceki/sonraki, kısa bas (600 ms altı): seç, uzun bas: geri.
- Açılış animasyonu: SD karta ya da LittleFS'e `/boot.gif` koymak yetiyor.

**Bilinen sorun:** CC1101 boştayken cevap veriyor, ama alma komutundan (`SRX`) yaklaşık 2 ms sonra susuyor. En sade tek başına programda bile oluyor, yani büyük ihtimalle Bruce hatası değil, modülün besleme/dekuplaj sorunu. SmartRC sürücüsündeki `Reset()` için yapılan küçük düzeltme (SRES sonrası çipin hazır olmasını beklemek) tekrar başlatmayı düzeltti, bu RX sorununu düzeltmedi.

## Kutu (`kutu/`)

![kutu parçaları](docs/case-parts.png)


Parametrik Python betikleri STL üretir: 70 × 160 × 60 mm gövde ve ön plaka, ekran çerçevesi, enkoder topuzu ve kolu, arka duvara asılan powerbank tutucu. **Anycubic Kobra X** ile PLA basıldı. PNG'ler önizleme.

## Lisans

Kendi kodum (programlar, kutu betikleri) MIT, bkz. [LICENSE](LICENSE). `bruce-kart-profili/` içindeki dosyalar Bruce'tan türetildiği için Bruce gibi **AGPL-3.0** lisanslı.
