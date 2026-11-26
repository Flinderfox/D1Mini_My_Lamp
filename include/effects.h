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
    EFFECT_FIRE,
    EFFECT_PULSE,
    EFFECT_LARSON,
    EFFECT_SNOW,
    EFFECT_RAIN,
    EFFECT_FIREFLIES,
    EFFECT_RAINBOW_DIAGONAL,
    EFFECT_OFF,          // "вимкнено" — НЕ бере участі в гортанні
    EFFECTS_COUNT
};

extern EffectMode currentEffect;
extern bool autoMode;
extern unsigned long lastAutoChange;

void setLampBrightness(uint8_t percent);   // 0-100
void effectsInit();
void runCurrentEffect();
void runAutoMode();

// Повертає наступний/попередній ефект, ПРОПУСКАЮЧИ EFFECT_OFF
// direction: +1 — вперед, -1 — назад
EffectMode nextCyclableEffect(EffectMode current, int direction);

// Окремі ефекти
void effectRainbow();
void effectFire();
void effectPulse();
void effectLarson();
void effectSnow();
void effectRain();
void effectFireflies();
void effectRainbowDiagonal();
void effectOff();
