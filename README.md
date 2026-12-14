# Toneohm v3 — ESP32 4-Telli Kelvin Kısa Devre Bulucu

Anakart, ekran kartı, laptop ve gömülü sistem devrelerindeki **miliohm (`mΩ`) düzeyindeki kısa devreleri** milimetrik olarak tespit etmek için tasarlanmış, **ESP32 tabanlı taşınabilir 4-telli Kelvin (Toneohm) kısa devre bulucu**.

![PCB Üst Görünüm](docs/pcb_top.png)
![PCB Alt Görünüm ve QR](docs/pcb_bottom.png)

---

## Proje Ne İşe Yarar?

Standart bir multimetre `0.0 Ω` veya `0.1 Ω` gösterip durduğu için, aynı güç hattındaki 20 kondansatörden hangisinin kısa devre olduğunu bulamaz. **Toneohm v3** şu 3 prensiple nokta atışı yer tespiti yapar:

1. **4-Telli Kelvin Ölçümü (`FORCE+ / FORCE-` ve `SENSE_P / SENSE_N`):**
   - `LM317` + 4× `15 Ω` (2 seri / 2 paralel = `15.0 Ω`) direnç grubu hatta sabit **`83.3 mA`** akım basar.
   - Ayrı `SENSE` probları yalnızca ölçülen bakır yol üzerindeki mikrovolt düşümünü **16-bit `ADS1115`** ile (`±256 mV`, `7.8125 µV/bit` → **`~0.09 mΩ`** çözünürlük) okur; kablo ve temas direnci ölçümü bozmaz.
2. **Sesli Ton Takibi (Toneohm Prensibi):**
   - Probu anakart üzerinde gezdirdikçe kısa devre noktasına yaklaştıkça direnç düşer, **pasif buzzer** sesi kalın tondan (`320 Hz`) tiz tona (`3400 Hz`) doğru incelir. Ekrana bakmadan sadece sese odaklanarak arızalı parçayı bulursun.
3. **Anakart ve Cihaz Güvenliği:**
   - **Silisyum-Güvenli Açık Devre Voltajı (`~0.31 V`):** `D1 (1N5819)` diyodu prob uçlarındaki gerilimi `~0.31 V`'ta sınırlar; ölçtüğün anakarttaki işlemci, transistör ve diyotları iletime geçirmez.
   - **Canlı Kart Koruması (`19 V`):** Yanlışlıkla enerjili bir laptop kartına dokunursan `F1 (500 mA)` sigorta `FORCE+` hattını korur; `R11/R12 (4.7 kΩ)` + `D4..D7 (1N4148)` ise `ADS1115` giriş akımını `< 3.5 mA` seviyesinde kilitler.
   - **Li-ion Pil Koruması:** `TP4056` (`DW01A` korumalı) `OUT-` ve `B-` ayrılmış şekilde çalışır; aşırı deşarj ve kısa devrede pili güvenle keser.

---

## Malzeme Listesi (BOM) ve Her Parçanın Görevi (56 Parça)

### 1. Ana Modüller ve Yarı İletkenler

