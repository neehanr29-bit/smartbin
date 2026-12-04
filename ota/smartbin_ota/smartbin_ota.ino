/*
 * SmartBin OTA - Safe OTA (pull + health gate + rollback) untuk proyek SmartBin
 * Dasar  : P3_SafeOTA dari modul praktikum OTA, digabung dengan servo pemilah dan LCD I2C
 * Board  : ESP32 Dev Module, Partition Scheme "Default 4MB with spiffs" (BUKAN "Huge APP")
 * Library: ArduinoJson 7.x, ESP32Servo, LiquidCrystal I2C
 *
 * Firmware baru masuk "masa percobaan" (TRIAL). Ia baru dianggap VALID setelah lolos
 * health check (Wi-Fi, heap, LCD I2C, servo). Jika gagal, atau crash/reboot lebih dari
 * MAX_TRIAL_BOOTS kali, versi itu di-blacklist dan perangkat mengunduh versi "stable".
 *
 * Perintah Serial Monitor (115200):
 *   u = cek update sekarang      s = lihat status OTA
 *   n/o/a = servo ke NETRAL/ORGANIK/ANORGANIK     d = ganti mode DEMO/MANUAL
 */
#include "config.h"
#include "root_ca.h"

#ifndef ESP32
  #error "Sketch ini untuk ESP32. Pilih board ESP32 Dev Module."
#endif
#define BOARD_NAME "esp32"

#include <WiFi.h>
#include <HTTPClient.h>
#include <Update.h>
#include <WiFiClientSecure.h>
#include <ArduinoJson.h>
#include <EEPROM.h>
#include <Wire.h>
#include <time.h>
#include <LiquidCrystal_I2C.h>
#include <ESP32Servo.h>

// ---- Versi firmware: NAIKKAN di setiap biner baru, harus sama dengan manifest ----
const char* FW_VERSION = "1.0.0";
const unsigned long BLINK_INTERVAL_MS = 1000;   // penanda visual versi (LED bawaan)

// ---- Injeksi kesalahan untuk pengujian (KEMBALIKAN ke 0 setelah uji) ----
//  0 = normal
//  1 = health check gagal (mis. sensor dianggap tidak merespons)
//  2 = crash saat boot (penulisan ke pointer null)
#define FAULT_MODE 0

const int LED_PIN = 2;

// ================== Tipe data (diletakkan sebelum fungsi apa pun) ==================
struct SemVer {
  int major = 0, minor = 0, patch = 0;
};

struct FwInfo {
  String version;
  String url;
  String md5;
  size_t size = 0;
};

// Disimpan di flash (EEPROM emulasi), bertahan walau reboot atau OTA.
struct OtaState {
  uint32_t magic;
  char pending[16];      // versi yang sedang dalam masa percobaan
  uint8_t attempts;      // jumlah boot percobaan
  char blacklisted[16];  // versi yang pernah gagal: jangan dipasang lagi
  char lastGood[16];     // versi terakhir yang lolos health check
};

const uint32_t STATE_MAGIC = 0x4F544131;  // "OTA1"
OtaState st;
bool trialBoot = false;
bool versionMismatch = false;

WiFiClient plainClient;
WiFiClientSecure secureClient;

unsigned long lastCheck = 0;
unsigned long lastBlink = 0;

// ================== Perangkat SmartBin: LCD + servo ==================
LiquidCrystal_I2C lcd(LCD_ADDR, 16, 2);
Servo servoPemilah;

const unsigned long JEDA_DEMO_MS = 2000;   // jeda antar posisi di mode DEMO
const int LANGKAH_DERAJAT = 2;             // gerak halus: derajat per langkah
const int JEDA_LANGKAH_MS = 15;            // gerak halus: jeda per langkah

int sudutSaatIni = SUDUT_NETRAL;
const char* posisiSaatIni = "NETRAL";
unsigned int siklus = 0;
bool modeDemo = true;
unsigned long terakhirDemo = 0;
int langkahDemo = 0;

