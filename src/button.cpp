#include "button.h"
#include <Arduino.h>
#include "effects.h"
#include "display.h"
#include "config.h"

#define BUTTON_PIN D0

static unsigned long lastDebounce = 0;
static bool lastStable = false;
static bool lastRaw = false;
static unsigned long buttonDownTime = 0;
const unsigned long DEBOUNCE_MS = 50;
const unsigned long LONG_PRESS_MS = 600;   // поріг "довгого"

// Для циклічної зміни під час утримання
static unsigned long lastBrightnessChange = 0;
static bool brightnessChanged = false;     // чи вже змінювали під час утримання
const unsigned long BRIGHTNESS_INTERVAL = 600;   // кожні 600 мс

static bool lampOn = true;
static EffectMode lastEffect = EFFECT_RAINBOW;

static const uint8_t brightnessLevels[] = {5, 10, 17, 27, 100};
const int BRIGHTNESS_LEVELS_COUNT = 5;

void buttonInit() {
    pinMode(BUTTON_PIN, INPUT);
}

static void lampToggle() {
    if (lampOn) {
        if (currentEffect != EFFECT_OFF) lastEffect = currentEffect;
        currentEffect = EFFECT_OFF;
        lampOn = false;
        Serial.println("Button: lamp OFF");
    } else {
        currentEffect = (lastEffect == EFFECT_OFF) ? EFFECT_RAINBOW : lastEffect;
        lampOn = true;
        Serial.printf("Button: lamp ON (effect %d)\n", (int)currentEffect);
    }
    autoMode = false;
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
    Serial.printf("Button: brightness -> %d%%\n", newBright);
}

void handleButton() {
    bool raw = (digitalRead(BUTTON_PIN) == HIGH);

    if (raw != lastRaw) {
        lastDebounce = millis();
        lastRaw = raw;
    }

    if ((millis() - lastDebounce) <= DEBOUNCE_MS) return;

    // ---- Початок натискання ----
    if (raw && !lastStable) {
        lastStable = true;
        buttonDownTime = millis();
        lastBrightnessChange = millis();
        brightnessChanged = false;
        return;
    }

    // ---- Утримання ----
    if (raw && lastStable) {
        unsigned long held = millis() - buttonDownTime;
        if (held >= LONG_PRESS_MS &&
            millis() - lastBrightnessChange >= BRIGHTNESS_INTERVAL) {
            lastBrightnessChange = millis();
            brightnessChanged = true;
            brightnessCycle();
        }
        return;
    }

    // ---- Відпускання ----
    if (!raw && lastStable) {
        lastStable = false;
        unsigned long pressLen = millis() - buttonDownTime;

        // Якщо під час утримання вже змінювали яскравість — нічого не робимо
        if (brightnessChanged) {
            Serial.println("Button: long press ended");
            return;
        }

        // Інакше — коротке натискання → ON/OFF
        lampToggle();
    }
}
