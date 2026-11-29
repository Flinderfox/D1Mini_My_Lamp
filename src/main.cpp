#include <Arduino.h>
#include <ESP8266WiFi.h>
#include <WiFiManager.h>
#include <Wire.h>
#include <RTClib.h>
#include <NTPClient.h>
#include <WiFiUdp.h>
#include <TM1637Display.h>
#include <TimeLib.h>
#include <Timezone.h>

#include "config.h"
#include "effects.h"
#include "button.h"
#include "ir_remote.h"
#include "display.h"
#include "webserver.h"

// ============================================================
//  ПІНИ
// ============================================================
#define SDA_PIN     D2
#define SCL_PIN     D1

// ============================================================
//  ОБ'ЄКТИ
// ============================================================
RTC_DS1307        rtc;
WiFiUDP           ntpUDP;
NTPClient         timeClient(ntpUDP, "pool.ntp.org", 0);

// ============================================================
//  ЧАСОВИЙ ПОЯС УКРАЇНИ (літній/зимовий час)
// ============================================================
TimeChangeRule ukrSummer = {"EEST", Last, Sun, Mar, 3, 180};  // UTC+3
TimeChangeRule ukrWinter = {"EET",  Last, Sun, Oct, 4, 120};  // UTC+2
Timezone ukrTZ(ukrSummer, ukrWinter);

// ============================================================
//  ЧАС: UTC -> локальний (з DST)
// ============================================================
void getLocalTime(int &h, int &m) {
    time_t utc;
    if (WiFi.status() == WL_CONNECTED && timeClient.isTimeSet()) {
        utc = timeClient.getEpochTime();
    } else {
        utc = rtc.now().unixtime();
    }
    time_t local = ukrTZ.toLocal(utc);
    h = hour(local);
    m = minute(local);
}

// ============================================================
//  SETUP
// ============================================================
void setup() {
    Serial.begin(115200);
    delay(200);
    Serial.println();
    Serial.println("=== My Lamp: етап 7.1 (веб-керування) ===");
    Serial.printf("Reset reason: %d\n", ESP.getResetInfoPtr()->reason);

    // Дисплей
    displayInit();
    displayShowConn();

    // Конфіг з EEPROM (ПЕРЕД ефектами, щоб знати яскравість)
    configInit();

    // Матриця
    effectsInit();
    setLampBrightness(lampConfig.brightness);

    fill_solid(leds, NUM_LEDS, CRGB(0, 0, 60));
    FastLED.show();
    delay(150);
    FastLED.clear();
    FastLED.show();

    // Кнопка та IR
    buttonInit();
    irInit();

    // RTC
    Wire.begin(SDA_PIN, SCL_PIN);
    if (!rtc.begin()) {
        Serial.println("❌ RTC не знайдено");
    } else {
        Serial.println("✅ RTC знайдено");
        if (!rtc.isrunning()) rtc.adjust(DateTime(F(__DATE__), F(__TIME__)));
    }

    // Wi-Fi
    WiFiManager wifiManager;
    wifiManager.setConfigPortalTimeout(180);
    wifiManager.setConnectTimeout(15);
    wifiManager.setAPCallback([](WiFiManager*) {
        displayShowAP();
        fill_solid(leds, NUM_LEDS, CRGB(40, 0, 40));
        FastLED.show();
    });

    bool ok = wifiManager.autoConnect("LampSetup", "12345678");
    if (ok) {
        timeClient.begin();
        if (timeClient.update()) {
            DateTime rt = rtc.now();
            rtc.adjust(DateTime(rt.year(), rt.month(), rt.day(),
                                timeClient.getHours(),
                                timeClient.getMinutes(),
                                timeClient.getSeconds()));
            Serial.println("⏱ NTP OK");
        }
        displayShowIP(WiFi.localIP());
    } else {
        displayShowAP();
    }

    // Web
    webInit();
    Serial.printf("✅ Web: http://%s\n", WiFi.localIP().toString().c_str());

    // Автоінтервал з конфігу
    // extern const unsigned long AUTO_INTERVAL;
    // (AUTO_INTERVAL тепер не константа, а lampConfig.autoInterval — див. effects.cpp)
}

// ============================================================
//  LOOP
// ============================================================
void loop() {
    handleWebServer();
    handleButton();
    handleIR();
    handleIRLongPress();  

    if (autoMode) runAutoMode();
    runCurrentEffect();

    // NTP resync раз на годину
    static unsigned long lastNtp = 0;
    if (WiFi.status() == WL_CONNECTED && millis() - lastNtp > 3600000UL) {
        if (timeClient.update()) Serial.println("⏱ NTP resync");
        lastNtp = millis();
    }

    // Дисплей: час + індикація AUTO/MANUAL + двокрапка
    updateDisplayTimeAndOverride();

    // Діагностика
    static unsigned long lastLog = 0;
    if (millis() - lastLog > 5000) {
        lastLog = millis();
        Serial.printf("[loop] heap=%d effect=%d auto=%d bright=%d interval=%d\n",
                      ESP.getFreeHeap(), currentEffect, autoMode,
                      lampConfig.brightness, lampConfig.autoInterval);
    }

    delay(20);
}
