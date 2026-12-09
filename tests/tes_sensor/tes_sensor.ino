/*
  tes_sensor.ino - tes 2 ultrasonik HC-SR04 + sensor kelembapan tanah
  Pin sesuai WIRING.md. Buka Serial Monitor 115200.
  Sensor yang belum dipasang akan terbaca "tidak ada echo" / nilai acak, abaikan saja.
*/

const int US1_TRIG = 23, US1_ECHO = 18;
const int US2_TRIG = 17, US2_ECHO = 16;
const int PIN_TANAH = 33;  // AO, ADC1

// Mengembalikan jarak cm, atau -1 jika tidak ada echo
float bacaJarak(int trig, int echo) {
  digitalWrite(trig, LOW);
  delayMicroseconds(3);
  digitalWrite(trig, HIGH);
  delayMicroseconds(10);
  digitalWrite(trig, LOW);
  unsigned long dur = pulseIn(echo, HIGH, 30000UL);  // timeout 30 ms (~5 m)
  if (dur == 0) return -1;
  return dur * 0.0343f / 2.0f;
}

void setup() {
  Serial.begin(115200);
  pinMode(US1_TRIG, OUTPUT);
  pinMode(US1_ECHO, INPUT);
  pinMode(US2_TRIG, OUTPUT);
  pinMode(US2_ECHO, INPUT);
  analogReadResolution(12);  // 0..4095
  Serial.println("\n=== TES SENSOR SMARTBIN ===");
}

void loop() {
  float j1 = bacaJarak(US1_TRIG, US1_ECHO);
  delay(60);
  float j2 = bacaJarak(US2_TRIG, US2_ECHO);
  int tanah = analogRead(PIN_TANAH);

  Serial.print("US1: ");
  if (j1 < 0) Serial.print("tidak ada echo"); else { Serial.print(j1, 1); Serial.print(" cm"); }
  Serial.print(" | US2: ");
  if (j2 < 0) Serial.print("tidak ada echo"); else { Serial.print(j2, 1); Serial.print(" cm"); }
  Serial.print(" | Tanah(ADC): ");
  Serial.println(tanah);
  delay(500);
}
