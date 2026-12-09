/*
  tes_pin_kedip.ino - memastikan GPIO servo benar-benar mengeluarkan sinyal.
  Cabut servo. Colok modul kelembapan tanah (LED hijau) di baris D19:
    VCC modul -> kolom S (sinyal)   <- BUKAN V
    GND modul -> kolom G
  LED hijau harus KEDIP tiap 0,5 detik. AO modul tidak disambung.
*/
const int PIN_TES = 19;

void setup() {
  Serial.begin(115200);
  pinMode(PIN_TES, OUTPUT);
  Serial.println("Tes kedip GPIO 19: LED modul harus kedip");
}

void loop() {
  digitalWrite(PIN_TES, HIGH);
  Serial.println("HIGH");
  delay(500);
  digitalWrite(PIN_TES, LOW);
  Serial.println("LOW");
  delay(500);
}
