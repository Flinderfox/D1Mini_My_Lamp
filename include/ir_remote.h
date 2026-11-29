#pragma once
#include <Arduino.h>

#define IR_PIN       D4
#define IR_DEBOUNCE  200

#define IR_POWER   0xFF00FF
#define IR_PREV    0xFFD02F
#define IR_NEXT    0xFFB04F
#define IR_AUTO    0xFF50AF

void irInit();
void handleIR();
void handleIRLongPress();   // <-- ДОДАТИ (викликати в loop після handleIR)
