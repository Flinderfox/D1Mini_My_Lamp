#include "button.h"
#include <Arduino.h>
#include "effects.h"
#include "display.h"

#define BUTTON_PIN D0

static unsigned long lastDebounce = 0;
static bool lastStable = false;
static bool lastRaw = false;
static unsigned long buttonDownTime = 0;
const unsigned long DEBOUNCE_MS = 50;
const unsigned long LONG_PRESS_MS = 1000;

void buttonInit() {
    pinMode(BUTTON_PIN, INPUT);   // TTP223
}

void handleButton() {
    bool raw = (digitalRead(BUTTON_PIN) == HIGH);   // дотик = HIGH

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
                autoMode = !autoMode;
                showAutoChange();                    // <-- індикація
                Serial.printf("Button: autoMode = %d\n", autoMode);
            } else {
                autoMode = false;
                showAutoChange();                    // <-- індикація MANUAL
                currentEffect = nextCyclableEffect(currentEffect, +1);
                Serial.printf("Button: effect -> %d\n", currentEffect);
            }
        }
    }
}
