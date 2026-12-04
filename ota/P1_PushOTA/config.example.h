#pragma once
// ============================================================
//  KONFIGURASI KELOMPOK - isi sesuai lembar pembagian dari dosen
// ============================================================

// ID kelompok WAJIB unik (kel01..kel11). Dipakai sebagai hostname
// "iot-kel01" di jaringan. ID yang sama di dua board = mDNS bentrok.
#define GROUP_ID      "kel01"

// Wi-Fi khusus lab (2.4 GHz, AP/Client Isolation dimatikan)
#define WIFI_SSID     "LAB-IOT-OTA"
#define WIFI_PASS     "ganti-password-wifi"

// Password OTA per kelompok. Jangan pakai password kelompok lain.
#define OTA_PASSWORD  "ganti-password-kelompok"
