#include "LEDController.h"
#include <math.h>

LEDController::LEDController()
    : _pin(0), _signalPresent(false), _binding(false),
      _blinkCount(0), _blinkNext(0)
{
}

void LEDController::begin(uint8_t pin)
{
    _pin = pin;
    pinMode(_pin, OUTPUT);
    writeBrightness(0);
}

// ─── Public control ───────────────────────────────────────────────────────────

void LEDController::setSignal(bool present)
{
    _signalPresent = present;
}

void LEDController::setBinding(bool on)
{
    _binding = on;
}

void LEDController::modelChanged(int8_t model)
{
    // Blink (model + 1) times as a confirmation flash.
    // Each blink = LED on for LED_MODEL_BLINK_MS + LED off for LED_MODEL_BLINK_MS
    // = 2 half-cycles per blink.
    _blinkCount = (uint8_t)((model + 1) * 2);
    _blinkNext  = millis();
}

// ─── refresh() ───────────────────────────────────────────────────────────────

void LEDController::refresh()
{
    const uint32_t now = millis();

    // Priority 1: model-confirmation blink (overrides other modes briefly)
    if (_blinkCount > 0) {
        if (now >= _blinkNext) {
            const bool ledOn = (_blinkCount % 2) == 0; // even = rising edge
            writeBrightness(ledOn ? 255 : 0);
            _blinkNext = now + LED_MODEL_BLINK_MS;
            _blinkCount--;
        }
        return;
    }

    // Priority 2: bind mode – fast blink
    if (_binding) {
        const bool on = ((now / LED_BIND_BLINK_MS) % 2) == 0;
        writeBrightness(on ? 255 : 0);
        return;
    }

    // Priority 3: valid SBUS signal - breathing (pulsing) effect
    if (_signalPresent) {
        writeBrightness(breathValue());
        return;
    }

    // No signal: LED off
    writeBrightness(0);
}

// ─── Private helpers ─────────────────────────────────────────────────────────

// Write brightness 0–255 to the LED.
// PC13 on the Black Pill is active-LOW, so we invert the value.
void LEDController::writeBrightness(uint8_t brightness)
{
    // analogWrite with inverted polarity for active-LOW LED
    analogWrite(_pin, 255 - brightness);
}

// Return a sine-wave brightness value (0–255) based on the current time.
// The sine wave has a period of LED_BREATHE_PERIOD_MS milliseconds and
// is raised so it oscillates between 0 and 255 (never fully off).
uint8_t LEDController::breathValue() const
{
    const float phase = (float)(millis() % LED_BREATHE_PERIOD_MS)
                      / (float)LED_BREATHE_PERIOD_MS;          // 0.0 – 1.0
    // sin goes from -1 to +1; shift to 0 – 1, scale to 4 – 255 (never fully off)
    const float v = (sinf(phase * 2.0f * (float)M_PI) + 1.0f) * 0.5f;
    return (uint8_t)(4 + v * 251.0f);
}
