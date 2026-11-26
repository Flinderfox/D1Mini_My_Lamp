#include "effects.h"
#include "config.h"

CRGB leds[NUM_LEDS];
EffectMode currentEffect = EFFECT_RAINBOW;
bool autoMode = true;
unsigned long lastAutoChange = 0;
//const unsigned long AUTO_INTERVAL = 20000;   // 20 с

int XY(int x, int y) {
    return y * WIDTH + x;
}

void setLampBrightness(uint8_t percent) {
    if (percent > 100) percent = 100;
    uint8_t fastledBright = (uint16_t)percent * 255 / 100;
    FastLED.setBrightness(fastledBright);
    FastLED.show();
    Serial.printf("Brightness: %d%% (FastLED=%d)\n", percent, fastledBright);
}

void effectsInit() {
    pinMode(MOSFET_PIN, OUTPUT);
    digitalWrite(MOSFET_PIN, HIGH);
    FastLED.addLeds<WS2812, LED_PIN, GRB>(leds, NUM_LEDS);
    FastLED.setMaxPowerInVoltsAndMilliamps(5, 400);
    FastLED.clear();
    FastLED.show();
}

// ------------------------------------------------------------
//  Гортання ефектів БЕЗ EFFECT_OFF
// ------------------------------------------------------------
EffectMode nextCyclableEffect(EffectMode current, int direction) {
    static const EffectMode cyclable[] = {
        EFFECT_RAINBOW,
        EFFECT_FIRE,
        EFFECT_PULSE,
        EFFECT_LARSON,
        EFFECT_SNOW,
        EFFECT_RAIN,
        EFFECT_FIREFLIES,
        EFFECT_RAINBOW_DIAGONAL
    };
    const int N = 8;

    // Якщо зараз OFF або поточний ефект вимкнено — стартуємо з першого/останнього увімкненого
    int startIdx = -1;
    if (current == EFFECT_OFF) {
        startIdx = (direction > 0) ? -1 : N;
    } else {
        for (int i = 0; i < N; i++) {
            if (cyclable[i] == current) { startIdx = i; break; }
        }
    }

    // Шукаємо наступний/попередній увімкнений
    int idx = (startIdx < 0) ? -1 : startIdx;
    for (int step = 0; step < N; step++) {
        idx = (idx + direction + N) % N;
        if (lampConfig.effectEnabled[idx]) {
            return cyclable[idx];
        }
    }

    // Якщо жодного увімкненого — повертаємо поточний (не повинно статися, є захист)
    return current;
}

// ------------------------------------------------------------
//  Ефекти
// ------------------------------------------------------------
void effectRainbow() {
    static uint8_t hue = 0;
    for (int y = 0; y < HEIGHT; y++) {
        for (int x = 0; x < WIDTH; x++) {
            leds[XY(x, y)] = CHSV(hue + (y * WIDTH + x) * 3, 255, 255);
        }
    }
    hue++;
    FastLED.show();
}

static uint8_t heat[NUM_LEDS];

void effectFire() {
    for (int i = 0; i < NUM_LEDS; ++i) {
        heat[i] = qsub8(heat[i], random8(0, ((55 * 10) / NUM_LEDS) + 2));
    }
    for (int k = NUM_LEDS - 1; k >= 2; --k) {
        heat[k] = (heat[k - 1] + heat[k - 2] + heat[k - 2]) / 3;
    }
    if (random8() < 100) {
        int y = random8(2);
        heat[y] = qadd8(heat[y], random8(100, 180));
    }
    for (int j = 0; j < NUM_LEDS; ++j) leds[j] = HeatColor(heat[j]);
    FastLED.show();
}

void effectPulse() {
    static uint8_t brightness = 0;
    static int8_t delta = 5;
    static uint8_t hue = random8();
    int16_t b = (int16_t)brightness + delta;
    if (b <= 0)   { b = 0;   delta = 5;   do { hue = random8(); } while (hue < 10 || hue > 245); }
    if (b >= 255) { b = 255; delta = -5; }
    brightness = (uint8_t)b;
    fill_solid(leds, NUM_LEDS, CHSV(hue, 255, brightness));
    FastLED.show();
}

void effectLarson() {
    static int pos = 0;
    static int dir = 1;
    static CRGB color = CHSV(random8(), 255, 255);
    const int fadeAmount = 50;

    // ЗАХИСТ: якщо pos раптом вийшов за межі — скидаємо
    if (pos < 0 || pos >= NUM_LEDS) {
        pos = 0;
        dir = 1;
        color = CHSV(random8(), 255, 255);
        Serial.printf("⚠ Larson: pos out of bounds, reset\n");
    }

    fadeToBlackBy(leds, NUM_LEDS, fadeAmount);
    leds[pos] = color;
    FastLED.show();

    pos += dir;
    if (pos >= NUM_LEDS - 1) {
        pos = NUM_LEDS - 1;
        dir = -1;
        color = CHSV(random8(), 255, 255);
    } else if (pos <= 0) {
        pos = 0;
        dir = 1;
        color = CHSV(random8(), 255, 255);
    }
}

struct Snowflake {
    int x, y, speed, counter;
    CRGB color;
};
#define MAX_SNOWFLAKES 5
static Snowflake flakes[MAX_SNOWFLAKES];
static CRGB snowBottom[WIDTH];
static bool snowInited = false;

