// effects.cpp
#include "effects.h"

CRGB leds[NUM_LEDS];
EffectMode currentEffect = EFFECT_RAINBOW;

int XY(int x, int y) {
    return y * WIDTH + x;
}

void effectsInit() {
    pinMode(MOSFET_PIN, OUTPUT);
    digitalWrite(MOSFET_PIN, HIGH);
    FastLED.addLeds<WS2812, LED_PIN, GRB>(leds, NUM_LEDS);
    FastLED.setMaxPowerInVoltsAndMilliamps(5, 400);
    FastLED.clear();
    FastLED.show();
}

static void effectRainbow() {
    static uint8_t hue = 0;
    for (int y = 0; y < HEIGHT; y++) {
        for (int x = 0; x < WIDTH; x++) {
            leds[XY(x, y)] = CHSV(hue + (y * WIDTH + x) * 3, 255, 255);
        }
    }
    hue++;
    FastLED.show();
}

static void effectOff() {
    FastLED.clear();
    FastLED.show();
}

void runCurrentEffect() {
    static EffectMode prev = EFFECTS_COUNT;

    if (currentEffect == EFFECT_OFF) {
        digitalWrite(MOSFET_PIN, LOW);
    } else {
        digitalWrite(MOSFET_PIN, HIGH);
    }

    if (currentEffect != prev) {
        FastLED.clear();
        FastLED.show();
        prev = currentEffect;
    }

    switch (currentEffect) {
        case EFFECT_RAINBOW: effectRainbow(); break;
        case EFFECT_OFF:     effectOff();     break;
        default: break;
    }
}