// Tampilkan dua baris teks bebas (maks 16 karakter per baris)
void tampilPesan(const char* a, const char* b) {
  char l1[17], l2[17];
  snprintf(l1, sizeof(l1), "%-16.16s", a);
  snprintf(l2, sizeof(l2), "%-16.16s", b);
  lcd.setCursor(0, 0);
  lcd.print(l1);
  lcd.setCursor(0, 1);
  lcd.print(l2);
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

void initServo() {
  ESP32PWM::allocateTimer(0);
  ESP32PWM::allocateTimer(1);
  ESP32PWM::allocateTimer(2);
  ESP32PWM::allocateTimer(3);
  servoPemilah.setPeriodHertz(50);
  servoPemilah.attach(PIN_SERVO, 500, 2500);
  servoPemilah.write(SUDUT_NETRAL);
  sudutSaatIni = SUDUT_NETRAL;
  Serial.printf("[Servo] attach GPIO %d -> attached=%d\n", PIN_SERVO, servoPemilah.attached());
}

// Gerak servo bertahap supaya lonjakan arus kecil (mengurangi risiko brownout)
void gerakHalus(int target) {
  while (sudutSaatIni != target) {
    if (sudutSaatIni < target) sudutSaatIni = min(sudutSaatIni + LANGKAH_DERAJAT, target);
    else                       sudutSaatIni = max(sudutSaatIni - LANGKAH_DERAJAT, target);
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

// ================== Penyimpanan status OTA ==================
void saveState() {
  EEPROM.put(0, st);
  EEPROM.commit();
}

void loadState() {
  EEPROM.begin(sizeof(OtaState));
  EEPROM.get(0, st);
  if (st.magic != STATE_MAGIC) {             // pertama kali / flash kosong
    memset(&st, 0, sizeof(st));
    st.magic = STATE_MAGIC;
    strlcpy(st.lastGood, FW_VERSION, sizeof(st.lastGood));
    saveState();
  }
}

void printState() {
  Serial.printf("[State] pending='%s' attempts=%u blacklisted='%s' lastGood='%s'\n",
                st.pending, st.attempts, st.blacklisted, st.lastGood);
}

// ================== Utilitas ==================
bool parseSemVer(const String& s, SemVer& v) {
  return sscanf(s.c_str(), "%d.%d.%d", &v.major, &v.minor, &v.patch) == 3;
}

int compareSemVer(const SemVer& a, const SemVer& b) {
  if (a.major != b.major) return a.major - b.major;
  if (a.minor != b.minor) return a.minor - b.minor;
  return a.patch - b.patch;
}

// Kondisi aman SmartBin: servo pemilah ke NETRAL (tertutup) dan ditahan di sana.
// Selama OTA dan reboot, loop() berhenti. PWM servo tetap keluar dari hardware LEDC
// sampai reboot, jadi servo tidak bergerak sendiri.
void enterSafeState() {
  if (servoPemilah.attached()) {
    posisiSaatIni = "NETRAL";
    gerakHalus(SUDUT_NETRAL);
  }
}

void connectWiFi() {
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASS);
  Serial.print("[WiFi] Menghubungkan");
  tampilPesan("Wi-Fi...", WIFI_SSID);
  unsigned long t0 = millis();
  while (WiFi.status() != WL_CONNECTED) {
    delay(250);
    Serial.print(".");
    if (millis() - t0 > 20000UL) {
      Serial.println("\n[WiFi] Gagal tersambung 20 detik. Restart.");
      ESP.restart();
    }
  }
  Serial.printf("\n[WiFi] Tersambung. IP: %s\n", WiFi.localIP().toString().c_str());
}

void syncClock() {
  configTime(7 * 3600, 0, "pool.ntp.org", "time.google.com");
  Serial.print("[NTP] Sinkronisasi jam");
  unsigned long t0 = millis();
  while (time(nullptr) < 1700000000 && millis() - t0 < 15000UL) {
    delay(300);
    Serial.print(".");
  }
  Serial.println(time(nullptr) >= 1700000000 ? " OK" : " GAGAL (HTTPS bisa ditolak)");
}

void setupSecureClient() {
  secureClient.setCACert(ROOT_CA_PEM);
}

WiFiClient& clientFor(const String& url) {
  if (url.startsWith("https://")) return secureClient;
  return plainClient;
}

// ================== Manifest & instalasi (sama dengan Pertemuan 2) ==================
bool fetchManifest(JsonDocument& doc) {
  String url = String(SERVER_BASE) + "/" + GROUP_ID + "/manifest-" + BOARD_NAME + ".json";
  Serial.printf("[Manifest] GET %s\n", url.c_str());
  HTTPClient http;
  http.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);
  http.setTimeout(10000);
  if (!http.begin(clientFor(url), url)) return false;
  int code = http.GET();
  if (code != HTTP_CODE_OK) {
    Serial.printf("[Manifest] Gagal, HTTP %d (%s)\n", code, http.errorToString(code).c_str());
    http.end();
    return false;
  }
  String body = http.getString();
  http.end();
  DeserializationError err = deserializeJson(doc, body);
  if (err) {
    Serial.printf("[Manifest] JSON rusak: %s\n", err.c_str());
    return false;
  }
  const char* board = doc["board"] | "";
  if (strcmp(board, BOARD_NAME) != 0) {
    Serial.printf("[Manifest] Ditolak: untuk board '%s', perangkat ini '%s'\n", board, BOARD_NAME);
    return false;
  }
  return true;
}

bool readFw(JsonObjectConst o, FwInfo& fw) {
  if (o.isNull()) return false;
  fw.version = o["version"] | "";
  fw.url     = o["url"] | "";
  fw.md5     = o["md5"] | "";
  fw.size    = o["size"] | 0;
  return fw.version.length() > 0 && fw.url.length() > 0 &&
         fw.md5.length() == 32 && fw.size > 0;
}

bool installFirmware(const FwInfo& fw) {
  Serial.printf("[OTA] Mengunduh v%s (%u byte)\n", fw.version.c_str(), (unsigned)fw.size);
  enterSafeState();
  tampilPesan("Update OTA...", "Jangan cabut daya");
  HTTPClient http;
  http.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);
  http.setTimeout(15000);
  if (!http.begin(clientFor(fw.url), fw.url)) return false;
  int code = http.GET();
  if (code != HTTP_CODE_OK) {
    Serial.printf("[OTA] Unduh gagal, HTTP %d\n", code);
    http.end();
    return false;
  }
  int len = http.getSize();
  if (len > 0 && (size_t)len != fw.size) {
    Serial.println("[OTA] Ukuran tidak cocok dengan manifest. Dibatalkan.");
    http.end();
    return false;
  }
  if (!Update.begin(fw.size)) {
    Update.printError(Serial);
    http.end();
    return false;
  }
  Update.setMD5(fw.md5.c_str());
  size_t written = Update.writeStream(http.getStream());
  Serial.printf("[OTA] Tertulis %u/%u byte\n", (unsigned)written, (unsigned)fw.size);
  bool ok = Update.end();
  http.end();
  if (!ok) {
    Serial.print("[OTA] Verifikasi gagal: ");
    Update.printError(Serial);
    return false;
  }
  return true;
}

