#include <Arduino.h>
#include <ESP8266WiFi.h>
#include <ESP8266WebServer.h>
#include <WiFiManager.h>
#include <Wire.h>
#include <RTClib.h>
#include <NTPClient.h>
#include <WiFiUdp.h>
#include <TM1637Display.h>

#include "effects.h"
#include "button.h"

// ============================================================
//  ПІНИ
// ============================================================
#define TM_DIO_PIN  D5
#define TM_CLK_PIN  D6
#define SDA_PIN     D2
#define SCL_PIN     D1

// ============================================================
//  ОБ'ЄКТИ
// ============================================================
ESP8266WebServer  server(80);
TM1637Display     display(TM_CLK_PIN, TM_DIO_PIN);
RTC_DS1307        rtc;
WiFiUDP           ntpUDP;
NTPClient         timeClient(ntpUDP, "pool.ntp.org", 0);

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
//  ДИСПЛЕЙ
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
//  ЧАС
// ============================================================
#define TIMEZONE_OFFSET 2

void getLocalTime(int &h, int &m) {
    DateTime utc;
    if (WiFi.status() == WL_CONNECTED && timeClient.isTimeSet()) {
        utc = DateTime(1970, 1, 1,
                       timeClient.getHours(),
                       timeClient.getMinutes(),
                       timeClient.getSeconds());
    } else {
        utc = rtc.now();
    }
    h = (utc.hour() + TIMEZONE_OFFSET + 24) % 24;
    m = utc.minute();
}

// ============================================================
//  WEB
// ============================================================
void handleRoot() {
    String html = "<!DOCTYPE html><html><head><meta charset='UTF-8'><title>Lamp</title></head><body>";
    html += "<h1>Лампа: етап 4</h1>";
    html += "<p>IP: " + WiFi.localIP().toString() + "</p>";
    html += "<p>Ефект: " + String((int)currentEffect) + "</p>";
    html += "<p>Auto: " + String(autoMode ? "ON" : "OFF") + "</p>";
    html += "</body></html>";
    server.send(200, "text/html; charset=utf-8", html);
}

// ============================================================
//  SETUP
// ============================================================
void setup() {
    Serial.begin(115200);
    delay(200);
    Serial.println();
    Serial.println("=== Етап 3: + матриця + кнопка ===");
    Serial.printf("Reset reason: %d\n", ESP.getResetInfoPtr()->reason);

    display.setBrightness(5);
    display.clear();
    displayShowConn();

    effectsInit();
    fill_solid(leds, NUM_LEDS, CRGB(0, 0, 60));
    FastLED.show();
    delay(150);
    FastLED.clear();
    FastLED.show();

    buttonInit();

    Wire.begin(SDA_PIN, SCL_PIN);
    if (!rtc.begin()) Serial.println("❌ RTC");
    else {
        Serial.println("✅ RTC");
        if (!rtc.isrunning()) rtc.adjust(DateTime(F(__DATE__), F(__TIME__)));
    }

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

    server.on("/", []() { handleRoot(); });
    server.on("/ping", []() { server.send(200, "text/plain", "pong"); });
    server.begin();
    Serial.printf("✅ Web: http://%s\n", WiFi.localIP().toString().c_str());
}

// ============================================================
//  LOOP
// ============================================================
void loop() {
    server.handleClient();
    handleButton();

    if (autoMode) runAutoMode();
    runCurrentEffect();

    static unsigned long lastNtp = 0;
    if (WiFi.status() == WL_CONNECTED && millis() - lastNtp > 3600000UL) {
        if (timeClient.update()) Serial.println("⏱ NTP resync");
        lastNtp = millis();
    }

    static unsigned long lastDot = 0;
    static bool dotOn = false;
    if (millis() - lastDot > 500) { lastDot = millis(); dotOn = !dotOn; }
    int h = 0, m = 0;
    getLocalTime(h, m);
    displayShowTime(h, m, dotOn);

    static unsigned long lastLog = 0;
    if (millis() - lastLog > 5000) {
        lastLog = millis();
        Serial.printf("[loop] heap=%d effect=%d time=%02d:%02d\n",
                      ESP.getFreeHeap(), currentEffect, h, m);
    }

    delay(20);
}
