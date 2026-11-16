#include "button.h"
#include <Arduino.h>
#include "effects.h"

#define BUTTON_PIN D0

static unsigned long lastDebounce = 0;
static bool lastStable = false;       // стабільний стан "натиснута"
static bool lastRaw = false;
static unsigned long buttonDownTime = 0;
const unsigned long DEBOUNCE_MS = 50;
const unsigned long LONG_PRESS_MS = 1000;

void buttonInit() {
    // TTP223 має push-pull вихід — pull-up не потрібен
    pinMode(BUTTON_PIN, INPUT);
}

void handleButton() {
    // TTP223: HIGH = дотик (для більшості модулів)
    bool raw = (digitalRead(BUTTON_PIN) == HIGH);

    if (raw != lastRaw) {
        lastDebounce = millis();
        lastRaw = raw;
    }

    if ((millis() - lastDebounce) > DEBOUNCE_MS && raw != lastStable) {
        lastStable = raw;

        if (raw) {
            buttonDownTime = millis();
        } else {
            unsigned long pressLen = millis() - buttonDownTime;
            if (pressLen >= LONG_PRESS_MS) {
                Serial.println("Button: LONG");
            } else {
                int next = ((int)currentEffect + 1) % EFFECTS_COUNT;
                currentEffect = (EffectMode)next;
                Serial.printf("Button: effect -> %d\n", next);
            }
        }
    }
}