// ================== Health gate & rollback ==================

// Uji fungsi inti SmartBin: servo harus ter-attach. Servo tidak digerakkan di sini
// supaya health check tidak menarik arus besar saat masa percobaan.
bool projectHealthCheck() {
  if (!servoPemilah.attached()) {
    Serial.println("[Health] GAGAL: servo tidak ter-attach");
    return false;
  }
  return true;
}

bool runHealthCheck() {
  bool ok = true;
  Serial.println("[Health] Menjalankan health check...");

  if (WiFi.status() != WL_CONNECTED) {
    Serial.println("[Health] GAGAL: Wi-Fi tidak tersambung");
    ok = false;
  }
  uint32_t heap = ESP.getFreeHeap();
  if (heap < MIN_FREE_HEAP) {
    Serial.printf("[Health] GAGAL: heap %u < %u\n", (unsigned)heap, (unsigned)MIN_FREE_HEAP);
    ok = false;
  }
#if HEALTH_I2C_ADDR
  // Wire sudah di-begin di setup()
  Wire.beginTransmission(HEALTH_I2C_ADDR);
  if (Wire.endTransmission() != 0) {
    Serial.printf("[Health] GAGAL: perangkat I2C 0x%02X (LCD) tidak merespons\n", HEALTH_I2C_ADDR);
    ok = false;
  }
#endif
  if (!projectHealthCheck()) {
    Serial.println("[Health] GAGAL: uji fungsi proyek");
    ok = false;
  }
#if FAULT_MODE == 1
  Serial.println("[FAULT] Injeksi: health check dipaksa gagal");
  ok = false;
#endif
  Serial.println(ok ? "[Health] LULUS" : "[Health] TIDAK LULUS");
  return ok;
}

