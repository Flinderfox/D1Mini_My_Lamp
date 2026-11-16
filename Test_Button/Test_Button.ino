#include <Arduino.h>

#define BUTTON_PIN D0

void setup() {
    Serial.begin(115200);
    pinMode(BUTTON_PIN, INPUT);   // TTP223 сам тягне вихід
    Serial.println("TTP223 test. Торкніться сенсора...");
}

void loop() {
    static int last = -1;
    int v = digitalRead(BUTTON_PIN);
    if (v != last) {
        Serial.printf("D0 = %s\n", v ? "HIGH" : "LOW");
        last = v;
    }
    delay(20);
}