static void initSnow() {
    for (int i = 0; i < MAX_SNOWFLAKES; i++) {
        flakes[i].x = random(WIDTH);
        flakes[i].y = random(HEIGHT);
        flakes[i].speed = random(2, 8);
        flakes[i].counter = 0;
        flakes[i].color = CHSV(160, random8(30, 80), 255);
    }
    fill_solid(snowBottom, WIDTH, CRGB::Black);
}

void effectSnow() {
    if (!snowInited) { initSnow(); snowInited = true; }

    static uint32_t lastUpdate = 0;
    const uint16_t interval = 80;
    if (millis() - lastUpdate < interval) return;
    lastUpdate = millis();

    fill_solid(leds, NUM_LEDS, CRGB::Black);
    for (int x = 0; x < WIDTH; x++) leds[XY(x, 0)] = snowBottom[x];

    for (int i = 0; i < MAX_SNOWFLAKES; i++) {
        flakes[i].counter++;
        if (flakes[i].counter >= flakes[i].speed) {
            flakes[i].counter = 0;
            flakes[i].y--;
            if (flakes[i].y < 0) {
                snowBottom[flakes[i].x] = flakes[i].color;
                flakes[i].x = random(WIDTH);
                flakes[i].y = HEIGHT - 1;
                flakes[i].speed = random(2, 8);
                flakes[i].color = CHSV(160, random8(30, 80), 255);
            }
        }
        if (random8() < 10) flakes[i].color.fadeToBlackBy(100);
        if (flakes[i].y >= 0) leds[XY(flakes[i].x, flakes[i].y)] = flakes[i].color;
    }

    for (int x = 0; x < WIDTH; x++) snowBottom[x].fadeToBlackBy(20);
    FastLED.show();
}

void effectRain() {
    fadeToBlackBy(leds, NUM_LEDS, 40);
    if (random8() < 60) {
        int dropX = random(WIDTH);
        leds[XY(dropX, HEIGHT - 1)] = CHSV(160, 255, 255);
    }
    for (int y = 0; y < HEIGHT - 1; y++) {
        for (int x = 0; x < WIDTH; x++) {
            leds[XY(x, y)] = leds[XY(x, y + 1)];
        }
    }
    FastLED.show();
}

void effectFireflies() {
    fadeToBlackBy(leds, NUM_LEDS, 20);
    static int active = 0;
    if (active < 5 && random8() < 30) {
        int x = random(WIDTH);
        int y = random(HEIGHT);
        leds[XY(x, y)] = CHSV(random8(), 200, random8(100, 255));
        active++;
    }
    active = 0;
    for (int i = 0; i < NUM_LEDS; i++) if (leds[i]) active++;
    FastLED.show();
}

void effectRainbowDiagonal() {
    static uint8_t hue = 0;
    for (int y = 0; y < HEIGHT; y++) {
        for (int x = 0; x < WIDTH; x++) {
            leds[XY(x, y)] = CHSV(hue + (x + y) * 5, 255, 255);
        }
    }
    hue++;
    FastLED.show();
}

void effectOff() {
    FastLED.clear();
    FastLED.show();
}

// ------------------------------------------------------------
//  Авторежим: по колу, без OFF
// ------------------------------------------------------------
void runAutoMode() {
    if (!autoMode) return;
    unsigned long intervalMs = (unsigned long)lampConfig.autoInterval * 1000UL;
    if (millis() - lastAutoChange >= intervalMs) {
        lastAutoChange = millis();
        currentEffect = nextCyclableEffect(currentEffect, +1);
        Serial.printf("Auto: effect -> %d (interval %lus)\n",
                      currentEffect, (unsigned long)lampConfig.autoInterval);
    }
}

// ------------------------------------------------------------
//  Запуск поточного ефекту
// ------------------------------------------------------------
void runCurrentEffect() {

    // ЗАХИСТ: якщо currentEffect зіпсований — скидаємо
    if ((int)currentEffect < 0 || (int)currentEffect >= EFFECTS_COUNT) {
        Serial.printf("⚠ currentEffect=%d out of bounds, reset to RAINBOW\n", (int)currentEffect);
        currentEffect = EFFECT_RAINBOW;
    }

    static EffectMode prev = EFFECTS_COUNT;

    if (currentEffect == EFFECT_OFF) {
        digitalWrite(MOSFET_PIN, LOW);
    } else {
        digitalWrite(MOSFET_PIN, HIGH);
    }

    // При зміні ефекту — очищаємо матрицю (щоб не було "залишків")
    if (currentEffect != prev) {
        FastLED.clear();
        FastLED.show();
        prev = currentEffect;
    }

    switch (currentEffect) {
        case EFFECT_RAINBOW:          effectRainbow();          break;
        case EFFECT_FIRE:             effectFire();             break;
        case EFFECT_PULSE:            effectPulse();            break;
        case EFFECT_LARSON:           effectLarson();           break;
        case EFFECT_SNOW:             effectSnow();             break;
        case EFFECT_RAIN:             effectRain();             break;
        case EFFECT_FIREFLIES:        effectFireflies();        break;
        case EFFECT_RAINBOW_DIAGONAL: effectRainbowDiagonal();  break;
        case EFFECT_OFF:              effectOff();              break;
        default: break;
    }
}
