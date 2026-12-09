# Rencana Wiring SmartBin (rakit ulang)

Board: ESP32 Dev Module di expansion board 30 pin. Komponen (dari foto rangkaian):
LCD I2C 16x2, servo MG996R, 2 sensor ultrasonik HC-SR04, 1 sensor kelembapan tanah (YL-69 + modul).

> Asumsi: jumlah dan jenis sensor diambil dari foto. Kalau ada yang berbeda, kabari supaya tabel ini dikoreksi.

## Aturan sebelum merakit

1. Jumper kuning expansion board di **5V + V** (dua pin kiri).
2. Pin **D5, D2, D15, D12, D0** jangan dipakai untuk sensor (menentukan mode boot). **TX0/RX0** jangan dipakai (Serial).
3. Pin **D34, D35, VP, VN** hanya input, tidak bisa untuk TRIG atau servo.
4. Pin ADC2 (D25, D26, D27, D14, D13, D12, D4, D2, D15) tidak bisa dibaca saat Wi-Fi aktif. Sensor **analog** wajib di ADC1: D32, D33, D34, D35, VP, VN. Ini penting untuk praktikum OTA.
5. Sumber daya: pakai **satu** sumber saja. Saat servo jalan, pakai charger 5 V minimal 2 A lewat port USB-C "USB5V" (kabel USB-A ke USB-C), dan cabut micro-USB laptop. Untuk upload kode, balik ke micro-USB laptop dan cabut charger.

## Tabel kabel

Kolom "Baris" adalah baris pin S-V-G di expansion board. Header kiri berurutan **S, V, G**. Header kanan berurutan **G, V, S** (terbalik).

| Komponen | Pin komponen | Sambung ke | Catatan |
|---|---|---|---|
| LCD I2C | GND | GND header I2C (kanan bawah) | Header I2C dari atas ke bawah: D22, D21, VCC, GND |
| | VCC | VCC header I2C | |
| | SDA | D21 (GPIO 21) | |
| | SCL | D22 (GPIO 22) | |
| Servo MG996R | Kuning (sinyal) | **S** baris D19 (kanan) | GPIO 19 |
| | Merah | **V** baris D19 | 5 V |
| | Coklat | **G** baris D19 | |
| Ultrasonik 1 | VCC | **V** baris D23 | 5 V |
| | GND | **G** baris D23 | |
| | TRIG | **S** baris D23 | GPIO 23 |
| | ECHO | **S** baris D18, **lewat pembagi tegangan** | GPIO 18 |
| Ultrasonik 2 | VCC | **V** baris D17 | 5 V |
| | GND | **G** baris D17 | |
| | TRIG | **S** baris D17 | GPIO 17 |
| | ECHO | **S** baris D16, **lewat pembagi tegangan** | GPIO 16 |
| Kelembapan tanah | VCC | **3.3V** (kotak daya kiri bawah, dua baris bawah) | Bukan 5 V |
| | GND | GND (kotak daya kiri bawah) | |
| | AO | **S** baris D33 (kiri) | GPIO 33, ADC1 |
| | DO | tidak dipakai | |

### ECHO butuh pembagi tegangan

ECHO HC-SR04 biasa mengeluarkan **5 V**, sedangkan pin ESP32 dirancang untuk **3,3 V**. Sambungan langsung sering
tetap berfungsi, tetapi di luar spesifikasi dan berisiko pada pin dalam jangka panjang. Untuk prototipe atau demo
singkat tanpa pembagi masih bisa diterima. Untuk dipakai lama, pasang pembagi sederhana per sensor. Modul 3,3 V
seperti HC-SR04P tidak membutuhkannya:

```
ECHO ──[ 1 kΩ ]──┬── ke pin ESP32 (D18 / D16)
                 │
               [ 2 kΩ ]
                 │
                GND
```

(Boleh 10 kΩ dan 20 kΩ.) Kalau belum punya resistor, tes singkat saja dulu, lalu beli resistornya.

### Kelembapan tanah di 3.3 V

Kalau modul diberi 5 V, keluaran AO bisa melebihi 3,3 V dan merusak pin ADC ESP32. Beri daya dari 3.3V.

## Urutan merakit (tambah satu, tes satu)

| Langkah | Pasang | Tes | Berhasil jika |
|---|---|---|---|
| 0 | Bongkar semua. Tancapkan ulang modul ESP32 ke expansion board sampai rata, cek pin tidak bengkok | | |
| 1 | Hanya USB laptop (micro-USB) | Upload `tests/tes_dasar` | Serial menampilkan `Detik ke-1, 2, 3...` tanpa reset |
| 2 | LCD | Upload `smartbin.ino` | `Perangkat ditemukan di 0x27` dan teks tampil di LCD |
| 3 | Servo di D19 | Upload `smartbin.ino` (PIN_SERVO = 19) | Servo bergerak 30°, 90°, 150° |
| 4 | Ultrasonik 1 (dengan pembagi tegangan) | Sketch tes sensor | Jarak terbaca dan berubah saat tangan didekatkan |
| 5 | Ultrasonik 2 | Sketch tes sensor | Sama seperti di atas |
| 6 | Kelembapan tanah | Sketch tes sensor | Nilai analog berubah antara kering dan basah |

Kalau board reset atau ada yang aneh setelah satu langkah, penyebabnya pasti komponen yang baru dipasang.

## Merapikan kabel

- Pakai kode warna: **merah** 5 V, **oranye** 3.3 V, **hitam/coklat** GND, **kuning** sinyal servo, **hijau/biru** sinyal sensor, **ungu** I2C.
- Pakai kabel secukupnya (15-20 cm), jangan menggulung kelebihannya di atas board.
- Satukan kabel tiap komponen dengan ikat kabel atau selotip, dan beri label di ujungnya (L1, S1, U1, U2, M1).
- Kabel servo dan kabel daya dijauhkan dari kabel sinyal sensor supaya pembacaan tidak ganggu.
- Rapikan setelah semua komponen lolos tes, bukan sebelumnya.
