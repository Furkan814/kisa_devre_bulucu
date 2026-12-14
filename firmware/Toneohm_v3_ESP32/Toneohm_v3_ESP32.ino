/*
 * ============================================================================
 *  TONEOHM v3 — ESP32 4-Telli Kelvin Kısa Devre Bulucu (Milliohmmetre)
 * ============================================================================
 *  GitHub : https://github.com/Furkan814/kisa_devre_bulucu
 *  Donanım: ESP32 DevKitC (38-Pin) + ADS1115 (16-Bit ADC) + 2.4" ILI9341 TFT
 *           + LM317 (83.3 mA Sabit Akım) + 1N5819 (0.31V Clamp) + Pasif Buzzer
 *
 *  Gerekli Arduino Kütüphaneleri (Library Manager'dan kurun):
 *    1. Adafruit ADS1X15
 *    2. Adafruit GFX Library
 *    3. Adafruit ILI9341
 *
 *  ÖNEMLİ İLK AÇILIŞ UYARISI:
 *    ESP32 ve TFT ekranı takmadan önce MT3608 potunu multimetre ile
 *    tam +5.20 V olarak ayarlayın!
 * ============================================================================
 */

#include <Arduino.h>
#include <Wire.h>
#include <SPI.h>
#include <WiFi.h>
#include <Adafruit_ADS1X15.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ILI9341.h>

// ============================================================================
//  1. DONANIM PİN HARİTASI (Kendi çizimim.kicad_pcb ile %100 birebir uyumlu)
// ============================================================================
constexpr uint8_t PIN_I2C_SDA    = 21;  // U5 Pin 33 -> U4 ADS1115 SDA (R16 4.7k)
constexpr uint8_t PIN_I2C_SCL    = 22;  // U5 Pin 36 -> U4 ADS1115 SCL (R15 4.7k)

constexpr uint8_t PIN_SPI_SCK    = 18;  // U5 Pin 30 -> U6 Pin 7 & 10
constexpr uint8_t PIN_SPI_MISO   = 19;  // U5 Pin 31 -> U6 Pin 9 & 13
constexpr uint8_t PIN_SPI_MOSI   = 23;  // U5 Pin 37 -> U6 Pin 6 & 12

constexpr uint8_t PIN_TFT_CS     = 5;   // U5 Pin 29 -> U6 Pin 3
constexpr uint8_t PIN_TFT_DC     = 16;  // U5 Pin 27 -> U6 Pin 5
constexpr uint8_t PIN_TFT_RST    = 17;  // U5 Pin 28 -> U6 Pin 4
constexpr uint8_t PIN_TFT_LED    = 4;   // U5 Pin 26 -> U6 Pin 8 (Arka ışık)

constexpr uint8_t PIN_TOUCH_CS   = 13;  // U5 Pin 15 -> U6 Pin 11 (SPI çakışma önleme)
constexpr uint8_t PIN_TOUCH_IRQ  = 35;  // U5 Pin 6  -> U6 Pin 14 (R17 10k pull-up)

constexpr uint8_t PIN_BUZZER_PWM = 25;  // U5 Pin 9  -> R20 (1k) -> Q1 (2N2222)
constexpr uint8_t PIN_BTN_ZERO   = 26;  // U5 Pin 10 -> SW2 (R18 10k + C9 100nF)
constexpr uint8_t PIN_BTN_MUTE   = 27;  // U5 Pin 11 -> SW3 (R21 10k + C10 100nF)

constexpr uint8_t PIN_VBAT_ADC   = 34;  // U5 Pin 5  -> R5/R6 (100k/100k) + C4 100nF
constexpr uint8_t PIN_USB_SENSE  = 39;  // U5 Pin 4  -> R7/R8 (100k/100k)

