#include "config.h"
#include <EEPROM.h>

LampConfig lampConfig;

#define EEPROM_SIZE  sizeof(LampConfig)
#define EEPROM_MAGIC 0x4C414D50   // "LAMP"

void configResetDefaults() {
    lampConfig.brightness      = 50; // 50%
    lampConfig.autoInterval    = 20; // 20 секунд
    for (int i = 0; i < 8; i++) lampConfig.effectEnabled[i] = true;

    lampConfig.rainbowSpeed      = 3;
    lampConfig.rainbowSaturation = 255;
    lampConfig.fireIntensity     = 150;
    lampConfig.pulseSpeed        = 5;
    lampConfig.larsonSpeed       = 50;
    lampConfig.snowCount         = 5;
    lampConfig.rainDensity       = 60;
    lampConfig.firefliesCount    = 5;
    lampConfig.diagonalSpeed     = 5;
}

void configInit() {
    EEPROM.begin(EEPROM_SIZE + 1);
    uint8_t magic = EEPROM.read(0);

    if (magic != (EEPROM_MAGIC & 0xFF)) {
        Serial.println("⚠ EEPROM порожня, встановлюємо дефолти");
        configResetDefaults();
        saveConfig();
    } else {
        EEPROM.get(1, lampConfig);
        if (lampConfig.brightness > 100) {
            lampConfig.brightness = 50;
        }
        Serial.println("✅ Конфіг завантажено з EEPROM");
    }

    // Санітарна перевірка
    if (lampConfig.brightness == 0 || lampConfig.brightness == 255) {
        lampConfig.brightness = 128;
    }
    if (lampConfig.autoInterval < 5 || lampConfig.autoInterval > 300) {
        lampConfig.autoInterval = 20;
    }
}

void saveConfig() {
    EEPROM.write(0, EEPROM_MAGIC & 0xFF);
    EEPROM.put(1, lampConfig);
    EEPROM.commit();
    Serial.println("💾 Конфіг збережено в EEPROM");
}

void loadConfig() {
    configInit();   // просто аліас
}
