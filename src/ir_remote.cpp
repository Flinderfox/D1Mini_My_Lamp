#include "ir_remote.h"
#include <IRremoteESP8266.h>
#include <IRrecv.h>
#include <IRutils.h>
#include "effects.h"
#include "display.h"
#include "config.h"

static IRrecv irrecv(IR_PIN);
static decode_results irResults;
static unsigned long lastIRTime = 0;

static unsigned long irPowerDownTime = 0;
static bool irPowerHeld = false;
static unsigned long lastBrightnessChange = 0;
const unsigned long IR_LONG_PRESS_MS = 600;     // поріг "довгого"
const unsigned long IR_BRIGHTNESS_INTERVAL = 600; // крок зміни
const unsigned long IR_RELEASE_MS = 300;

static const uint8_t brightnessLevels[] = {5, 10, 17, 27, 100};
const int BRIGHTNESS_LEVELS_COUNT = 5;

void irInit() {
    irrecv.enableIRIn();
    Serial.println("IR: initialized on D4");
}

static void brightnessCycle() {
    uint8_t cur = lampConfig.brightness;
    int idx = 0;
    bool found = false;
    for (int i = 0; i < BRIGHTNESS_LEVELS_COUNT; i++) {
        if (brightnessLevels[i] == cur) { idx = i; found = true; break; }
    }
    if (!found) {
        for (int i = 0; i < BRIGHTNESS_LEVELS_COUNT; i++) {
            if (brightnessLevels[i] > cur) { idx = i; break; }
            idx = (i + 1) % BRIGHTNESS_LEVELS_COUNT;
        }
    } else {
        idx = (idx + 1) % BRIGHTNESS_LEVELS_COUNT;
    }

    uint8_t newBright = brightnessLevels[idx];
    lampConfig.brightness = newBright;
    setLampBrightness(newBright);
    saveConfig();
    displayShowOverride(newBright, 1500);
    Serial.printf("IR: brightness -> %d%%\n", newBright);
}

static void irPowerToggle() {
    if (currentEffect == EFFECT_OFF) {
        currentEffect = EFFECT_RAINBOW;
        Serial.println("IR: POWER -> ON");
    } else {
        currentEffect = EFFECT_OFF;
        Serial.println("IR: POWER -> OFF");
    }
    autoMode = false;
}

void handleIR() {
    if (!irrecv.decode(&irResults)) return;

    unsigned long code = irResults.value;
    bool isRepeat = (code == 0xFFFFFFFF);

    if (millis() - lastIRTime > IR_DEBOUNCE) {
        lastIRTime = millis();

        if (isRepeat) {
            // Повтор — означає, що якась кнопка утримується
            Serial.println("IR: REPEAT");

            if (irPowerHeld) {
                unsigned long held = millis() - irPowerDownTime;
                if (held >= IR_LONG_PRESS_MS &&
                    millis() - lastBrightnessChange >= IR_BRIGHTNESS_INTERVAL) {
                    lastBrightnessChange = millis();
                    brightnessCycle();
                }
            }
            irrecv.resume();
            return;
        }

        Serial.printf("IR: 0x%06lX\n", code);

        // Якщо прийшла інша кнопка, а POWER ще "утримується" — обробити POWER як коротке
        if (code != IR_POWER && irPowerHeld) {
            if (millis() - irPowerDownTime < IR_LONG_PRESS_MS) {
                irPowerToggle();
            }
            irPowerHeld = false;
        }

        switch (code) {
            case IR_POWER:
                if (!irPowerHeld) {
                    irPowerHeld = true;
                    irPowerDownTime = millis();
                    lastBrightnessChange = millis();
                }
                break;

            case IR_NEXT:
                autoMode = false;
                currentEffect = nextCyclableEffect(currentEffect, +1);
                showAutoChange();
                Serial.printf("IR: NEXT -> %d\n", currentEffect);
                break;

            case IR_PREV:
                autoMode = false;
                currentEffect = nextCyclableEffect(currentEffect, -1);
                showAutoChange();
                Serial.printf("IR: PREV -> %d\n", currentEffect);
                break;

            case IR_AUTO:
                autoMode = !autoMode;
                showAutoChange();
                Serial.printf("IR: AUTO -> %s\n", autoMode ? "ON" : "OFF");
                break;

            default:
                Serial.printf("IR: unknown 0x%06lX\n", code);
                break;
        }
    }

    irrecv.resume();
}

// Викликати в loop() після handleIR()
void handleIRLongPress() {
    if (!irPowerHeld) return;

    unsigned long now = millis();

    // Якщо код не приходив > IR_RELEASE_MS — це було коротке натискання
    if (now - lastIRTime > IR_RELEASE_MS) {
        unsigned long held = lastIRTime - irPowerDownTime;
        if (held < IR_LONG_PRESS_MS) {
            irPowerToggle();
        }
        irPowerHeld = false;
    }
}
