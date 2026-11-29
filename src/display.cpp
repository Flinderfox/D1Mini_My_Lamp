#include "display.h"
#include "effects.h"
#include <ESP8266WiFi.h>

// Піни TM1637
#define TM_CLK_PIN  D6
#define TM_DIO_PIN  D5

TM1637Display display(TM_CLK_PIN, TM_DIO_PIN);

// ============================================================
//  КОДОВІ ТАБЛИЦІ СЕГМЕНТІВ
// ============================================================
const uint8_t CH_C    = 0b00111001;
const uint8_t CH_o    = 0b01011100;
const uint8_t CH_n    = 0b01010100;
const uint8_t CH_A    = 0b01110111;
const uint8_t CH_P    = 0b01110011;
const uint8_t CH_I    = 0b00000110;
const uint8_t CH_DASH = 0x40;

// ============================================================
//  СТАТИЧНІ ЗМІННІ СТАНУ
// ============================================================
// Індикація AUTO/MANUAL
static unsigned long autoIndicatorUntil = 0;
static bool autoIndicatorOn = false;

// Індикація яскравості
static unsigned long brightOverrideUntil = 0;
static uint8_t brightOverrideValue = 0;

// Блимання двокрапки
static unsigned long lastDotToggle = 0;
static bool dotOn = false;

// Зовнішня функція з main.cpp
extern void getLocalTime(int &h, int &m);

// ============================================================
//  ІНІЦІАЛІЗАЦІЯ
// ============================================================
void displayInit() {
    display.setBrightness(5);
    display.clear();
}

// ============================================================
//  БАЗОВІ НАПИСИ
// ============================================================
void displayShowConn() {
    const uint8_t segs[4] = { CH_C, CH_o, CH_n, CH_n };
    display.setSegments(segs, 4, 0);
}

void displayShowAP() {
    const uint8_t segs[4] = { 0x00, CH_A, CH_P, 0x00 };
    display.setSegments(segs, 4, 0);
}

void displayShowIP(IPAddress ip) {
    const uint8_t ipSegs[4] = { CH_I, CH_P, CH_DASH, CH_DASH };
    display.setSegments(ipSegs, 4, 0);
    delay(1500);

    int last = ip[3];
    uint8_t data[4] = {
        CH_DASH,
        display.encodeDigit((last / 100) % 10),
        display.encodeDigit((last / 10) % 10),
        display.encodeDigit(last % 10)
    };
    display.setSegments(data, 4, 0);
    delay(2000);
}

void displayShowTime(int h, int m, bool dotOn) {
    uint8_t segs[4];
    segs[0] = (h < 10) ? 0x00 : display.encodeDigit(h / 10);
    segs[1] = display.encodeDigit(h % 10) | (dotOn ? 0x80 : 0);
    segs[2] = display.encodeDigit(m / 10);
    segs[3] = display.encodeDigit(m % 10);
    display.setSegments(segs);
}

// ============================================================
//  AUTO / MANUAL
// ============================================================
void displayShowAuto() {
    // "AUtO"
    const uint8_t segs[4] = { CH_A, 0x3E, 0x78, 0x3F };
    display.setSegments(segs, 4, 0);
}

void displayShowManual() {
    // "MAn"
    const uint8_t segs[4] = { 0x15, CH_A, CH_n, 0x00 };
    display.setSegments(segs, 4, 0);
}

void showAutoChange() {
    autoIndicatorUntil = millis() + 2000;
    autoIndicatorOn = autoMode;
    Serial.printf("Display: %s\n", autoIndicatorOn ? "AUTO" : "MANUAL");
}

// ============================================================
//  ЯСКРАВІСТЬ (число на 1.5 с)
// ============================================================
void displayShowOverride(uint8_t percent, unsigned long durationMs) {
    brightOverrideValue = percent;
    brightOverrideUntil = millis() + durationMs;
}

// ============================================================
//  ОСНОВНЕ ОНОВЛЕННЯ ДИСПЛЕЯ (викликається в loop)
// ============================================================
void updateDisplayTimeAndOverride() {
    // 1. Індикація AUTO/MANUAL має найвищий пріоритет
    if (millis() < autoIndicatorUntil) {
        if (autoIndicatorOn) displayShowAuto();
        else displayShowManual();
        return;
    }

    // 2. Індикація яскравості (після зміни кнопкою/пультом)
    if (millis() < brightOverrideUntil) {
        display.showNumberDec(brightOverrideValue, false);
        return;
    }

    // 3. Блимання двокрапки
    if (millis() - lastDotToggle >= 500) {
        lastDotToggle = millis();
        dotOn = !dotOn;
    }

    // 4. Час
    int h = 0, m = 0;
    getLocalTime(h, m);
    displayShowTime(h, m, dotOn);
}