void confirmFirmware() {
  st.pending[0] = '\0';
  st.attempts = 0;
  strlcpy(st.lastGood, FW_VERSION, sizeof(st.lastGood));
  saveState();
  trialBoot = false;
  Serial.printf("[SafeOTA] v%s dikonfirmasi VALID\n", FW_VERSION);
}

void rollback(const char* reason, const char* badVersion) {
  Serial.printf("[SafeOTA] ROLLBACK v%s: %s\n", badVersion, reason);
  tampilPesan("ROLLBACK", badVersion);
  strlcpy(st.blacklisted, badVersion, sizeof(st.blacklisted));
  saveState();   // pending & attempts dibiarkan agar rollback dicoba lagi bila gagal

  JsonDocument doc;
  FwInfo stable;
  if (fetchManifest(doc) && readFw(doc["stable"].as<JsonObjectConst>(), stable)) {
    if (installFirmware(stable)) {
      st.pending[0] = '\0';
      st.attempts = 0;
      strlcpy(st.lastGood, stable.version.c_str(), sizeof(st.lastGood));
      saveState();
      Serial.printf("[SafeOTA] Kembali ke v%s. Reboot...\n", stable.version.c_str());
      delay(500);
      ESP.restart();
    }
  }
  // Tanpa server, rollback tingkat aplikasi tidak bisa berjalan.
  Serial.println("[SafeOTA] Rollback gagal (server/manifest). Coba lagi 30 detik.");
  tampilPesan("Rollback gagal", "Coba 30 detik");
  enterSafeState();
  delay(30000);
  ESP.restart();
}

// Dipanggil sangat awal saat boot, sebelum kode yang mungkin crash.
void beginBootCheck() {
  if (st.pending[0] != '\0' && strcmp(st.pending, FW_VERSION) == 0) {
    st.attempts++;
    saveState();
    trialBoot = true;
    Serial.printf("[SafeOTA] TRIAL BOOT v%s, percobaan %u/%u\n",
                  FW_VERSION, st.attempts, (unsigned)MAX_TRIAL_BOOTS);
  } else if (st.pending[0] != '\0') {
    // Manifest bilang v'pending', tetapi biner yang berjalan melapor versi lain.
    // Biasanya FW_VERSION lupa dinaikkan. Biner ini tidak bisa dipercaya:
    // setelah Wi-Fi tersambung, perangkat kembali ke versi stable.
    Serial.printf("[SafeOTA] PERINGATAN: manifest v%s tetapi biner melapor v%s\n",
                  st.pending, FW_VERSION);
    versionMismatch = true;
  }
}

