/*
 * Praktikum OTA - Pertemuan 1: Push OTA di jaringan lokal (LAN)
 * Board : NodeMCU ESP8266 atau ESP32 DevKit (satu kode untuk keduanya)
 * Library: bawaan core (ArduinoOTA), tidak perlu instal tambahan
 */
#include "config.h"

#if defined(ESP8266)
  #include <ESP8266WiFi.h>
  #include <ESP8266mDNS.h>
  #define BOARD_NAME "esp8266"
#elif defined(ESP32)
  #include <WiFi.h>
  #include <ESPmDNS.h>
  #define BOARD_NAME "esp32"
#else
  #error "Board tidak didukung. Pilih NodeMCU 1.0 (ESP8266) atau ESP32 Dev Module."
#endif
#include <ArduinoOTA.h>
#if defined(ESP32)
  #include <ESP32Servo.h>   // servo pemilah SmartBin (library ESP32Servo)
#endif

// ---- Servo pemilah SmartBin (hanya ESP32) ----
#if defined(ESP32)
const int PIN_SERVO = 19;        // baris D19 (header kanan): kuning=S, merah=V, coklat=G
const int SUDUT_NETRAL = 90;     // posisi aman: netral/tertutup
Servo servoPemilah;
#endif

// ---- Versi firmware: NAIKKAN setiap kali membuat versi baru ----
const char* FW_VERSION = "1.0.0";

// ---- Penanda visual versi: ubah ke 200 pada versi 1.1.0 ----
const unsigned long BLINK_INTERVAL_MS = 1000;

const int LED_PIN = 2;           // LED bawaan: GPIO2 (NodeMCU D4 / ESP32 DevKit)
unsigned long lastBlink = 0;

String hostName() {
  return String("iot-") + GROUP_ID;
}

// Kondisi aman aktuator. Dipanggil saat boot dan SEBELUM transfer OTA,
// karena selama OTA dan reboot, loop() berhenti dan pin bisa mengambang.
void enterSafeState() {
#if defined(ESP32)
  // SmartBin: servo pemilah ke NETRAL dan ditahan. PWM servo tetap keluar dari
  // hardware LEDC selama OTA, jadi servo tidak bergerak sendiri.
  if (!servoPemilah.attached()) {
    ESP32PWM::allocateTimer(0);
    servoPemilah.setPeriodHertz(50);
    servoPemilah.attach(PIN_SERVO, 500, 2500);
  }
  servoPemilah.write(SUDUT_NETRAL);
#endif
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

void setupOTA() {
  ArduinoOTA.setHostname(hostName().c_str());
  ArduinoOTA.setPassword(OTA_PASSWORD);

  ArduinoOTA.onStart([]() {
    enterSafeState();
    Serial.printf("[OTA] Mulai menerima %s\n",
                  ArduinoOTA.getCommand() == U_FLASH ? "firmware" : "filesystem");
  });
  ArduinoOTA.onEnd([]() {
    Serial.println("\n[OTA] Transfer selesai. Reboot...");
  });
  ArduinoOTA.onProgress([](unsigned int progress, unsigned int total) {
    if (total > 0) Serial.printf("[OTA] Progres: %u%%\r", (progress * 100U) / total);
  });
  ArduinoOTA.onError([](ota_error_t error) {
    Serial.printf("\n[OTA] Error[%u]: ", (unsigned)error);
    switch (error) {
      case OTA_AUTH_ERROR:    Serial.println("password OTA salah"); break;
      case OTA_BEGIN_ERROR:   Serial.println("ruang flash tidak cukup / partisi tanpa OTA"); break;
      case OTA_CONNECT_ERROR: Serial.println("gagal koneksi ke PC"); break;
      case OTA_RECEIVE_ERROR: Serial.println("data terputus di tengah transfer"); break;
      case OTA_END_ERROR:     Serial.println("verifikasi akhir gagal"); break;
      default:                Serial.println("tidak dikenal"); break;
    }
  });

  ArduinoOTA.begin();
  Serial.printf("[OTA] Siap. Hostname: %s (port jaringan di Arduino IDE)\n",
                hostName().c_str());
}

void setup() {
  Serial.begin(115200);
  delay(200);
  pinMode(LED_PIN, OUTPUT);
  enterSafeState();

  Serial.printf("\n=== %s | %s | firmware v%s ===\n", GROUP_ID, BOARD_NAME, FW_VERSION);
  connectWiFi();
  setupOTA();
}

void loop() {
  // handle() harus dipanggil sesering mungkin: jangan pakai delay() panjang.
  ArduinoOTA.handle();

  if (millis() - lastBlink >= BLINK_INTERVAL_MS) {
    lastBlink = millis();
    digitalWrite(LED_PIN, !digitalRead(LED_PIN));
  }

  // TODO(proyek): logika sensor/aktuator dengan pewaktu millis(), bukan delay().
}
