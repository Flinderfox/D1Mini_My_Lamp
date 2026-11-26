#include "ir_remote.h"
#include <IRremoteESP8266.h>
#include <IRrecv.h>
#include <IRutils.h>
#include "effects.h"
#include "display.h"

static IRrecv irrecv(IR_PIN);
static decode_results irResults;
static unsigned long lastIRTime = 0;

void irInit() {
    irrecv.enableIRIn();
    Serial.println("IR: initialized on D4");
}

void handleIR() {
    if (!irrecv.decode(&irResults)) return;

    unsigned long code = irResults.value;

    if (millis() - lastIRTime > IR_DEBOUNCE) {
        lastIRTime = millis();
        Serial.printf("IR: 0x%06lX\n", code);

        switch (code) {
            case IR_POWER:
                if (currentEffect == EFFECT_OFF) {
                    currentEffect = EFFECT_RAINBOW;
                    autoMode = false;
                    showAutoChange();                // <-- MANUAL
                    Serial.println("IR: POWER -> ON");
                } else {
                    currentEffect = EFFECT_OFF;
                    autoMode = false;
                    showAutoChange();
                    Serial.println("IR: POWER -> OFF");
                }
                break;

            case IR_NEXT:
                autoMode = false;
                showAutoChange();
                currentEffect = nextCyclableEffect(currentEffect, +1);
                Serial.printf("IR: NEXT -> %d\n", currentEffect);
                break;

            case IR_PREV:
                autoMode = false;
                showAutoChange();
                currentEffect = nextCyclableEffect(currentEffect, -1);
                Serial.printf("IR: PREV -> %d\n", currentEffect);
                break;

            case IR_AUTO:
                autoMode = !autoMode;
                showAutoChange();                    // <-- AUTO/MANUAL
                Serial.printf("IR: AUTO -> %s\n", autoMode ? "ON" : "OFF");
                break;

            default:
                Serial.printf("IR: unknown 0x%06lX\n", code);
                break;
        }
    }

    irrecv.resume();
}
