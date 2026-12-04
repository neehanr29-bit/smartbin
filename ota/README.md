# SmartBin + Praktikum OTA

Kode dan panduan untuk modul praktikum **Update Firmware Over-The-Air (OTA)** (3 pertemuan),
diterapkan pada proyek **Smart Bin** (ESP32 + servo pemilah + LCD I2C).

```
ota/
├── P1_PushOTA/     Pertemuan 1: Push OTA (kode dosen, safe state servo sudah diisi)
├── smartbin_ota/   Pertemuan 3 + integrasi: Pull OTA + health check + rollback + servo + LCD
└── tools/publish_fw.py   Menerbitkan .bin dan membuat manifest (dari dosen)
```

Pertemuan 2 (Pull OTA) memakai `P2_PullOTA` apa adanya dari `kode_praktikum_ota.zip` dosen.
`smartbin_ota` sudah memuat semua fungsi P2 di dalamnya, ditambah health check dan rollback.

## Persiapan (sekali saja)

1. Arduino IDE 2.x, board **ESP32 Dev Module**, **Partition Scheme: "Default 4MB with spiffs"**
   (jangan "Huge APP (No OTA)").
2. Library Manager: **ArduinoJson 7.x** (Benoit Blanchon), `ESP32Servo`, `LiquidCrystal I2C`.
3. Dari asisten/dosen: `GROUP_ID` (mis. `kel04`), password OTA, password Wi-Fi `LAB-IOT-OTA`.
4. Di setiap folder sketch, edit **`config.h`** (bukan file `.ino`). `config.h` tidak ikut ke Git
   karena berisi password. Kalau hilang, salin dari `config.example.h`.

> Sketch ini **belum dikompilasi dengan core ESP32 asli** (hanya ditulis dan diperiksa manual).
> Kalau ada error saat Verify, kirim tulisannya.

## Pertemuan 1: Push OTA (`P1_PushOTA`)

1. Isi `config.h` (GROUP_ID, WIFI_SSID, WIFI_PASS, OTA_PASSWORD). `FW_VERSION = "1.0.0"`,
   `BLINK_INTERVAL_MS = 1000`. Upload lewat **USB**. Catat IP dan hostname `iot-kelXX`.
2. Tutup Serial Monitor. Di Tools → Port harus muncul **Network ports: iot-kelXX**. **[C1.1]**
3. Ubah ke `FW_VERSION = "1.1.0"`, `BLINK_INTERVAL_MS = 200`. Pilih port jaringan, Upload,
   masukkan password OTA. LED berkedip cepat dan Serial Monitor menulis v1.1.0. **[C1.2]**
4. Uji password salah (versi 1.1.1) lalu uji cabut daya di sekitar 50% (versi 1.2.0), upload
   ulang sampai berhasil. **[C1.3]**
5. Safe state: `enterSafeState()` di P1 sudah menahan **servo di NETRAL (90°)**. Sambungkan servo,
   lakukan OTA, rekam video ≤ 30 detik servo tetap diam. **[C1.4]**

## Pertemuan 2: Pull OTA

Gunakan `P2_PullOTA` dari zip dosen dan ikuti modul bagian 5. Alur server lokal:

```powershell
cd ota\tools
python publish_fw.py --root ..\server_root --base-url http://<IP-LAPTOP>:8000 `
  --group kelXX --board esp32 --version 1.0.0 --channel both `
  --bin "<path>\P2_PullOTA.ino.bin"
cd ..
python -m http.server 8000 --directory server_root
```

File `.bin` dibuat lewat **Sketch → Export Compiled Binary**. Pilih `<nama_sketch>.ino.bin`
(bukan `merged`, `bootloader`, atau `partitions`). Untuk ESP32 biasanya ada di
`build\esp32.esp32.esp32\`.

Uji pengaman: downgrade, MD5 salah, board salah, lupa naik versi **[C2.3]**, lalu HTTPS lewat
GitHub Pages dengan Root CA di `root_ca.h` **[C2.4]**. Jangan pernah memakai `setInsecure()`.

## Pertemuan 3: Safe OTA (`smartbin_ota`)

Firmware ini gabungan P3 dosen dan SmartBin:

| Bagian | Isi untuk SmartBin |
|---|---|
| `enterSafeState()` | Servo digerakkan halus ke NETRAL (90°) dan ditahan |
| `projectHealthCheck()` | Servo harus ter-attach |
| `HEALTH_I2C_ADDR` | `0x27` (LCD harus merespons), diatur di `config.h` |
| Tampilan LCD | Versi saat boot, "Update OTA..." saat unduh, "ROLLBACK" saat rollback |
| Perintah Serial | `u` cek update, `s` status, `n/o/a` servo, `d` ganti mode demo/manual |

Langkah (modul bagian 6.3), memakai `smartbin_ota`:

1. Isi `config.h`. Upload v1.0.0 lewat USB. Export biner, terbitkan dengan `--channel both`.
   Ketik `s` di Serial Monitor dan catat isinya.
2. Update normal: ubah `FW_VERSION` ke 1.1.0, export, terbitkan ke `latest`, ketik `u`.
   Harus terlihat `TRIAL BOOT`, `[Health] LULUS`, dan `VALID`. **[C3.1]**
   Promosikan ke stable: terbitkan biner yang sama dengan `--channel stable`.
3. Health check gagal: `FAULT_MODE 1`, `FW_VERSION "1.2.0"`. Harus rollback ke 1.1.0 dan
   1.2.0 masuk blacklist. **[C3.2]**
4. Crash berulang: `FAULT_MODE 2`, `FW_VERSION "1.2.1"`. Harus crash 3 kali lalu rollback. **[C3.3]**
5. Lupa naik versi: `FAULT_MODE 0`, biner tetap `"1.2.1"` tetapi diterbitkan sebagai 1.2.2.
   Harus muncul peringatan, blacklist, dan rollback.
6. Health check nyata: cabut kabel LCD, terbitkan versi baru. Perangkat harus rollback. Pasang
   kembali, terbitkan versi perbaikan, harus VALID. **[C3.4]**
7. Demo integrasi: ubah satu parameter SmartBin lewat OTA (mis. `SUDUT_ORGANIK` atau
   `JEDA_DEMO_MS`) dan tunjukkan servo tetap aman saat update.

**Sebelum menerbitkan, selalu cek `FAULT_MODE` = 0.** Biner dengan FAULT_MODE selain 0 tidak
boleh jadi stable.

## Catatan keselamatan (dari modul)

- Pakai `GROUP_ID` dan password milik kelompok sendiri.
- Jangan aktifkan Secure Boot atau Flash Encryption.
- Servo MG996R memakai daya terpisah dengan GND disatukan. Brownout saat menulis flash membuat
  update gagal.
- OTA hanya lewat Wi-Fi 2.4 GHz.
