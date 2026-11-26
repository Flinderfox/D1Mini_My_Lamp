#pragma once
#include <Arduino.h>

struct LampConfig {
    uint8_t  brightness;        // 0-100 (%)
    uint16_t autoInterval;      // 5-300 (сек)
    bool     effectEnabled[8];  // 8 ефектів (без OFF)

    // Параметри ефектів (для 7.3)
    uint8_t rainbowSpeed;
    uint8_t rainbowSaturation;
    uint8_t fireIntensity;
    uint8_t pulseSpeed;
    uint8_t larsonSpeed;
    uint8_t snowCount;
    uint8_t rainDensity;
    uint8_t firefliesCount;
    uint8_t diagonalSpeed;
};

extern LampConfig lampConfig;

void configInit();
void loadConfig();
void saveConfig();
void configResetDefaults();
