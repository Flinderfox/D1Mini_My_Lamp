#include "webserver.h"
#include <ESP8266WebServer.h>
#include <ESP8266WiFi.h>
#include <EEPROM.h>
#include "config.h"
#include "effects.h"

ESP8266WebServer server(80);

// Зовнішні функції з main.cpp
extern void getLocalTime(int &h, int &m);

// ============================================================
//  HTML + JS (AJAX + debounce)
// ============================================================
void handleRoot() {
    int h = 0, m = 0;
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
.btn-auto{background:#9b59b6}
.slider{width:100%;margin:8px 0}
.label{display:flex;justify-content:space-between;font-size:14px;color:#bdc3c7}
input[type=range]{width:100%}
.effects{display:grid;grid-template-columns:1fr 1fr;gap:8px;margin:10px 0}
.chk{display:flex;align-items:center;gap:6px;background:#0f3460;padding:8px 12px;border-radius:6px;cursor:pointer;font-size:14px}
.chk input{width:18px;height:18px;cursor:pointer}
.status{background:#0f3460;padding:10px;border-radius:8px;margin:10px 0;font-size:13px;color:#bdc3c7}
.status span{color:#f1c40f}
</style></head><body><div class='c'>
<h1>💡 My Lamp</h1>
<div class='time' id='st-time'>)HTML";
    html += String(timeBuf);
    html += R"HTML(</div>

<div class='status'>
<div class='row'><span>Ефект</span><span id='st-effect'>)HTML";
    html += String((int)currentEffect);
    html += R"HTML(</span></div>
<div class='row'><span>Авторежим</span><span id='st-auto'>)HTML";
    html += String(autoMode ? "ON" : "OFF");
    html += R"HTML(</span></div>
<div class='row'><span>Heap</span><span id='st-heap'>)HTML";
    html += String(ESP.getFreeHeap());
    html += R"HTML( B</span></div>
</div>

<h2>Керування</h2>
<button class='btn' onclick="control('on')">Увімкнути</button>
<button class='btn btn-off' onclick="control('off')">Вимкнути</button>
<button class='btn btn-next' onclick="control('next')">Наступний ефект</button>
<button class='btn btn-auto' onclick="control('auto')">AUTO/MANUAL</button>
<button class='btn btn-off' onclick="resetAll()">Скинути налаштування</button>

<h2>Яскравість (%)</h2>
<div class='label'><span>0%</span><span id='bv'>)HTML";
    html += String(lampConfig.brightness);
    html += R"HTML(%</span><span>100%</span></div>
<input class='slider' type='range' min='0' max='100' value=')HTML";
    html += String(lampConfig.brightness);
    html += R"HTML(' oninput="setBright(this.value)">

<h2>Тривалість ефектів (сек)</h2>
<div class='label'><span>5</span><span id='iv'>)HTML";
    html += String(lampConfig.autoInterval);
    html += R"HTML(</span><span>300</span></div>
<input class='slider' type='range' min='5' max='300' value=')HTML";
    html += String(lampConfig.autoInterval);
    html += R"HTML(' oninput="setInterval_(this.value)">

<h2>Активні ефекти</h2>
<div class='effects'>)HTML";

    const char* effectNames[] = {
        "Райдуга", "Вогонь", "Пульсація", "Larson",
        "Сніг", "Дощ", "Світлячки", "Діагональ"
    };

    for (int i = 0; i < 8; i++) {
        html += "<label class='chk'><input type='checkbox' ";
        if (lampConfig.effectEnabled[i]) html += "checked ";
        html += "onchange='toggleEffect(" + String(i) + ", this.checked)'> ";
        html += String(effectNames[i]) + "</label>";
    }

    html += R"HTML(</div>

<script>
// ===== Debounce: відправляємо запит через 200 мс після останнього руху =====
let brightTimer = null;
let intervalTimer = null;

function setBright(v) {
    document.getElementById('bv').textContent = v + '%';
    clearTimeout(brightTimer);
    brightTimer = setTimeout(() => {
        fetch('/api/bright?val=' + v);
    }, 200);
}

function setInterval_(v) {
    document.getElementById('iv').textContent = v;
    clearTimeout(intervalTimer);
    intervalTimer = setTimeout(() => {
        fetch('/api/interval?val=' + v);
    }, 200);
}

// ===== Керування =====
function control(a) {
    fetch('/api/control?a=' + a);
}

function toggleEffect(n, checked) {
    fetch('/api/effect-toggle?n=' + n + '&en=' + (checked ? 1 : 0));
}

// ===== Оновлення стану кожні 2 с =====
function updateState() {
    fetch('/api/state').then(r => r.json()).then(d => {
        document.getElementById('st-effect').textContent = d.effect;
        document.getElementById('st-auto').textContent = d.auto ? 'ON' : 'OFF';
        document.getElementById('st-time').textContent = d.time;
        document.getElementById('st-heap').textContent = d.heap + ' B';
    }).catch(() => {});
}

