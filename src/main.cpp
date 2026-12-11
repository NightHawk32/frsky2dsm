/*
 * SBUS to DSMX bridge firmware.
 *
 * Target board : STM32F401CCU6 Black Pill
 * SBUS in      : PA10 (USART1 RX, hardware-inverted) - 100000 baud, 8E2
 * DSMX out     : PA2  (USART2 TX)                    - 125000 baud
 * Onboard LED  : PC13 (active LOW) - breathes on valid signal, blinks in bind
 * Onboard KEY  : PA0  (active LOW, internal pull-up) - held at power-up: bind
 *                (the DX5e module binds only at its own power-up); press: toggle bind
 */

#include <Arduino.h>
#include "Defines.h"
#include "SBUSReader.h"
#include "DSMXEncoder.h"
#include "LEDController.h"

// ─── Objects ──────────────────────────────────────────────────────────────────
SBUSReader   sbusReader;
LEDController led;
DSMXEncoder  dsmxEncoder;

// ─── Button debounce state ────────────────────────────────────────────────────
static bool     keyLastState  = HIGH; // KEY is active LOW
static uint32_t keyDebounceMs = 0;
#define KEY_DEBOUNCE_MS 50

// ─── setup ───────────────────────────────────────────────────────────────────
void setup()
{
    // Onboard KEY – active LOW, use internal pull-up
    pinMode(KEY_PIN, INPUT_PULLUP);

    // LED
    led.begin(LED_PIN);

    // SBUS receiver (USART1, PA10, inverted)
    sbusReader.begin();

    // DSMX transmitter (USART2, PA2)
    dsmxEncoder.begin(&sbusReader, &led);

    // KEY held at power-up: bind from the first frame.  The RF module powers up
    // together with the board and only evaluates the bind bit at power-up.
    if (digitalRead(KEY_PIN) == LOW) {
        keyLastState = LOW;          // this press must not toggle bind off again
        dsmxEncoder.beginBindAtBoot();
    }
}

// ─── loop ────────────────────────────────────────────────────────────────────
void loop()
{
    // 1. Drain the SBUS UART and parse frames
    sbusReader.process();

    // 2. Encode and transmit DSMX whenever a new SBUS frame is ready
    dsmxEncoder.update();

    // 3. Update LED signal state
    led.setSignal(sbusReader.hasSignal());

    // 4. Refresh LED output
    led.refresh();

    // 5. Handle KEY button (toggle bind mode on falling edge, debounced)
    const bool keyNow = digitalRead(KEY_PIN);
    if (keyNow == LOW && keyLastState == HIGH) {
        // Falling edge detected
        if ((millis() - keyDebounceMs) > KEY_DEBOUNCE_MS) {
            keyDebounceMs = millis();
            dsmxEncoder.setBinding(!dsmxEncoder.isBinding());
        }
    }
    keyLastState = keyNow;
}
