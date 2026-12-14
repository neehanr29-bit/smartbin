/*
 * Praktikum OTA - Pertemuan 2: Pull OTA dengan manifest
 * Board  : NodeMCU ESP8266 atau ESP32 DevKit (satu kode untuk keduanya)
 * Library: ArduinoJson versi 7.x (Library Manager, oleh Benoit Blanchon)
 *
 * Alur: ambil manifest -> cek board -> bandingkan versi (semver, hanya naik)
 *       -> unduh biner -> tulis ke flash sambil hitung MD5 -> verifikasi -> reboot
 */
#include "config.h"
#include "root_ca.h"

#if defined(ESP8266)
  #include <ESP8266WiFi.h>
  #include <ESP8266HTTPClient.h>
  #include <Updater.h>
  #define BOARD_NAME "esp8266"
#elif defined(ESP32)
  #include <WiFi.h>
  #include <HTTPClient.h>
  #include <Update.h>
  #define BOARD_NAME "esp32"
#else
  #error "Board tidak didukung. Pilih NodeMCU 1.0 (ESP8266) atau ESP32 Dev Module."
#endif
#include <WiFiClientSecure.h>
#include <ArduinoJson.h>
#include <time.h>

// ---- Versi firmware: NAIKKAN di setiap biner baru, harus sama dengan manifest ----
const char* FW_VERSION = "1.3.1";
const unsigned long BLINK_INTERVAL_MS = 200;    // penanda visual versi

const int LED_PIN = 2;

// ================== Tipe data (diletakkan sebelum fungsi apa pun) ==================
struct SemVer {
  int major = 0, minor = 0, patch = 0;
};

struct FwInfo {
  String version;
  String url;
  String md5;      // 32 karakter heksadesimal
  size_t size = 0; // byte
};

// ================== Klien jaringan ==================
WiFiClient plainClient;
WiFiClientSecure secureClient;
#if defined(ESP8266)
BearSSL::X509List trustAnchors(ROOT_CA_PEM);
#endif

unsigned long lastCheck = 0;
unsigned long lastBlink = 0;

// ================== Utilitas ==================
bool parseSemVer(const String& s, SemVer& v) {
  return sscanf(s.c_str(), "%d.%d.%d", &v.major, &v.minor, &v.patch) == 3;
}

// <0 jika a lebih lama, 0 jika sama, >0 jika a lebih baru
int compareSemVer(const SemVer& a, const SemVer& b) {
  if (a.major != b.major) return a.major - b.major;
  if (a.minor != b.minor) return a.minor - b.minor;
  return a.patch - b.patch;
}

void enterSafeState() {
  // TODO(proyek): matikan pompa/motor, kunci servo, dsb. sebelum unduh & reboot
}

void connectWiFi() {
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASS);
  Serial.print("[WiFi] Menghubungkan");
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

// Validasi sertifikat butuh jam yang benar (masa berlaku sertifikat).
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
#if defined(ESP8266)
  secureClient.setTrustAnchors(&trustAnchors);
#else
  secureClient.setCACert(ROOT_CA_PEM);
#endif
}

// Pilih klien sesuai skema URL. HTTPS selalu memverifikasi Root CA (tanpa setInsecure).
WiFiClient& clientFor(const String& url) {
  if (url.startsWith("https://")) return secureClient;
  return plainClient;
}

// ================== Manifest ==================
bool fetchManifest(JsonDocument& doc) {
  String url = String(SERVER_BASE) + "/" + GROUP_ID + "/manifest-" + BOARD_NAME + ".json";
  Serial.printf("[Manifest] GET %s\n", url.c_str());

  HTTPClient http;
  http.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);
  http.setTimeout(10000);
  if (!http.begin(clientFor(url), url)) {
    Serial.println("[Manifest] URL tidak valid");
    return false;
  }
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

// ================== Instalasi ==================
bool installFirmware(const FwInfo& fw) {
  Serial.printf("[OTA] Mengunduh v%s (%u byte) dari %s\n",
                fw.version.c_str(), (unsigned)fw.size, fw.url.c_str());
  enterSafeState();

  HTTPClient http;
  http.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);
  http.setTimeout(15000);
  if (!http.begin(clientFor(fw.url), fw.url)) {
    Serial.println("[OTA] URL biner tidak valid");
    return false;
  }
  int code = http.GET();
  if (code != HTTP_CODE_OK) {
    Serial.printf("[OTA] Unduh gagal, HTTP %d (%s)\n", code, http.errorToString(code).c_str());
    http.end();
    return false;
  }
  int len = http.getSize();   // -1 jika server tidak mengirim Content-Length
  if (len > 0 && (size_t)len != fw.size) {
    Serial.printf("[OTA] Ukuran tidak cocok: server %d, manifest %u. Dibatalkan.\n",
                  len, (unsigned)fw.size);
    http.end();
    return false;
  }

  if (!Update.begin(fw.size)) {          // gagal jika slot/ruang OTA tidak cukup
    Update.printError(Serial);
    http.end();
    return false;
  }
  Update.setMD5(fw.md5.c_str());         // MD5 dihitung selama penulisan

  size_t written = Update.writeStream(http.getStream());
  Serial.printf("[OTA] Tertulis %u/%u byte\n", (unsigned)written, (unsigned)fw.size);

  bool ok = Update.end();                // gagal jika belum lengkap ATAU MD5 beda
  http.end();
  if (!ok) {
    Serial.print("[OTA] Verifikasi gagal: ");
    Update.printError(Serial);
    return false;
  }
  Serial.println("[OTA] Biner terverifikasi (ukuran + MD5).");
  return true;
}

void checkForUpdate() {
  JsonDocument doc;
  if (!fetchManifest(doc)) return;

  const char* board = doc["board"] | "";
  if (strcmp(board, BOARD_NAME) != 0) {
    Serial.printf("[Manifest] Ditolak: untuk board '%s', perangkat ini '%s'\n", board, BOARD_NAME);
    return;
  }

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

  // Hanya naik versi. Versi sama atau lebih lama diabaikan (mencegah downgrade).
  if (compareSemVer(next, cur) <= 0) {
    Serial.println("[Versi] Tidak ada versi yang lebih baru.");
    return;
  }

  if (installFirmware(latest)) {
    Serial.println("[OTA] Reboot ke firmware baru...");
    delay(500);
    ESP.restart();
  }
}

// ================== Program utama ==================
void setup() {
  Serial.begin(115200);
  delay(200);
  pinMode(LED_PIN, OUTPUT);
  enterSafeState();

  Serial.printf("\n=== %s | %s | firmware v%s ===\n", GROUP_ID, BOARD_NAME, FW_VERSION);
  connectWiFi();
  if (String(SERVER_BASE).startsWith("https://")) {
    syncClock();
    setupSecureClient();
  }
  Serial.println("Ketik 'u' di Serial Monitor untuk cek update sekarang.");
  checkForUpdate();
  lastCheck = millis();
}

void loop() {
  if (millis() - lastCheck >= CHECK_INTERVAL_MS) {
    lastCheck = millis();
    checkForUpdate();
  }
  if (Serial.available() && Serial.read() == 'u') {
    checkForUpdate();
  }
  if (millis() - lastBlink >= BLINK_INTERVAL_MS) {
    lastBlink = millis();
    digitalWrite(LED_PIN, !digitalRead(LED_PIN));
  }
  // TODO(proyek): logika sensor/aktuator non-blocking
}
