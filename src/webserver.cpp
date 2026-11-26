#include "webserver.h"
#include <ESP8266WebServer.h>
#include <ESP8266WiFi.h>
#include "config.h"
#include "effects.h"

ESP8266WebServer server(80);

// ------------------------------------------------------------
//  Головна сторінка
// ------------------------------------------------------------
void handleRoot() {
    int h = 0, m = 0;
    extern void getLocalTime(int&, int&);
    getLocalTime(h, m);

    char timeBuf[6];
    snprintf(timeBuf, sizeof(timeBuf), "%02d:%02d", h, m);

    String html = R"HTML(<!DOCTYPE html><html><head><meta charset='UTF-8'>
<meta name='viewport' content='width=device-width,initial-scale=1'>
<title>My Lamp</title>
<style>
body{font-family:Arial;background:#1a1a2e;color:#eee;margin:0;padding:20px}
.c{max-width:600px;margin:0 auto;background:#16213e;padding:20px;border-radius:12px}
h1{color:#e94560;font-size:22px;text-align:center;margin-top:0}
h2{color:#e94560;font-size:17px;margin:20px 0 10px}
.row{display:flex;justify-content:space-between;padding:8px 0;border-bottom:1px solid #2d4059}
.val{color:#f1c40f;font-weight:bold}
.time{font-size:32px;text-align:center;color:#00d9ff;margin:15px 0;font-family:monospace}
.btn{background:#00b894;color:#fff;border:none;padding:10px 16px;border-radius:8px;cursor:pointer;font-weight:bold;margin:5px 5px 5px 0}
.btn-off{background:#e74c3c}
.btn-next{background:#3498db}
.slider{width:100%;margin:8px 0}
.label{display:flex;justify-content:space-between;font-size:14px;color:#bdc3c7}
input[type=range]{width:100%}
.effects{display:grid;grid-template-columns:1fr 1fr;gap:8px;margin:10px 0}
.chk{display:flex;align-items:center;gap:6px;background:#0f3460;padding:8px 12px;border-radius:6px;cursor:pointer;font-size:14px}
.chk input{width:18px;height:18px;cursor:pointer}
</style></head><body><div class='c'>
<h1>💡 My Lamp</h1>
<div class='time'>)HTML";
    html += String(timeBuf);
    html += R"HTML(</div>

<div class='row'><span>IP</span><span class='val'>)HTML";
    html += WiFi.localIP().toString();
    html += R"HTML(</span></div>
<div class='row'><span>Ефект</span><span class='val'>)HTML";
    html += String((int)currentEffect);
    html += R"HTML(</span></div>
<div class='row'><span>Авторежим</span><span class='val'>)HTML";
    html += String(autoMode ? "ON" : "OFF");
    html += R"HTML(</span></div>

<h2>Керування</h2>
<form action='/control' method='POST'>
<button class='btn' name='a' value='on'>Увімкнути</button>
<button class='btn btn-off' name='a' value='off'>Вимкнути</button>
<button class='btn btn-next' name='a' value='next'>Наступний ефект</button>
</form>

<form action='/save' method='POST'>
<h2>Яскравість (%)</h2>
<div class='label'><span>0%</span><span id='bv'>)HTML";
    html += String(lampConfig.brightness);
    html += R"HTML(%</span><span>100%</span></div>
<input class='slider' type='range' name='bright' min='0' max='100' value=')HTML";
    html += String(lampConfig.brightness);
    html += R"HTML(' oninput='document.getElementById("bv").textContent=this.value+"%"'>

<h2>Тривалість ефектів (сек)</h2>
<div class='label'><span>5</span><span id='iv'>)HTML";
    html += String(lampConfig.autoInterval);
    html += R"HTML(</span><span>300</span></div>
<input class='slider' type='range' name='interval' min='5' max='300' value=')HTML";
    html += String(lampConfig.autoInterval);
    html += R"HTML(' oninput='document.getElementById("iv").textContent=this.value'>

<h2>Активні ефекти</h2>
<div class='effects'>)HTML";

    const char* effectNames[] = {
        "Райдуга", "Вогонь", "Пульсація", "Larson",
        "Сніг", "Дощ", "Світлячки", "Діагональ"
    };

    for (int i = 0; i < 8; i++) {
        html += "<label class='chk'><input type='checkbox' name='eff" + String(i) + "'";
        if (lampConfig.effectEnabled[i]) html += " checked";
        html += "> " + String(effectNames[i]) + "</label>";
    }

    html += R"HTML(</div>
<br>
<input type='submit' class='btn' value='Зберегти'>
</form>

</div></body></html>)HTML";

    server.send(200, "text/html; charset=utf-8", html);
}

// ------------------------------------------------------------
//  /control — кнопки
// ------------------------------------------------------------
void handleControl() {
    if (server.hasArg("a")) {
        String a = server.arg("a");
        if (a == "on") {
            currentEffect = EFFECT_RAINBOW;
            autoMode = false;
        } else if (a == "off") {
            currentEffect = EFFECT_OFF;
            autoMode = false;
        } else if (a == "next") {
            autoMode = false;
            currentEffect = nextCyclableEffect(currentEffect, +1);
        }
    }
    server.sendHeader("Location", "/");
    server.send(302, "text/plain", "");
}

// ------------------------------------------------------------
//  /save — збереження налаштувань
// ------------------------------------------------------------
void handleSave() {
    Serial.println(">>> handleSave()");

    // 1. Яскравість
    if (server.hasArg("bright")) {
        int b = server.arg("bright").toInt();
        if (b >= 0 && b <= 100) {
            lampConfig.brightness = b;
            setLampBrightness(b);
        }
    }

    // 2. Інтервал
    if (server.hasArg("interval")) {
        int iv = server.arg("interval").toInt();
        if (iv >= 5 && iv <= 300) {
            lampConfig.autoInterval = iv;
        }
    }

    // 3. Активні ефекти
    int enabledCount = 0;
    bool newEnabled[8];
    for (int i = 0; i < 8; i++) {
        newEnabled[i] = server.hasArg("eff" + String(i));
        if (newEnabled[i]) enabledCount++;
    }

    if (enabledCount == 0) {
        Serial.println("⚠ Спроба вимкнути всі ефекти — ігноруємо");
    } else {
        for (int i = 0; i < 8; i++) {
            lampConfig.effectEnabled[i] = newEnabled[i];
        }

        // Якщо поточний ефект вимкнено — перемикаємо
        int cur = (int)currentEffect;
        if (cur < 8 && !lampConfig.effectEnabled[cur]) {
            for (int i = 0; i < 8; i++) {
                if (lampConfig.effectEnabled[i]) {
                    currentEffect = (EffectMode)i;
                    Serial.printf("Effect %d disabled, switched to %d\n", cur, i);
                    break;
                }
            }
        }
    }

    // 4. Зберегти в EEPROM
    saveConfig();

    Serial.println("After save:");
    for (int i = 0; i < 8; i++) {
        Serial.printf("  enabled[%d] = %d\n", i, lampConfig.effectEnabled[i]);
    }

    server.sendHeader("Location", "/");
    server.send(302, "text/plain", "");
}

// ------------------------------------------------------------
//  /api/state — JSON для AJAX (поки не використовуємо, але хай буде)
// ------------------------------------------------------------
void handleState() {
    extern void getLocalTime(int&, int&);
    int h = 0, m = 0;
    getLocalTime(h, m);

    String json = "{";
    json += "\"effect\":"   + String((int)currentEffect) + ",";
    json += "\"auto\":"     + String(autoMode ? "1" : "0") + ",";
    json += "\"bright\":"   + String(lampConfig.brightness) + ",";
    json += "\"interval\":" + String(lampConfig.autoInterval) + ",";
    json += "\"time\":\""   + String(h) + ":" + (m < 10 ? "0" : "") + String(m) + "\"";
    json += "}";
    server.send(200, "application/json", json);
}

// ------------------------------------------------------------
//  init
// ------------------------------------------------------------
void webInit() {
    server.on("/",       handleRoot);
    server.on("/control", HTTP_POST, handleControl);
    server.on("/save",    HTTP_POST, handleSave);
    server.on("/api/state", handleState);
    server.on("/ping", []() { server.send(200, "text/plain", "pong"); });
    server.begin();
    Serial.println("✅ Web server started");
}

void handleWebServer() {
    server.handleClient();
}
