#include <Arduino.h>
#include <ESP8266WiFi.h>
#include <ESP8266WebServer.h>
#include <WiFiManager.h>

ESP8266WebServer server(80);

void handleRoot() {
    Serial.println(">>> handleRoot() called");
    Serial.printf("heap before = %d\n", ESP.getFreeHeap());

    String html = "<!DOCTYPE html><html><head><meta charset='UTF-8'>";
    html += "<title>Lamp</title></head><body>";
    html += "<h1>Лампа жива!</h1>";
    html += "<p>IP: " + WiFi.localIP().toString() + "</p>";
    html += "<p><a href='/ping'>/ping</a></p>";
    html += "</body></html>";

    server.send(200, "text/html; charset=utf-8", html);
    Serial.printf("heap after  = %d\n", ESP.getFreeHeap());
}

void setup() {
    Serial.begin(115200);
    delay(200);
    Serial.println();
    Serial.println("=== Етап 1: Wi-Fi + Web ===");
    Serial.printf("Reset reason: %d\n", ESP.getResetInfoPtr()->reason);

    WiFiManager wifiManager;
    wifiManager.setConfigPortalTimeout(180);
    wifiManager.setConnectTimeout(15);

    bool ok = wifiManager.autoConnect("LampSetup", "12345678");
    if (ok) {
        Serial.print("✅ Wi-Fi OK, IP: ");
        Serial.println(WiFi.localIP());
    } else {
        Serial.println("⚠ AP режим, IP: " + WiFi.softAPIP().toString());
    }

    server.on("/", []() { handleRoot(); });
    server.on("/ping", []() {
        Serial.println(">>> /ping");
        server.send(200, "text/plain", "pong");
    });
    server.begin();
    Serial.println("✅ Web server started");
    Serial.print("   http://"); Serial.println(WiFi.localIP());
}

void loop() {
    server.handleClient();

    static unsigned long lastLog = 0;
    if (millis() - lastLog > 5000) {
        lastLog = millis();
        Serial.printf("[loop] heap=%d, uptime=%lu\n", ESP.getFreeHeap(), millis() / 1000);
    }
}
