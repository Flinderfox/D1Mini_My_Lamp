// effects.h
#pragma once
#include <FastLED.h>
#include <Arduino.h>

#define LED_PIN     D3
#define MOSFET_PIN  D8
#define WIDTH       8
#define HEIGHT      7
#define NUM_LEDS    (WIDTH * HEIGHT)

extern CRGB leds[NUM_LEDS];

enum EffectMode {
    EFFECT_RAINBOW = 0,
    EFFECT_OFF,
    EFFECTS_COUNT
};

extern EffectMode currentEffect;

void effectsInit();
void runCurrentEffect();