| Referans | Parça / Değer | Adet | Devredeki Görevi |
| --- | --- | :---: | --- |
| `U5` | **ESP32 DevKitC (38-Pin, 25.5 mm)** | 1 | Ana mikrodenetleyici: `ADS1115`'ten direnci okur, `ILI9341` ekranı sürer, mesafeye göre buzzer PWM tonunu üretir, pil/USB durumunu izler (`Wi-Fi/BT` gürültüsüz ölçüm için kapalı). |
| `U4` | **ADS1115 Modül (16-Bit I2C ADC)** | 1 | `A0–A1` diferansiyel girişinden `±256 mV` aralığında `7.8125 µV` hassasiyetle mikrovolt ölçer (`I2C: 0x48`). |
| `U6` | **2.4" ILI9341 SPI TFT + XPT2046 (14-Pin Header)** | 1 | Miliohm değerini, yakınlık çubuğunu, minimum okuma kaydını, sıfırlama ofsetini ve pil/USB bilgisini gösterir. |
| `U2` | **TP4056 USB-C Korumalı Şarj Modülü** | 1 | `18650` Li-ion pili USB-C üzerinden şarj eder ve dahili `DW01A` devresiyle aşırı deşarj / kısa devre koruması sağlar. |
| `U3` | **MT3608 DC-DC Yükseltici (Boost) Modül** | 1 | Pil (`3.2–4.2 V`) veya USB (`~4.65 V`) gerilimini tüm sistem için kararlı **`+5.20 V`** hattına yükseltir. |
| `U1` | **LM317 (TO-220)** | 1 | Sabit akım kaynağı modunda çalışır; `R1–R4` üzerinde `1.25 V` tutarak problara sabit **`83.3 mA`** akım üretir. |
| `Q1` | **2N2222 (TO-39 Metal NPN Transistör)** | 1 | `ESP32 GPIO25` PWM sinyaliyle `BZ1` pasif buzzer'ı `+5V` üzerinden anahtarlayarak güçlü sürer. |
| `BZ1` | **Pasif Buzzer (12V / 5V Pasif)** | 1 | Dirence bağlı değişen frekansta (`320–3400 Hz`) sesli yakınlık uyarısı verir. |
| `F1` | **500 mA Cam Sigorta + 5×20 mm Yuva** | 1 | `FORCE+` hattında seri koruma: yanlışlıkla yüksek voltajlı/enerjili karta temas edilirse devreyi korur. |

### 2. Diyotlar (8 Adet)

| Referans | Parça / Değer | Adet | Devredeki Görevi |
| --- | --- | :---: | --- |
| `D1` | **1N5819 (Schottky)** | 1 | `FORCE+` açık devre gerilimini `~0.31 V`'ta kilitler (anakarttaki silisyum yarı iletkenleri tetiklemez). |
| `D2`, `D3` | **1N5819 (Schottky)** | 2 | Güç yolu `OR-ing` diyotları: USB takılıyken `MT3608`'i pilden değil USB'den besler, akımın geri kaçmasını önler. |
| `D4`, `D5` | **1N4148** | 2 | `ADS1115` `A0/A1` girişlerini `+3.3V` üstündeki aşırı gerilimlere karşı kırpar (clamp). |
| `D6`, `D7` | **1N4148** | 2 | `ADS1115` `A0/A1` girişlerini `GND` altındaki negatif gerilimlere karşı kırpar. |
| `D8` | **1N4148** | 1 | Buzzer bobininin anahtarlama anında ürettiği ters gerilim sıçramasını sönümler (`Q1` transistörünü korur). |

### 3. Dirençler (21 Adet — 1/4W THT)

| Referans | Değer | Adet | Devredeki Görevi |
| --- | :---: | :---: | --- |
| `R1`, `R2`, `R3`, `R4` | `15 Ω` | 4 | 2 seri / 2 paralel (`2S2P = 15.0 Ω`) `LM317` akım ayar direnci (`I = 1.25 / 15 = 83.3 mA`, direnç başına sadece `26 mW` ısınma). |
| `R5`, `R6` | `100 kΩ` | 2 | `1:2` pil gerilim bölücü (`VBAT` → `ESP32 GPIO34`). |
| `R7`, `R8` | `100 kΩ` | 2 | `1:2` USB-5V algılama bölücüsü (`/USB_5V` → `ESP32 GPIO39`). |
| `R9`, `R10` | `100 kΩ`, `10 kΩ` | 2 | `+3.3V`'tan `~0.30 V` referans gerilimi üreten açık-prob (OPEN) öngerilim bölücüsü. |
| `R13`, `R14` | `100 kΩ` | 2 | Problar havadayken `SENSE_P`'yi `+0.30 V`'a, `SENSE_N`'yi `0 V`'a çekerek `ADS1115`'te kesin "AÇIK PROB" (`~275 mV`) algılatır. |
| `R11`, `R12` | `4.7 kΩ` | 2 | `SENSE_P` ve `SENSE_N` seri koruma + alçak geçiren filtre dirençleri (`19 V` temasta akımı `< 3.5 mA` tutar). |
| `R15`, `R16` | `4.7 kΩ` | 2 | `I2C_SCL` ve `I2C_SDA` hatlarının `+3.3V` pull-up dirençleri. |
| `R17` | `10 kΩ` | 1 | `TOUCH_IRQ` (`GPIO35` dahili pull-up olmadığı için harici `+3.3V` pull-up). |
| `R18`, `R21` | `10 kΩ` | 2 | `BTN_ZERO` (`SW2`) ve `BTN_MUTE` (`SW3`) butonları için harici `+3.3V` pull-up dirençleri. |
| `R19` | `10 kΩ` | 1 | Pasif buzzer paralel deşarj/sönümleme direnci. |
| `R20` | `1 kΩ` | 1 | `ESP32 GPIO25` → `Q1 (2N2222)` baz akım sınırlama direnci. |