// ============================================================================
//  2. ANALOG ÖLÇÜM SABİTLERİ (LM317 + 4x 15 Ohm 2S2P = 15.0 Ohm)
// ============================================================================
constexpr uint8_t ADS1115_I2C_ADDR  = 0x48;     // U4 ADDR -> GND
constexpr float   ADS_LSB_MV        = 0.0078125f; // GAIN_SIXTEEN (±256 mV) -> 7.8125 uV/bit
constexpr float   FORCE_CURRENT_A   = 0.08333f;   // 1.25 V / 15.0 Ohm = 83.33 mA (gerçek akımı ölçüp güncelleyebilirsiniz)
constexpr float   OPEN_PROBES_MV    = 235.0f;     // Açık prob eşiği (bias ~275 mV üretir)
constexpr float   MAX_DISPLAY_MOHM  = 2500.0f;    // 2.5 Ohm üstü açık/yüksek direnç sayılır
constexpr float   TONE_ACTIVE_MOHM  = 1000.0f;    // 1000 mOhm (1 Ohm) altında sesli takip aktif
constexpr int     TONE_MIN_HZ       = 320;        // Uzak (1000 mOhm) -> kalın ses
constexpr int     TONE_MAX_HZ       = 3400;       // Kısa devre (0 mOhm) -> tiz ses

// Filtre & Zamanlama
constexpr uint8_t  ADC_AVG_SAMPLES  = 4;          // Gürültü azaltma ortalaması
constexpr float    EMA_ALPHA        = 0.35f;      // Yumuşak sayısal filtre
constexpr uint32_t DEBOUNCE_MS      = 220;
constexpr uint32_t PWR_UPDATE_MS    = 1000;

// ============================================================================
//  3. RENK PALETİ (RGB565)
// ============================================================================
constexpr uint16_t COL_BG       = 0x0841; // Koyu lacivert-antrasit
constexpr uint16_t COL_PANEL    = 0x10A2; // Kart yüzeyi
constexpr uint16_t COL_BORDER   = 0x31A6; // İnce çerçeve
constexpr uint16_t COL_TEXT     = 0xFFFF; // Beyaz
constexpr uint16_t COL_MUTED    = 0x9CF3; // Gri
constexpr uint16_t COL_CYAN     = 0x07FF; // Vurgu
constexpr uint16_t COL_GREEN    = 0x2668; // Normal / Pil iyi
constexpr uint16_t COL_YELLOW   = 0xFD20; // Orta direnç / Uyarı
constexpr uint16_t COL_RED      = 0xF8A2; // Kısa devre yakını / Düşük pil

// ============================================================================
//  4. NESNELER VE DURUM DEĞİŞKENLERİ
// ============================================================================
Adafruit_ADS1115 ads;
Adafruit_ILI9341 tft(PIN_TFT_CS, PIN_TFT_DC, PIN_TFT_RST);

bool     adsReady       = false;
bool     isMuted        = false;
bool     wasOpen        = true;
float    zeroOffset_mV  = 0.0f;
float    filtered_mV    = 0.0f;
float    minSeen_mOhm   = 99999.0f;
uint32_t lastZeroPress  = 0;
uint32_t lastMutePress  = 0;
uint32_t lastPowerRead  = 0;

float    vbat_V         = 3.80f;
bool     usbConnected   = false;
int      lastBarPx      = -1;
int      lastFreqHz     = 0;

// ============================================================================
//  5. YARDIMCI FONKSİYONLAR
// ============================================================================
void updateBuzzer(int freqHz) {
  if (isMuted || freqHz <= 0) {
    if (lastFreqHz != 0) {
      noTone(PIN_BUZZER_PWM);
      lastFreqHz = 0;
    }
    return;
  }
  if (abs(freqHz - lastFreqHz) >= 12) {
    tone(PIN_BUZZER_PWM, freqHz);
    lastFreqHz = freqHz;
  }
}

void beepConfirm(int freqHz, int durMs) {
  if (isMuted) return;
  tone(PIN_BUZZER_PWM, freqHz, durMs);
  delay(durMs + 15);
  noTone(PIN_BUZZER_PWM);
  lastFreqHz = 0;
}

void readPowerStatus() {
  // 100k / 100k bölücü -> ölçülen mV * 2 = gerçek gerilim
  uint32_t batSum = 0;
  uint32_t usbSum = 0;
  for (int i = 0; i < 8; i++) {
    batSum += analogReadMilliVolts(PIN_VBAT_ADC);
    usbSum += analogReadMilliVolts(PIN_USB_SENSE);
  }
  vbat_V = (batSum / 8.0f) * 2.0f / 1000.0f;
  float vusb_V = (usbSum / 8.0f) * 2.0f / 1000.0f;
  usbConnected = (vusb_V > 3.5f);
}

