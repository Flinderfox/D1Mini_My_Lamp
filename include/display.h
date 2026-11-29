#pragma once
#include <TM1637Display.h>
#include <RTClib.h>
#include <NTPClient.h>
#include <Arduino.h>

void displayInit();
void updateDisplayTimeAndOverride();
void displayShowConn();
void displayShowAP();
void displayShowIP(IPAddress ip);
void displayShowTime(int h, int m, bool dotOn);

// Індикація % яскравості на 1.5 секунди (за замовчуванням)
void displayShowOverride(uint8_t percent, unsigned long durationMs = 1500);

// Індикація AUTO / MANUAL на 2 секунди
void showAutoChange();

// Внутрішні (використовуються лише в display.cpp, але хай будуть)
void displayShowAuto();
void displayShowManual();
