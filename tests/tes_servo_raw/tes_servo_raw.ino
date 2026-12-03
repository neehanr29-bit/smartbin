// Tes servo tanpa library ESP32Servo: PWM 50 Hz langsung dari hardware (LEDC).
// Servo di GPIO 13 (baris D13: kuning=S, merah=V, coklat=G).

const int PIN_SERVO = 14;
const int FREQ = 50;       // 50 Hz = periode 20 ms
const int RES_BITS = 14;   // resolusi 14 bit

// Ubah lebar pulsa (mikrodetik) menjadi nilai duty
uint32_t duty(int us) {
  return (uint32_t)((uint64_t)us * ((1 << RES_BITS) - 1) / 20000);
}

void kirimPulsa(int us, int lamaMs) {
  ledcWrite(PIN_SERVO, duty(us));
  Serial.printf("Pulsa %d us\n", us);
  delay(lamaMs);
}

void setup() {
  Serial.begin(115200);
  delay(500);
  Serial.println("\n=== TES SERVO RAW (tanpa library) ===");
  bool ok = ledcAttach(PIN_SERVO, FREQ, RES_BITS);
  Serial.printf("ledcAttach GPIO %d -> %s\n", PIN_SERVO, ok ? "OK" : "GAGAL");
}

void loop() {
  kirimPulsa(1500, 2000);  // tengah (netral)
  kirimPulsa(1000, 2000);  // satu sisi
  kirimPulsa(1500, 2000);  // tengah
  kirimPulsa(2000, 2000);  // sisi lain
}
