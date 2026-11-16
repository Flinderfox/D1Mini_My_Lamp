#include <Arduino.h>
#include <ESP8266WiFi.h>
#include <ESP8266WebServer.h>
#include <WiFiManager.h>
#include <Wire.h>
#include <RTClib.h>
#include <NTPClient.h>
#include <WiFiUdp.h>
#include <TM1637Display.h>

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
//  КОДОВІ ТАБЛИЦІ СЕГМЕНТІВ (для Conn, AP, IP)
// ============================================================
const uint8_t CH_C = 0b00111001;
const uint8_t CH_o = 0b01011100;
const uint8_t CH_n = 0b01010100;
const uint8_t CH_A = 0b01110111;
const uint8_t CH_P = 0b01110011;
const uint8_t CH_I = 0b00000110;
const uint8_t CH_DASH = 0x40;   // середня риска

// ============================================================
//  ДИСПЛЕЙ: базові функції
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
    // "IP--" 2 секунди
    const uint8_t ipSegs[4] = { CH_I, CH_P, CH_DASH, CH_DASH };
    display.setSegments(ipSegs, 4, 0);
    delay(1500);

    // останній октет як три цифри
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
//  ЧАС: беремо з RTC (UTC) + TIMEZONE_OFFSET
//  (DST поки не враховуємо — додамо на етапі 5)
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
    int hour = (utc.hour() + TIMEZONE_OFFSET + 24) % 24;
    h = hour;
    m = utc.minute();
}

// ============================================================
//  WEB
// ============================================================
void handleRoot() {
    Serial.println(">>> handleRoot()");
    String html = "<!DOCTYPE html><html><head><meta charset='UTF-8'><title>Lamp</title></head><body>";
    html += "<h1>Лампа: етап 2</h1>";
    html += "<p>IP: " + WiFi.localIP().toString() + "</p>";
    html += "<p><a href='/ping'>/ping</a></p>";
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
    Serial.println("=== Етап 2: + TM1637 + RTC + NTP ===");
    Serial.printf("Reset reason: %d\n", ESP.getResetInfoPtr()->reason);

    // --- Дисплей одразу ---
    display.setBrightness(5);
    display.clear();
    displayShowConn();
    Serial.println("Display: Conn shown");

    // --- I2C + RTC ---
    Wire.begin(SDA_PIN, SCL_PIN);
    if (!rtc.begin()) {
        Serial.println("❌ RTC не знайдено");
    } else {
        Serial.println("✅ RTC знайдено");
        if (!rtc.isrunning()) {
            rtc.adjust(DateTime(F(__DATE__), F(__TIME__)));
            Serial.println("⚠  RTC встановлено з часу компіляції");
        }
    }

    // --- Wi-Fi ---
    WiFiManager wifiManager;
    wifiManager.setConfigPortalTimeout(180);
    wifiManager.setConnectTimeout(15);
    wifiManager.setAPCallback([](WiFiManager*) {
        Serial.println("📡 AP mode");
        displayShowAP();
    });

    bool ok = wifiManager.autoConnect("LampSetup", "12345678");
    if (ok) {
        Serial.print("✅ Wi-Fi OK, IP: ");
        Serial.println(WiFi.localIP());

        timeClient.begin();
        if (timeClient.update()) {
            Serial.println("⏱ NTP OK");
            // Синхронізуємо RTC з NTP
            DateTime rt = rtc.now();
            DateTime ntpDt(rt.year(), rt.month(), rt.day(),
                           timeClient.getHours(),
                           timeClient.getMinutes(),
                           timeClient.getSeconds());
            rtc.adjust(ntpDt);
        } else {
            Serial.println("⚠ NTP недоступний");
        }

        displayShowIP(WiFi.localIP());
    } else {
        Serial.println("⚠ AP mode");
        displayShowAP();
    }

    // --- Web ---
    server.on("/", []() { handleRoot(); });
    server.on("/ping", []() { server.send(200, "text/plain", "pong"); });
    server.begin();
    Serial.println("✅ Web started");
    Serial.print("   http://"); Serial.println(WiFi.localIP());
}

// ============================================================
//  LOOP
// ============================================================
void loop() {
    server.handleClient();

    // --- NTP раз на годину ---
    static unsigned long lastNtp = 0;
    if (WiFi.status() == WL_CONNECTED && millis() - lastNtp > 3600000UL) {
        if (timeClient.update()) {
            Serial.println("⏱ NTP resync");
        }
        lastNtp = millis();
    }

    // --- Дисплей: час + блимаюча двокрапка ---
    static unsigned long lastDot = 0;
    static bool dotOn = false;
    if (millis() - lastDot > 500) {
        lastDot = millis();
        dotOn = !dotOn;
    }

    int h = 0, m = 0;
    getLocalTime(h, m);
    displayShowTime(h, m, dotOn);

    // --- Діагностика heap раз на 5 с ---
    static unsigned long lastLog = 0;
    if (millis() - lastLog > 5000) {
        lastLog = millis();
        Serial.printf("[loop] heap=%d, uptime=%lu, time=%02d:%02d\n",
                      ESP.getFreeHeap(), millis() / 1000, h, m);
    }
}
