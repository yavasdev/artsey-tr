/*
 * ARTSEY.IO v0.9 (TR) — 8-Switch Hardware & Pinout Verification Sketch
 *
 * Kart: Arduino Pro Micro 5V (ATmega32U4)
 * Seri Port: 115200 baud
 *
 * Doğrulanmış Pin Dizilimi (INPUT_PULLUP, ortak GND):
 *   A -> Pin 4 (Sarı)    | R -> Pin 3 (Turuncu) | T -> Pin 8 (Gri)   | S -> Pin 6 (Mavi)
 *   E -> Pin 5 (Yeşil)   | Y -> Pin 2 (Kırmızı) | I -> Pin 9 (Beyaz) | O -> Pin 7 (Mor)
 */

const uint8_t PINS[8]       = {4, 3, 8, 6, 5, 2, 9, 7};
const char    KEY_NAMES[8]  = {'A', 'R', 'T', 'S', 'E', 'Y', 'I', 'O'};
const char*   WIRE_COLORS[8]= {"Sari", "Turuncu", "Gri", "Mavi", "Yesil", "Kirmizi", "Beyaz", "Mor"};

const unsigned long DEBOUNCE_MS = 20;

bool rawState[8]    = {HIGH, HIGH, HIGH, HIGH, HIGH, HIGH, HIGH, HIGH};
bool stableState[8] = {HIGH, HIGH, HIGH, HIGH, HIGH, HIGH, HIGH, HIGH};
unsigned long lastChange[8] = {0};
uint8_t prevMask = 0;

uint8_t readDebouncedMask() {
  uint8_t mask = 0;
  unsigned long now = millis();
  for (int i = 0; i < 8; i++) {
    bool reading = digitalRead(PINS[i]);
    if (reading != rawState[i]) {
      rawState[i] = reading;
      lastChange[i] = now;
    }
    if (now - lastChange[i] >= DEBOUNCE_MS) {
      stableState[i] = rawState[i];
    }
    if (stableState[i] == LOW) {
      mask |= (1 << i);
    }
  }
  return mask;
}

void setup() {
  Serial.begin(115200);
  while (!Serial && millis() < 3000) {
    // Pro Micro USB CDC baglantisini bekle
  }

  for (int i = 0; i < 8; i++) {
    pinMode(PINS[i], INPUT_PULLUP);
  }

  Serial.println(F("=== ARTSEY.IO v0.9 (TR) Hardware Test (115200 baud) ==="));
  Serial.println(F("Pin Haritasi (INPUT_PULLUP):"));
  for (int i = 0; i < 8; i++) {
    Serial.print(F("  "));
    Serial.print(KEY_NAMES[i]);
    Serial.print(F(" -> Pin "));
    Serial.print(PINS[i]);
    Serial.print(F(" ("));
    Serial.print(WIRE_COLORS[i]);
    Serial.println(F(")"));
  }
  Serial.println(F("Switch'lere basarak pinleri ve maskeleri test edin...\n"));
}

void loop() {
  uint8_t mask = readDebouncedMask();
  if (mask == prevMask) return;

  Serial.print(F("Mask: 0x"));
  if (mask < 0x10) Serial.print('0');
  Serial.print(mask, HEX);
  Serial.print(F(" | Keys: "));

  if (mask == 0) {
    Serial.println(F("(none)"));
  } else {
    bool first = true;
    for (int i = 0; i < 8; i++) {
      if (mask & (1 << i)) {
        if (!first) Serial.print('+');
        Serial.print(KEY_NAMES[i]);
        Serial.print(F("(P"));
        Serial.print(PINS[i]);
        Serial.print(')');
        first = false;
      }
    }
    Serial.println();
  }

  prevMask = mask;
}
