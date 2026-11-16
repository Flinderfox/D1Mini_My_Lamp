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

#include <TimeLib.h>
#include <Timezone.h>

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

/*
// Без переходу на літній/зимовий час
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
*/

// Правила переходу на літній/зимовий час для України
TimeChangeRule ukrSummer = {"EEST", Last, Sun, Mar, 3, 180}; // UTC+3
TimeChangeRule ukrWinter = {"EET",  Last, Sun, Oct, 4, 120}; // UTC+2
Timezone ukrTZ(ukrSummer, ukrWinter);

void getLocalTime(int &h, int &m) {
    time_t utc;
    if (WiFi.status() == WL_CONNECTED && timeClient.isTimeSet()) {
        utc = timeClient.getEpochTime(); // безпосередньо отримуємо UTC мітку часу
    } else {
        DateTime rt = rtc.now();
        utc = rt.unixtime(); // RTC також зберігає UTC
    }

    // Автоматичне перетворення на місцевий час (включаючи літній/зимовий час)
    time_t local = ukrTZ.toLocal(utc);
    h = hour(local);
    m = minute(local);
}

// ============================================================
//  WEB
// ============================================================
void handleRoot() {
    int h = 0, m = 0;
    getLocalTime(h, m);

    char timeBuf[6];
    snprintf(timeBuf, sizeof(timeBuf), "%02d:%02d", h, m);

    String html = "<!DOCTYPE html><html><head><meta charset='UTF-8'>";
    html += "<meta name='viewport' content='width=device-width,initial-scale=1'>";
    html += "<title>Lamp</title>";
    html += "<style>";
    html += "body{font-family:Arial;background:#1a1a2e;color:#eee;margin:0;padding:20px}";
    html += ".c{max-width:500px;margin:0 auto;background:#16213e;padding:20px;border-radius:12px}";
    html += "h1{color:#e94560;font-size:22px;text-align:center;margin-top:0}";
    html += ".row{display:flex;justify-content:space-between;padding:8px 0;border-bottom:1px solid #2d4059}";
    html += ".row:last-child{border-bottom:none}";
    html += ".val{color:#f1c40f;font-weight:bold}";
    html += ".time{font-size:32px;text-align:center;color:#00d9ff;margin:15px 0;font-family:monospace}";
    html += ".footer{text-align:center;font-size:12px;color:#7f8c8d;margin-top:15px}";
    html += "</style></head><body><div class='c'>";

    html += "<h1>💡 My Lamp</h1>";

    // Великий годинник
    html += "<div class='time'>" + String(timeBuf) + "</div>";

    // Інформація
    html += "<div class='row'><span>IP</span><span class='val'>" + WiFi.localIP().toString() + "</span></div>";
    html += "<div class='row'><span>Ефект</span><span class='val'>" + String((int)currentEffect) + "</span></div>";
    html += "<div class='row'><span>Авторежим</span><span class='val'>" + String(autoMode ? "ON" : "OFF") + "</span></div>";
    html += "<div class='row'><span>Wi-Fi</span><span class='val'>" + WiFi.SSID() + "</span></div>";
    html += "<div class='row'><span>Heap</span><span class='val'>" + String(ESP.getFreeHeap()) + " B</span></div>";
    html += "<div class='row'><span>Uptime</span><span class='val'>" + String(millis() / 1000) + " с</span></div>";

    html += "<div class='footer'>Оновіть сторінку, щоб побачити актуальний час</div>";
    html += "</div></body></html>";

    server.send(200, "text/html; charset=utf-8", html);
}

// ============================================================
//  SETUP
// ============================================================
void setup() {
    Serial.begin(115200);
    delay(200);
    Serial.println();
    Serial.println("=== Етап 5: + матриця + кнопка + DST (літній/зимовий час) + веб-сторінка з часом ===");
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