int batteryPercent(float v) {
  if (v >= 4.18f) return 100;
  if (v <= 3.25f) return 0;
  return (int)((v - 3.25f) / (4.18f - 3.25f) * 100.0f);
}

float readDifferential_mV() {
  if (!adsReady) return 300.0f;
  int32_t sum = 0;
  for (uint8_t i = 0; i < ADC_AVG_SAMPLES; i++) {
    sum += ads.readADC_Differential_0_1();
  }
  float avgRaw = (float)sum / (float)ADC_AVG_SAMPLES;
  return avgRaw * ADS_LSB_MV;
}

// ============================================================================
//  6. ARAYÜZ ÇİZİMİ (320x240 Yatay)
// ============================================================================
void drawStaticLayout() {
  tft.fillScreen(COL_BG);

  // Üst başlık şeridi
  tft.fillRect(0, 0, 320, 32, COL_PANEL);
  tft.drawFastHLine(0, 32, 320, COL_BORDER);
  tft.setTextColor(COL_CYAN);
  tft.setTextSize(2);
  tft.setCursor(10, 8);
  tft.print("TONEOHM v3");

  // Ana direnç kutusu
  tft.drawRoundRect(10, 42, 300, 108, 8, COL_BORDER);
  tft.fillRoundRect(11, 43, 298, 106, 7, COL_PANEL);

  // Yakınlık çubuğu çerçevesi
  tft.setTextColor(COL_MUTED);
  tft.setTextSize(1);
  tft.setCursor(12, 158);
  tft.print("KISA DEVRE YAKINLIK");
  tft.drawRoundRect(10, 170, 300, 26, 5, COL_BORDER);

  // Alt durum çubuğu (ZERO / MUTE / MIN)
  tft.drawFastHLine(0, 206, 320, COL_BORDER);
  tft.fillRect(0, 207, 320, 33, COL_PANEL);
}

void drawHeaderPower() {
  tft.fillRect(150, 4, 166, 24, COL_PANEL);
  int pct = batteryPercent(vbat_V);
  uint16_t col = (pct > 30) ? COL_GREEN : (pct > 15 ? COL_YELLOW : COL_RED);

  tft.setTextSize(1);
  tft.setTextColor(usbConnected ? COL_CYAN : col);
  tft.setCursor(154, 12);
  if (usbConnected) {
    tft.printf("USB %.2fV (%d%%)", vbat_V, pct);
  } else {
    tft.printf("PIL %.2fV (%d%%)", vbat_V, pct);
  }

  // Küçük pil ikonu
  tft.drawRect(274, 8, 34, 15, COL_TEXT);
  tft.fillRect(308, 12, 3, 7, COL_TEXT);
  int fillW = (int)(30 * pct / 100.0f);
  if (fillW > 0) tft.fillRect(276, 10, fillW, 11, col);
}

void drawFooterStatus() {
  tft.fillRect(0, 208, 320, 32, COL_PANEL);
  tft.setTextSize(1);

  // ZERO bilgisi
  tft.setTextColor(zeroOffset_mV > 0.02f ? COL_CYAN : COL_MUTED);
  tft.setCursor(10, 219);
  tft.printf("ZERO: -%.2fmV", zeroOffset_mV);

  // MIN görülen direnç
  tft.setTextColor(COL_YELLOW);
  tft.setCursor(118, 219);
  if (minSeen_mOhm < 9999.0f) {
    tft.printf("MIN: %.1f mO", minSeen_mOhm);
  } else {
    tft.print("MIN: ---");
  }

  // MUTE durumu
  tft.setTextColor(isMuted ? COL_RED : COL_GREEN);
  tft.setCursor(235, 219);
  tft.print(isMuted ? "SES: KAPALI" : "SES: ACIK");
}

