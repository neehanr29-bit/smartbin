/*
  tes_durabilitas.ino - pencatat tes durabilitas ESP32 (Bab 4: TC-DUR-01 dan TC-DUR-02)

  Setiap LOG_INTERVAL_MS dicatat satu baris CSV di Serial Monitor (115200):
    detik_hidup, free_heap, min_free_heap, wifi, rssi, boot_ke, alasan_reset, reconnect, reconnect_terakhir_ms

  - TC-DUR-01 (24 jam): jalankan 24 jam, lihat free_heap stabil dan boot_ke tidak bertambah.
  - TC-DUR-02 (reconnect): matikan hotspot/router 5 menit, nyalakan lagi. Waktu sampai tersambung
    kembali tercatat sebagai reconnect_terakhir_ms, dan jumlahnya di kolom reconnect.

  Perintah Serial: s = ringkasan, r = reset penghitung boot (NVS).
  Salin config.example.h menjadi config.h lalu isi Wi-Fi.
*/

#include <WiFi.h>
#include <Preferences.h>
#include "config.h"

const unsigned long LOG_INTERVAL_MS = 60000UL;  // 1 menit

Preferences prefs;
uint32_t bootKe = 0;
String alasanReset;

volatile bool terputus = false;
volatile unsigned long tPutus = 0;
volatile unsigned long reconnectTerakhirMs = 0;
volatile uint32_t jumlahReconnect = 0;
uint32_t minHeapSemua = 0xFFFFFFFF;
unsigned long tLogTerakhir = 0;

const char* namaAlasanReset(esp_reset_reason_t r) {
  switch (r) {
    case ESP_RST_POWERON:  return "POWERON";
    case ESP_RST_SW:       return "SW_RESET";
    case ESP_RST_PANIC:    return "PANIC";
    case ESP_RST_INT_WDT:  return "INT_WDT";
    case ESP_RST_TASK_WDT: return "TASK_WDT";
    case ESP_RST_WDT:      return "WDT";
    case ESP_RST_DEEPSLEEP:return "DEEPSLEEP";
    case ESP_RST_BROWNOUT: return "BROWNOUT";
    default:               return "LAINNYA";
  }
}

void onWiFiEvent(WiFiEvent_t event) {
  if (event == ARDUINO_EVENT_WIFI_STA_DISCONNECTED) {
    if (!terputus) { terputus = true; tPutus = millis(); }
  } else if (event == ARDUINO_EVENT_WIFI_STA_GOT_IP) {
    if (terputus) {
      reconnectTerakhirMs = millis() - tPutus;
      jumlahReconnect++;
      terputus = false;
    }
  }
}

void cetakHeader() {
  Serial.println("detik_hidup,free_heap,min_free_heap,wifi,rssi,boot_ke,alasan_reset,reconnect,reconnect_terakhir_ms");
}

void cetakBaris() {
  uint32_t heap = ESP.getFreeHeap();
  uint32_t minHeap = ESP.getMinFreeHeap();
  if (minHeap < minHeapSemua) minHeapSemua = minHeap;
  bool ok = WiFi.status() == WL_CONNECTED;
  Serial.printf("%lu,%u,%u,%s,%d,%u,%s,%u,%lu\n",
                millis() / 1000UL, (unsigned)heap, (unsigned)minHeap,
                ok ? "OK" : "PUTUS", ok ? WiFi.RSSI() : 0,
                (unsigned)bootKe, alasanReset.c_str(),
                (unsigned)jumlahReconnect, reconnectTerakhirMs);
}

void cetakRingkasan() {
  Serial.println("--- RINGKASAN ---");
  Serial.printf("Uptime         : %lu detik (%.2f jam)\n", millis() / 1000UL, millis() / 3600000.0);
  Serial.printf("Boot ke        : %u (alasan reset terakhir: %s)\n", (unsigned)bootKe, alasanReset.c_str());
  Serial.printf("Free heap saat ini : %u byte\n", (unsigned)ESP.getFreeHeap());
  Serial.printf("Heap minimum terendah: %u byte\n", (unsigned)minHeapSemua);
  Serial.printf("Reconnect      : %u kali, terakhir %lu ms\n", (unsigned)jumlahReconnect, reconnectTerakhirMs);
  Serial.println("-----------------");
}

void setup() {
  Serial.begin(115200);
  delay(300);

  prefs.begin("durab", false);
  bootKe = prefs.getUInt("boot", 0) + 1;
  prefs.putUInt("boot", bootKe);
  alasanReset = namaAlasanReset(esp_reset_reason());

  Serial.printf("\n=== TES DURABILITAS | boot ke-%u | reset: %s ===\n", (unsigned)bootKe, alasanReset.c_str());

  WiFi.onEvent(onWiFiEvent);
  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(true);
  WiFi.begin(WIFI_SSID, WIFI_PASS);
  Serial.print("Menghubungkan Wi-Fi");
  unsigned long t0 = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - t0 < 20000UL) { delay(250); Serial.print("."); }
  Serial.println(WiFi.status() == WL_CONNECTED ? " tersambung" : " GAGAL (akan dicoba terus)");
  if (WiFi.status() == WL_CONNECTED) Serial.println(WiFi.localIP());

  cetakHeader();
  cetakBaris();
  tLogTerakhir = millis();
}

void loop() {
  if (millis() - tLogTerakhir >= LOG_INTERVAL_MS) {
    tLogTerakhir += LOG_INTERVAL_MS;
    cetakBaris();
  }
  if (Serial.available()) {
    char c = Serial.read();
    if (c == 's') cetakRingkasan();
    else if (c == 'r') { prefs.putUInt("boot", 0); Serial.println("Penghitung boot di-reset ke 0 (berlaku pada boot berikutnya)"); }
  }
}
