#pragma once
#include <Arduino.h>

#define IR_PIN       D4
#define IR_DEBOUNCE  200   // мс

// Коди пульта GENIOD (4 кнопки зверху вниз)
#define IR_POWER   0xFF00FF
#define IR_PREV    0xFFD02F
#define IR_NEXT    0xFFB04F
#define IR_AUTO    0xFF50AF

void irInit();
void handleIR();