void drawMeasurement(bool isOpen, float r_mOhm, float v_mV, int freqHz) {
  // Ana okuma alanı
  tft.fillRect(16, 48, 288, 96, COL_PANEL);

  if (!adsReady) {
    tft.setTextColor(COL_RED);
    tft.setTextSize(2);
    tft.setCursor(32, 78);
    tft.print("ADS1115 BULUNAMADI!");
    tft.setTextSize(1);
    tft.setTextColor(COL_MUTED);
    tft.setCursor(52, 110);
    tft.print("I2C SDA=21 SCL=22 (0x48) kontrol et");
    return;
  }

  if (isOpen) {
    tft.setTextColor(COL_MUTED);
    tft.setTextSize(4);
    tft.setCursor(76, 66);
    tft.print("ACIK");
    tft.setTextSize(1);
    tft.setCursor(78, 116);
    tft.printf("Problar bosta (%.1f mV)", v_mV);

    if (lastBarPx != 0) {
      tft.fillRect(13, 173, 294, 20, COL_BG);
      lastBarPx = 0;
    }
    return;
  }

  // Renk seçimi: kısa devreye yaklaştıkça kırmızı
  uint16_t valCol = (r_mOhm < 50.0f) ? COL_RED : (r_mOhm < 300.0f ? COL_YELLOW : COL_GREEN);

  tft.setTextColor(valCol);
  tft.setTextSize(4);
  tft.setCursor(24, 62);
  if (r_mOhm < 1000.0f) {
    tft.printf("%6.1f", r_mOhm);
    tft.setTextSize(2);
    tft.print(" mOhm");
  } else {
    tft.printf("%6.3f", r_mOhm / 1000.0f);
    tft.setTextSize(2);
    tft.print(" Ohm");
  }

  tft.setTextSize(1);
  tft.setTextColor(COL_MUTED);
  tft.setCursor(24, 118);
  tft.printf("V_sense: %6.2f mV   |   I: %.1f mA   |   %d Hz",
             v_mV, FORCE_CURRENT_A * 1000.0f, isMuted ? 0 : freqHz);

  // Logaritmik yakınlık çubuğu (0 mOhm -> %100 dolu, 1000 mOhm -> %0)
  float clamped = constrain(r_mOhm, 0.0f, TONE_ACTIVE_MOHM);
  float ratio = 1.0f - (log10f(clamped + 10.0f) - 1.0f) / (log10f(TONE_ACTIVE_MOHM + 10.0f) - 1.0f);
  ratio = constrain(ratio, 0.0f, 1.0f);
  int barPx = (int)(ratio * 294.0f);

  if (barPx != lastBarPx) {
    tft.fillRect(13, 173, 294, 20, COL_BG);
    if (barPx > 0) {
      tft.fillRect(13, 173, barPx, 20, valCol);
    }
    lastBarPx = barPx;
  }
}

// ============================================================================
//  7. KURULUM (SETUP)
// ============================================================================
void setup() {
  // Mikrovolt ölçümünde RF gürültüsünü kes ve pil ömrünü uzat
  WiFi.mode(WIFI_OFF);
  btStop();

  Serial.begin(115200);
  Serial.println(F("\n=== TONEOHM v3 ESP32 BASLATILIYOR ==="));

  // Paylaşımlı SPI hattında TFT ve Touch çakışmasını önle
  pinMode(PIN_TFT_CS, OUTPUT);
  digitalWrite(PIN_TFT_CS, HIGH);
  pinMode(PIN_TOUCH_CS, OUTPUT);
  digitalWrite(PIN_TOUCH_CS, HIGH);

  pinMode(PIN_TFT_LED, OUTPUT);
  digitalWrite(PIN_TFT_LED, HIGH); // Arka ışık aç (akım >20mA ise harici direnç/+3.3V kullanın)

  pinMode(PIN_BUZZER_PWM, OUTPUT);
  digitalWrite(PIN_BUZZER_PWM, LOW);

  // Harici 10k pull-up (R18, R21, R17) zaten PCB'de mevcut
  pinMode(PIN_BTN_ZERO, INPUT);
  pinMode(PIN_BTN_MUTE, INPUT);
  pinMode(PIN_TOUCH_IRQ, INPUT);

  analogReadResolution(12);
  analogSetPinAttenuation(PIN_VBAT_ADC, ADC_11db);
  analogSetPinAttenuation(PIN_USB_SENSE, ADC_11db);

  // SPI + TFT Başlat
  SPI.begin(PIN_SPI_SCK, PIN_SPI_MISO, PIN_SPI_MOSI);
  tft.begin();
  tft.setRotation(1); // 320x240 yatay
  drawStaticLayout();

  // I2C + ADS1115 Başlat
  Wire.begin(PIN_I2C_SDA, PIN_I2C_SCL);
  Wire.setClock(100000);
  adsReady = ads.begin(ADS1115_I2C_ADDR);
  if (adsReady) {
    ads.setGain(GAIN_SIXTEEN); // ±256 mV -> 7.8125 uV çözünürlük
    ads.setDataRate(RATE_ADS1115_128SPS);
    Serial.println(F("[OK] ADS1115 (0x48) hazir."));
  } else {
    Serial.println(F("[HATA] ADS1115 (0x48) bulunamadi!"));
  }

  readPowerStatus();
  drawHeaderPower();
  drawFooterStatus();
  beepConfirm(1800, 60);
}