// ===== Скидання налаштувань =====
function resetAll() {
    if (!confirm('Скинути всі налаштування? Лампа перезавантажиться і попросить мережу.')) return;
    fetch('/api/reset').then(() => {
        setTimeout(() => location.reload(), 3000);
    });
}

setInterval(updateState, 2000);
</script>

</div></body></html>)HTML";

    server.sendHeader("Cache-Control", "no-cache");
    server.send(200, "text/html; charset=utf-8", html);
}

// ============================================================
//  API: стан (JSON)
// ============================================================
void handleState() {
    int h = 0, m = 0;
    getLocalTime(h, m);
    char timeBuf[6];
    snprintf(timeBuf, sizeof(timeBuf), "%02d:%02d", h, m);

    String json = "{";
    json += "\"effect\":"   + String((int)currentEffect) + ",";
    json += "\"auto\":"     + String(autoMode ? "1" : "0") + ",";
    json += "\"bright\":"   + String(lampConfig.brightness) + ",";
    json += "\"interval\":" + String(lampConfig.autoInterval) + ",";
    json += "\"heap\":"     + String(ESP.getFreeHeap()) + ",";
    json += "\"time\":\""   + String(timeBuf) + "\"";
    json += "}";
    server.send(200, "application/json", json);
}

// ============================================================
//  API: яскравість
// ============================================================
void handleApiBright() {
    if (!server.hasArg("val")) { server.send(400, "text/plain", "no val"); return; }
    int v = server.arg("val").toInt();
    if (v < 0 || v > 100) { server.send(400, "text/plain", "bad val"); return; }
    lampConfig.brightness = v;
    setLampBrightness(v);
    saveConfig();
    server.send(200, "text/plain", "OK");
}

// ============================================================
//  API: інтервал
// ============================================================
void handleApiInterval() {
    if (!server.hasArg("val")) { server.send(400, "text/plain", "no val"); return; }
    int v = server.arg("val").toInt();
    if (v < 5 || v > 300) { server.send(400, "text/plain", "bad val"); return; }
    lampConfig.autoInterval = v;
    saveConfig();
    server.send(200, "text/plain", "OK");
}

// ============================================================
//  API: керування
// ============================================================
void handleApiControl() {
    if (!server.hasArg("a")) { server.send(400, "text/plain", "no a"); return; }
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
    } else if (a == "prev") {
        autoMode = false;
        currentEffect = nextCyclableEffect(currentEffect, -1);
    } else if (a == "auto") {
        autoMode = !autoMode;
    }

    saveConfig();
    server.send(200, "text/plain", "OK");
}

// ============================================================
//  API: toggle ефекту в списку активних
// ============================================================
void handleApiEffectToggle() {
    if (!server.hasArg("n") || !server.hasArg("en")) {
        server.send(400, "text/plain", "no n/en"); return;
    }
    int n = server.arg("n").toInt();
    int en = server.arg("en").toInt();
    if (n < 0 || n > 7) { server.send(400, "text/plain", "bad n"); return; }

    // Захист: не можна вимкнути всі
    if (en == 0) {
        int count = 0;
        for (int i = 0; i < 8; i++) {
            if (i != n && lampConfig.effectEnabled[i]) count++;
        }
        if (count == 0) {
            server.send(400, "text/plain", "cannot disable all");
            return;
        }
    }

    lampConfig.effectEnabled[n] = (en != 0);

    // Якщо поточний ефект вимкнено — перемикаємо на перший увімкнений
    int cur = (int)currentEffect;
    if (cur < 8 && !lampConfig.effectEnabled[cur]) {
        for (int i = 0; i < 8; i++) {
            if (lampConfig.effectEnabled[i]) {
                currentEffect = (EffectMode)i;
                break;
            }
        }
    }

    saveConfig();
    server.send(200, "text/plain", "OK");
}

// ============================================================
//  API: скидання налаштувань (factory reset)
// ============================================================
void handleApiReset() {
    Serial.println("⚠️ Factory reset requested via web");

    // Стираємо магічний байт — при наступному старті loadConfig()
    // не знайде валідного конфігу і застосує значення за замовчуванням.
    EEPROM.write(0, 0xFF);
    EEPROM.commit();

    server.send(200, "text/plain", "OK");
    delay(500);
    ESP.restart();
}

// ============================================================
//  init
// ============================================================
void webInit() {
    server.on("/",                    handleRoot);
    server.on("/api/state",           handleState);
    server.on("/api/bright",          handleApiBright);
    server.on("/api/interval",        handleApiInterval);
    server.on("/api/control",         handleApiControl);
    server.on("/api/effect-toggle",   handleApiEffectToggle);
    server.on("/ping", []() { server.send(200, "text/plain", "pong"); });
    server.begin();
    Serial.println("✅ Web server started");
    server.on("/api/reset", handleApiReset);
}

void handleWebServer() {
    server.handleClient();
}
