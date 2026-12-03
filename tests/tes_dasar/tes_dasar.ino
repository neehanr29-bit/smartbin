// Tes dasar: hanya Serial + LED bawaan (GPIO 2). Tanpa LCD, tanpa servo.
// Kalau ini pun reset terus, masalahnya di USB/daya/board, bukan di kode smartbin.

unsigned long hitung = 0;

void setup() {
  Serial.begin(115200);
  delay(500);
  pinMode(2, OUTPUT);
  Serial.println("\n=== TES DASAR: BOARD HIDUP ===");
}

void loop() {
  hitung++;
  digitalWrite(2, hitung % 2);
  Serial.printf("Detik ke-%lu | uptime %lu ms\n", hitung, millis());
  delay(1000);
}