// ============================================================================
//  8. ANA DÖNGÜ (LOOP)
// ============================================================================
void loop() {
  uint32_t now = millis();

  // --- MUTE Butonu (SW3) ---
  if (digitalRead(PIN_BTN_MUTE) == LOW && (now - lastMutePress) > DEBOUNCE_MS) {
    lastMutePress = now;
    isMuted = !isMuted;
    if (isMuted) {
      updateBuzzer(0);
    } else {
      beepConfirm(1400, 40);
    }
    drawFooterStatus();
  }

  // --- ZERO / Kalibrasyon Butonu (SW2) ---
  if (digitalRead(PIN_BTN_ZERO) == LOW && (now - lastZeroPress) > DEBOUNCE_MS) {
    lastZeroPress = now;
    float raw_mV = readDifferential_mV();
    if (raw_mV < OPEN_PROBES_MV) {
      zeroOffset_mV = raw_mV;
      minSeen_mOhm = 99999.0f; // Min kaydını sıfırla
      beepConfirm(2400, 70);
    } else {
      // Problar açıkken basılırsa sıfırlamayı ve min kaydını temizle
      zeroOffset_mV = 0.0f;
      minSeen_mOhm = 99999.0f;
      beepConfirm(900, 70);
    }
    drawFooterStatus();
  }

  // --- Pil & USB Durumu ---
  if (now - lastPowerRead >= PWR_UPDATE_MS) {
    lastPowerRead = now;
    readPowerStatus();
    drawHeaderPower();
  }

  // --- 4-Telli Kelvin Direnç Ölçümü ---
  float raw_mV = readDifferential_mV();
  bool isOpen = (!adsReady) || (raw_mV >= OPEN_PROBES_MV);

  if (isOpen) {
    wasOpen = true;
    filtered_mV = raw_mV;
    updateBuzzer(0);
    drawMeasurement(true, 0.0f, raw_mV, 0);
  } else {
    float net_mV = raw_mV - zeroOffset_mV;
    if (net_mV < 0.0f) net_mV = 0.0f;

    if (wasOpen) {
      filtered_mV = net_mV;
      wasOpen = false;
    } else {
      filtered_mV = EMA_ALPHA * net_mV + (1.0f - EMA_ALPHA) * filtered_mV;
    }

    // R (mOhm) = V (mV) / I (A)
    float r_mOhm = filtered_mV / FORCE_CURRENT_A;
    if (r_mOhm > MAX_DISPLAY_MOHM) {
      updateBuzzer(0);
      drawMeasurement(true, r_mOhm, filtered_mV, 0);
    } else {
      if (r_mOhm < minSeen_mOhm) {
        minSeen_mOhm = r_mOhm;
        drawFooterStatus();
      }

      int freqHz = 0;
      if (r_mOhm <= TONE_ACTIVE_MOHM) {
        // Logaritmik frekans haritası: kısa devreye çok yaklaşınca yüksek hassasiyet!
        float norm = 1.0f - (log10f(r_mOhm + 5.0f) - log10f(5.0f)) /
                            (log10f(TONE_ACTIVE_MOHM + 5.0f) - log10f(5.0f));
        norm = constrain(norm, 0.0f, 1.0f);
        freqHz = (int)(TONE_MIN_HZ + norm * (TONE_MAX_HZ - TONE_MIN_HZ));
      }
      updateBuzzer(freqHz);
      drawMeasurement(false, r_mOhm, filtered_mV, freqHz);

      Serial.printf("V=%.3f mV | R=%.2f mOhm | Freq=%d Hz | Vbat=%.2fV\n",
                    filtered_mV, r_mOhm, freqHz, vbat_V);
    }
  }

  delay(40);
}
