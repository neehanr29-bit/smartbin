#pragma once
// SALINAN CONTOH. Salin file ini menjadi config.h lalu isi data kelompok.
// config.h tidak ikut ke Git karena berisi password.

// ---------------- KELOMPOK ----------------
#define GROUP_ID      "kel01"
#define WIFI_SSID     "LAB-IOT-OTA"
#define WIFI_PASS     "ganti-password-wifi"
#define SERVER_BASE   "http://192.168.10.2:8000"
#define CHECK_INTERVAL_MS 60000UL

// ---------------- Health gate ----------------
#define MAX_TRIAL_BOOTS   3
#define MIN_FREE_HEAP     12000

// ---------------- Perangkat keras SmartBin ----------------
#define PIN_SERVO     13
#define I2C_SDA       21
#define I2C_SCL       22
#define LCD_ADDR      0x27

#define SUDUT_NETRAL     90
#define SUDUT_ORGANIK    30
#define SUDUT_ANORGANIK  150

#define HEALTH_I2C_ADDR   LCD_ADDR
