# SmartBin

Prototipe tong sampah pemilah berbasis **ESP32**. Servo **MG996R** memutar penyekat ke posisi
*organik* atau *anorganik*, dan LCD I2C 16x2 menampilkan status.

## Komponen

| Komponen | Keterangan |
|---|---|
| ESP32 Dev Module (30 pin) + expansion board | Header S-V-G per pin, jumper pemilih tegangan |
| Servo MG996R | Pemilah, sinyal di GPIO 13 |
| LCD 16x2 + modul I2C | Alamat 0x27 (atau 0x3F) |

## Library Arduino

Pasang lewat Library Manager:

- `ESP32Servo`
- `LiquidCrystal I2C` (Frank de Brabander)

Board: **ESP32 Dev Module** (core Espressif `esp32`).

## Wiring

| Perangkat | Pin ESP32 | Catatan |
|---|---|---|
| Servo sinyal (oranye/kuning) | GPIO 13 (**S** di baris D13) | |
| Servo daya (merah) | **V** di baris D13 | Jumper expansion board harus di **5V + V** |
| Servo ground (coklat) | **G** di baris D13 | |
| LCD SDA | GPIO 21 | Header I2C kanan bawah |
| LCD SCL | GPIO 22 | Header I2C kanan bawah |
| LCD VCC / GND | VCC / GND header I2C | |

Urutan header I2C expansion board dari atas ke bawah: **D22 (SCL), D21 (SDA), VCC, GND**.
Kabel LCD (GND, VCC, SDA, SCL) harus dipasang terbalik, dengan GND di bawah.

## Cara pakai

1. Buka `smartbin.ino` di Arduino IDE, pilih board **ESP32 Dev Module** dan port yang sesuai.
2. Upload, lalu buka Serial Monitor (**115200 baud**).
3. Default-nya mode **DEMO**: servo berputar otomatis NETRAL → ORGANIK → NETRAL → ANORGANIK.
4. Kirim huruf di Serial Monitor untuk kontrol manual:

| Perintah | Aksi |
|---|---|
| `n` | Servo ke NETRAL (90°) |
| `o` | Servo ke ORGANIK (30°) |
| `a` | Servo ke ANORGANIK (150°) |
| `d` | Ganti mode DEMO / MANUAL |
| `?` | Bantuan |

Huruf di pojok kanan bawah LCD menunjukkan mode (`D` = demo, `M` = manual).

## Daya servo

MG996R menarik arus besar saat mulai bergerak. Dari USB laptop biasanya kurang, dan gejalanya
board **reset berulang** (`POWERON_RESET` / "Brownout detector was triggered") atau servo diam.

- Atur jumper pemilih tegangan expansion board ke **5V** (bukan 3.3V).
- Beri daya dari charger 5 V ≥ 2 A lewat port USB-C "USB5V" dengan kabel USB-A ke USB-C.
  Port itu hanya untuk daya, bukan data. Upload kode lewat micro-USB modul ESP32.
- Jack DC expansion board menerima **6.5–16 V**, bukan 5 V.
- Hubungkan GND sumber daya servo ke GND board.

## Pemecahan masalah

| Gejala | Penyebab umum |
|---|---|
| LCD hanya menampilkan satu baris kotak hitam | Kabel I2C salah pin/urutan, jumper di 3.3V, atau kontras (trimmer biru di belakang LCD) |
| LCD kosong, scan I2C menemukan `0x3F` | Ubah `LCD_ADDR` di `smartbin.ino` |
| Board reset berulang saat servo terpasang | Daya kurang, lihat bagian Daya servo |
| `GAGAL attach servo` di Serial Monitor | Cek versi library `ESP32Servo` dan nomor pin |

## Sketch tes

Folder `tests/` berisi sketch diagnosa yang berdiri sendiri (buka dan upload satu per satu):

- `tests/tes_dasar` : hanya Serial + LED bawaan, untuk menguji board dan kabel USB.
- `tests/tes_servo_raw` : menggerakkan servo dengan PWM LEDC langsung tanpa library ESP32Servo.
  Ubah `PIN_SERVO` di dalamnya sesuai pin yang dipakai.