### 4. Kondansatörler (10 Adet)

| Referans | Değer | Adet | Devredeki Görevi |
| --- | :---: | :---: | --- |
| `C2` | `22 µF` (Elektrolitik, ≥10V) | 1 | `MT3608` `+5V` çıkış ana filtre (bulk) kondansatörü. |
| `C1`, `C3`, `C8` | `100 nF` (Seramik) | 3 | `+5V` hattı yüksek frekanslı gürültü (decoupling) filtreleri (`MT3608` ve `LM317` yakını). |
| `C5`, `C7` | `100 nF` (Seramik) | 2 | `+3.3V` ve `ADS1115` besleme gürültü filtreleri. |
| `C4` | `100 nF` (Seramik) | 1 | `/VBAT_ADC` okumasını kararlılaştıran RC filtre kondansatörü. |
| `C6` | `100 nF` (Seramik) | 1 | `ADS1115 A0–A1` arası diferansiyel alçak geçiren filtre (`fc ≈ 169 Hz`, şebeke/anahtarlama gürültüsünü keser). |
| `C9`, `C10` | `100 nF` (Seramik) | 2 | `SW2 (ZERO)` ve `SW3 (MUTE)` butonları için donanımsal ark önleyici (debounce) kondansatörler. |

### 5. Kasa Bağlantı Konnektörleri ve Anahtarlar (8 Adet)

| Referans | Parça | Adet | Devredeki Görevi |
| --- | --- | :---: | --- |
| `J1`, `J4` | `FORCE+`, `FORCE-` Lehim Pad'i | 2 | Sabit `83.3 mA` akımı ölçülen karta veren kalın prob uçları (Kelvin akım hattı). |
| `J2`, `J3` | `SENSE_P`, `SENSE_N` Lehim Pad'i | 2 | Kart üzerindeki gerçek gerilim düşümünü okuyan hassas prob uçları (Kelvin ölçüm hattı). |
| `BT1` | `18650` Pil Bağlantı Pad'i | 1 | `3.7 V` Li-ion pil yuvasından `TP4056 B+ / B-` girişine bağlantı. |
| `SW1` | Ana Güç Anahtarı (`SPST`) | 1 | Cihazın komple elektriğini açıp kapatır (`D2/D3` → `MT3608` arası). |
| `SW2` | Sıfırlama Butonu (`ZERO`) | 1 | Problar birbirine değdirilip basıldığında prob/kablo ofsetini sıfırlar (Null). |
| `SW3` | Sessiz Butonu (`MUTE`) | 1 | Buzzer sesini tek basışta açıp kapatır. |

---

## ESP32 Pin Bağlantı Tablosu

