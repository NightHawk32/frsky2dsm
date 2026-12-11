/*
 * DSM test-pattern firmware (build env "dsm_test_pattern", replaces main.cpp).
 *
 * Drives the Spektrum RF module with known channel values, without SBUS, so
 * the air packets can be captured and decoded with known content.
 *
 *   ch1 (index 0): counts 0..1023, each value held for HOLD_MS (500 ms, so
 *                  every value appears in several air packets per channel;
 *                  one pass takes 8.5 min). Each new value is printed on USB.
 *   ch2..ch6     : fixed 0, 1023, 512, 682 (0x2AA), 341 (0x155)
 *   model        : 0
 *   frame        : every DSMX_FRAME_INTERVAL_MS (22 ms), same layout as DSMXEncoder
 *
 * KEY (PA0):
 *   short press (< 1 s)  toggles bind (LED blinks fast while binding)
 *   long press  (>= 1 s) toggles DSMX <-> DSM2 (LED flashes 2x = DSMX, 1x = DSM2)
 *   held at power-up     bind from the very first frame (the RF module shares
 *                        the power supply, so it sees the bind bit at its own
 *                        power-up; most Spektrum modules only bind then)
 */
#ifdef DSM_TEST_PATTERN

#include <Arduino.h>
#include "Defines.h"
#include "LEDController.h"

#define HDR_DSMX  0x08
#define HDR_EU    0x10
#define HDR_BIND  0x80

#define KEY_DEBOUNCE_MS   50
#define KEY_LONG_MS       1000
#define HOLD_MS           500

static const uint16_t FIXED[DSMX_CHANNELS] = {0, 0, 1023, 512, 682, 341};

static LEDController led;
static bool     dsmx    = true;
static bool     binding = false;
static uint16_t counter = 0;
static uint32_t lastStep = 0;
static uint32_t lastTx  = 0;

static bool     keyDown      = false;
static uint32_t keyChangedMs = 0;
static bool     longHandled  = false;

static void sendFrame()
{
    uint8_t frame[2 + DSMX_CHANNELS * 2];
    frame[0] = (dsmx ? HDR_DSMX : 0) | HDR_EU | (binding ? HDR_BIND : 0);
    frame[1] = 0; // model 0
    for (uint8_t i = 0; i < DSMX_CHANNELS; i++) {
        const uint16_t v = (i == 0) ? counter : FIXED[i];
        frame[2 + i * 2]     = (uint8_t)((i << 2) | (v >> 8));
        frame[2 + i * 2 + 1] = (uint8_t)(v & 0xFF);
    }
    DSMX_SERIAL.write(frame, sizeof(frame));
}

static void showMode()
{
    led.modelChanged(dsmx ? 1 : 0); // 2 flashes = DSMX, 1 flash = DSM2
    Serial.print(dsmx ? "mode DSMX" : "mode DSM2");
    Serial.println(binding ? ", bind" : "");
}

void setup()
{
    Serial.begin(115200);                // USB CDC: status output
    pinMode(KEY_PIN, INPUT_PULLUP);
    led.begin(LED_PIN);
    led.setSignal(true);
    DSMX_SERIAL.begin(DSMX_BAUD, SERIAL_8N1);

    if (digitalRead(KEY_PIN) == LOW) {   // held at power-up: bind from the first frame
        binding = true;
        led.setBinding(true);
        keyDown = true;
        longHandled = true;              // ignore this press on release
        keyChangedMs = millis();
    }
    sendFrame();                         // first frame right away (module boots with us)
    lastTx = millis();
    showMode();
    if (binding) Serial.println("bind since boot");
}

void loop()
{
    const uint32_t now = millis();

    if (now - lastTx >= DSMX_FRAME_INTERVAL_MS) {
        lastTx = now;
        sendFrame();
    }
    if (now - lastStep >= HOLD_MS) {
        lastStep = now;
        counter = (counter + 1) & 0x3FF;
        Serial.print("t=");
        Serial.print(now);
        Serial.print(" ch1=");
        Serial.println(counter);
    }

    const bool pressed = digitalRead(KEY_PIN) == LOW;
    if (pressed != keyDown && now - keyChangedMs > KEY_DEBOUNCE_MS) {
        keyDown = pressed;
        keyChangedMs = now;
        if (!pressed) {
            if (!longHandled) {          // short press released
                binding = !binding;
                led.setBinding(binding);
                showMode();
            }
            longHandled = false;
        }
    }
    if (keyDown && !longHandled && now - keyChangedMs >= KEY_LONG_MS) {
        longHandled = true;
        dsmx = !dsmx;
        showMode();
    }

    led.refresh();
}

#endif // DSM_TEST_PATTERN
