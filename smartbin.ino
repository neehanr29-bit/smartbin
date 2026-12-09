/*
  SmartBin - Pemilah sampah (ESP32 + servo MG996R + LCD I2C 16x2)

  Fitur:
    - Servo pemilah bergerak halus ke 3 posisi: NETRAL, ORGANIK, ANORGANIK
    - LCD menampilkan sudut servo, posisi, nomor siklus, dan mode (D/M)
    - Mode DEMO  : servo berputar otomatis (NETRAL > ORGANIK > NETRAL > ANORGANIK)
    - Mode MANUAL: servo dikontrol lewat perintah Serial Monitor (115200 baud)
    - Scan I2C saat boot untuk membantu diagnosa LCD

  Perintah Serial Monitor (kirim satu huruf, lalu Enter):
    n = servo ke NETRAL      o = servo ke ORGANIK      a = servo ke ANORGANIK
    d = ganti mode DEMO/MANUAL                         ? = tampilkan bantuan

  Pin (expansion board ESP32 30-pin):
    Servo  : GPIO 19 (header KANAN, baris D19: kuning=S, merah=V, coklat=G)
    LCD I2C: SDA GPIO 21, SCL GPIO 22 (header I2C kanan bawah)
*/

#include <Wire.h>
#include <LiquidCrystal_I2C.h>
#include <ESP32Servo.h>

// ---------------- Konfigurasi ----------------
const int PIN_SERVO = 19;
const int PIN_SDA   = 21;
const int PIN_SCL   = 22;
const uint8_t LCD_ADDR = 0x27;      // Jika LCD kosong, coba 0x3F (lihat hasil scan I2C)

const int SUDUT_NETRAL    = 90;
const int SUDUT_ORGANIK   = 30;
const int SUDUT_ANORGANIK = 150;

const unsigned long JEDA_DEMO_MS = 2000;  // jeda antar posisi di mode DEMO
const int LANGKAH_DERAJAT = 2;            // gerak halus: derajat per langkah
const int JEDA_LANGKAH_MS = 15;           // gerak halus: jeda per langkah (ms)

// ---------------- Objek & status ----------------
LiquidCrystal_I2C lcd(LCD_ADDR, 16, 2);
Servo servoPemilah;

int sudutSaatIni = SUDUT_NETRAL;
const char* posisiSaatIni = "NETRAL";
unsigned int siklus = 0;
bool modeDemo = true;
unsigned long terakhirDemo = 0;
int langkahDemo = 0;

// ---------------- Fungsi bantu ----------------
void scanI2C() {
  Serial.println("Scan I2C...");
  int jumlah = 0;
  for (uint8_t addr = 1; addr < 127; addr++) {
    Wire.beginTransmission(addr);
    if (Wire.endTransmission() == 0) {
      Serial.printf("  Perangkat ditemukan di 0x%02X\n", addr);
      jumlah++;
    }
  }
  if (jumlah == 0) {
    Serial.println("  TIDAK ADA perangkat I2C! Cek kabel SDA/SCL, VCC, GND.");
  }
}

void tampilkanLCD() {
  char baris1[17];
  char baris2[17];
  snprintf(baris1, sizeof(baris1), "Servo: %3d deg  ", sudutSaatIni);
  snprintf(baris2, sizeof(baris2), "%-10s #%03u%c", posisiSaatIni, siklus, modeDemo ? 'D' : 'M');
  lcd.setCursor(0, 0);
  lcd.print(baris1);
  lcd.setCursor(0, 1);
  lcd.print(baris2);
}

// Gerak servo bertahap supaya lonjakan arus kecil (mengurangi risiko brownout)
void gerakHalus(int target) {
  while (sudutSaatIni != target) {
    if (sudutSaatIni < target) {
      sudutSaatIni = min(sudutSaatIni + LANGKAH_DERAJAT, target);
    } else {
      sudutSaatIni = max(sudutSaatIni - LANGKAH_DERAJAT, target);
    }
    servoPemilah.write(sudutSaatIni);
    delay(JEDA_LANGKAH_MS);
  }
}

void pindahKe(int sudut, const char* label) {
  posisiSaatIni = label;
  Serial.printf("Siklus #%u | Mode: %s | Sudut: %d deg | Posisi: %s\n",
                siklus, modeDemo ? "DEMO" : "MANUAL", sudut, label);
  gerakHalus(sudut);
  tampilkanLCD();
}

void tampilkanBantuan() {
  Serial.println("Perintah: n=NETRAL  o=ORGANIK  a=ANORGANIK  d=ganti mode DEMO/MANUAL  ?=bantuan");
}

void cekSerial() {
  while (Serial.available()) {
    char c = tolower(Serial.read());
    switch (c) {
      case 'n': pindahKe(SUDUT_NETRAL, "NETRAL"); break;
      case 'o': pindahKe(SUDUT_ORGANIK, "ORGANIK"); break;
      case 'a': pindahKe(SUDUT_ANORGANIK, "ANORGANIK"); break;
      case 'd':
        modeDemo = !modeDemo;
        terakhirDemo = millis();
        Serial.printf("Mode sekarang: %s\n", modeDemo ? "DEMO" : "MANUAL");
        tampilkanLCD();
        break;
      case '?': tampilkanBantuan(); break;
      default: break;  // abaikan Enter / karakter lain
    }
  }
}

// ---------------- Arduino ----------------
void setup() {
  Serial.begin(115200);
  delay(500);  // beri waktu Serial Monitor siap
  Serial.println("\n=== BOOT ESP32: SMARTBIN ===");

  Wire.begin(PIN_SDA, PIN_SCL);
  scanI2C();

  lcd.init();
  lcd.backlight();
  lcd.setCursor(0, 0);
  lcd.print("SmartBin");
  lcd.setCursor(0, 1);
  lcd.print("Menyiapkan...   ");

  // PWM 50 Hz standar untuk servo di ESP32
  ESP32PWM::allocateTimer(0);
  ESP32PWM::allocateTimer(1);
  ESP32PWM::allocateTimer(2);
  ESP32PWM::allocateTimer(3);
  servoPemilah.setPeriodHertz(50);
  int kanal = servoPemilah.attach(PIN_SERVO, 500, 2500);
  Serial.printf("Servo attach di GPIO %d -> kanal %d, attached=%d\n",
                PIN_SERVO, kanal, servoPemilah.attached());
  if (!servoPemilah.attached()) {
    Serial.println("GAGAL attach servo! Cek versi library ESP32Servo / pin.");
  }
  servoPemilah.write(SUDUT_NETRAL);  // posisi awal netral

  delay(1500);
  lcd.clear();
  tampilkanLCD();
  tampilkanBantuan();
  terakhirDemo = millis();
}

void loop() {
  cekSerial();

  if (modeDemo && millis() - terakhirDemo >= JEDA_DEMO_MS) {
    terakhirDemo = millis();
    if (langkahDemo == 0) siklus++;
    switch (langkahDemo) {
      case 0: pindahKe(SUDUT_NETRAL, "NETRAL"); break;
      case 1: pindahKe(SUDUT_ORGANIK, "ORGANIK"); break;
      case 2: pindahKe(SUDUT_NETRAL, "NETRAL"); break;
      case 3: pindahKe(SUDUT_ANORGANIK, "ANORGANIK"); break;
    }
    langkahDemo = (langkahDemo + 1) % 4;
  }
}