| İşlev | ESP32 GPIO | Bağlı Olduğu Parça |
| --- | :---: | --- |
| `I2C_SDA` / `I2C_SCL` | `GPIO21` / `GPIO22` | `ADS1115` (`0x48`), `R16/R15 (4.7k)` |
| `SPI_SCK` / `MOSI` / `MISO` | `GPIO18` / `23` / `19` | `2.4" TFT` + `XPT2046 Touch` |
| `TFT_CS` / `DC` / `RST` / `LED` | `GPIO5` / `16` / `17` / `4` | `2.4" ILI9341` (`U6` Pin 3, 5, 4, 8) |
| `TOUCH_CS` / `TOUCH_IRQ` | `GPIO13` / `GPIO35` | `XPT2046` (`U6` Pin 11, 14) |
| `BUZZER_PWM` | `GPIO25` | `R20 (1k)` → `Q1 (2N2222)` → `BZ1` |
| `BTN_ZERO` / `BTN_MUTE` | `GPIO26` / `GPIO27` | `SW2`, `SW3` (Aktif `LOW`, 10k pull-up + 100nF) |
| `VBAT_ADC` / `USB_SENSE` | `GPIO34` / `GPIO39` | `100k/100k` gerilim bölücüler (`×2`) |

---

## Kritik Montaj ve İlk Açılış Kuralları

1. **ÖNCE `MT3608` ÇIKIŞINI `5.20 V` AYARLA!**  
   `MT3608` modülleri fabrikadan bazen `18–24 V` ayarlı gelir. **ESP32 ve TFT ekranı takmadan ÖNCE**, yalnızca pil + `TP4056` + `MT3608` bağlıyken `+5V` hattını multimetreyle ölçüp mavi potansiyometreyi tam **`5.20 V`** değerine ayarla.
2. **2.4" TFT `LED` Arka Işık Akımı:**  
   Bazı kırmızı 2.4" TFT ekranların `LED` pini `40–80 mA` çeker (`ESP32 GPIO4` güvenli sınırı `~20 mA`). Ekranı jumper kabloyla bağlamadan önce `LED` pini akımını ölç; `20 mA`'den fazlaysa `LED` jumper'ını araya `47 Ω` direnç koyarak `+3.3V`'a bağla.
3. **PCB Fiziksel Ölçüleri (Kasa Tasarımı İçin):**  
   Kart boyutu **`75.0 × 146.0 mm`**, 4 köşe **`M3`** vida deliği eksen aralığı tam **`65.0 × 136.0 mm`** (tüm kenarlardan `5.0 mm` içeride).

---

## Yazılımı ESP32'ye Yükleme (Arduino IDE)

1. `firmware/Toneohm_v3_ESP32/Toneohm_v3_ESP32.ino` dosyasını **Arduino IDE** ile aç.
2. **Kütüphane Yöneticisi**'nden şu 3 kütüphaneyi kur:
   - `Adafruit ADS1X15`
   - `Adafruit GFX Library`
   - `Adafruit ILI9341`
3. Kart olarak **`ESP32 Dev Module`** seç ve yükle.
4. *(Hassas kalibrasyon)* Probları kısa devre edip multimetrenin amper kademesinden gerçek sabit akımı ölç (ör. `82.6 mA` ise kodun başındaki `FORCE_CURRENT_A = 0.0826f;` değerini güncelle).

---

## Klasör Yapısı

```text
kisa_devre_bulucu/
├── README.md                          # Proje tanıtımı, BOM ve montaj rehberi
├── BOM.csv                            # 56 parçalık eksiksiz malzeme listesi
├── firmware/
│   └── Toneohm_v3_ESP32/
│       └── Toneohm_v3_ESP32.ino       # ESP32 Arduino yazılımı
├── hardware/
│   ├── Toneohm_Kendi_Cizimim_Gerber_JLCPCB.zip   # 2 katmanlı üretim Gerber+Drill paketi
│   ├── Toneohm_Kendi_Cizimim_3D.step             # SolidWorks 3B kasa tasarımı için STEP
│   └── Toneohm_v3_Schematic.pdf                  # Şematik PDF
└── docs/
    ├── pcb_top.png                    # PCB 3D üst görünüm
    └── pcb_bottom.png                 # PCB 3D alt görünüm + QR
```