void checkForUpdate() {
  JsonDocument doc;
  if (!fetchManifest(doc)) return;

  FwInfo latest;
  if (!readFw(doc["latest"].as<JsonObjectConst>(), latest)) {
    Serial.println("[Manifest] Entri 'latest' tidak lengkap");
    return;
  }
  SemVer cur, next;
  if (!parseSemVer(FW_VERSION, cur) || !parseSemVer(latest.version, next)) {
    Serial.println("[Manifest] Format versi harus MAJOR.MINOR.PATCH");
    return;
  }
  Serial.printf("[Versi] Berjalan v%s | Server v%s\n", FW_VERSION, latest.version.c_str());

  if (latest.version == st.blacklisted) {
    Serial.println("[Versi] Versi server ada di blacklist (pernah gagal). Diabaikan.");
    return;
  }
  if (compareSemVer(next, cur) <= 0) {
    Serial.println("[Versi] Tidak ada versi yang lebih baru.");
    return;
  }
  if (installFirmware(latest)) {
    strlcpy(st.pending, latest.version.c_str(), sizeof(st.pending));
    st.attempts = 0;
    saveState();
    Serial.println("[OTA] Reboot ke firmware baru (masa percobaan)...");
    tampilPesan("Update selesai", "Reboot...");
    delay(500);
    ESP.restart();
  }
  tampilkanLCD();   // update gagal: kembali ke tampilan normal
}

// ================== Kontrol Serial & siklus demo ==================
void cekSerial() {
  while (Serial.available()) {
    char c = tolower(Serial.read());
    switch (c) {
      case 'u': checkForUpdate(); break;
      case 's': printState(); break;
      case 'n': pindahKe(SUDUT_NETRAL, "NETRAL"); break;
      case 'o': pindahKe(SUDUT_ORGANIK, "ORGANIK"); break;
      case 'a': pindahKe(SUDUT_ANORGANIK, "ANORGANIK"); break;
      case 'd':
        modeDemo = !modeDemo;
        terakhirDemo = millis();
        Serial.printf("Mode sekarang: %s\n", modeDemo ? "DEMO" : "MANUAL");
        tampilkanLCD();
        break;
      default: break;
    }
  }
}

void jalankanDemo() {
  if (!modeDemo || millis() - terakhirDemo < JEDA_DEMO_MS) return;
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

// ================== Program utama ==================
void setup() {
  Serial.begin(115200);
  delay(500);
  pinMode(LED_PIN, OUTPUT);
  Serial.printf("\n=== %s | %s | firmware v%s ===\n", GROUP_ID, BOARD_NAME, FW_VERSION);

  // Hitung percobaan boot SEBELUM kode lain, supaya crash pun ikut terhitung
  loadState();
  beginBootCheck();
  printState();

  initServo();
  enterSafeState();

  Wire.begin(I2C_SDA, I2C_SCL);
  lcd.init();
  lcd.backlight();
  char verBaris[17];
  snprintf(verBaris, sizeof(verBaris), "v%s%s", FW_VERSION, trialBoot ? " TRIAL" : "");
  tampilPesan("SmartBin OTA", verBaris);

  connectWiFi();
  if (String(SERVER_BASE).startsWith("https://")) {
    syncClock();
    setupSecureClient();
  }

  if (versionMismatch) {
    rollback("versi biner tidak sama dengan versi di manifest", st.pending);
  }
  if (trialBoot && st.attempts > MAX_TRIAL_BOOTS) {
    rollback("terlalu banyak crash/reboot saat masa percobaan", FW_VERSION);
  }

#if FAULT_MODE == 2
  if (trialBoot) {
    Serial.println("[FAULT] Injeksi: crash (tulis ke pointer null)");
    delay(100);
    volatile int* p = nullptr;
    *p = 42;
  }
#endif

  if (trialBoot) {
    if (runHealthCheck()) confirmFirmware();
    else rollback("health check gagal", FW_VERSION);
  }

  Serial.println("Ketik 'u' cek update, 's' status, n/o/a servo, d ganti mode.");
  checkForUpdate();
  lastCheck = millis();
  terakhirDemo = millis();
  tampilkanLCD();
}

void loop() {
  if (millis() - lastCheck >= CHECK_INTERVAL_MS) {
    lastCheck = millis();
    checkForUpdate();
  }
  cekSerial();
  jalankanDemo();
  if (millis() - lastBlink >= BLINK_INTERVAL_MS) {
    lastBlink = millis();
    digitalWrite(LED_PIN, !digitalRead(LED_PIN));
  }
}
