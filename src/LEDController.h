#ifndef LED_CONTROLLER_H
#define LED_CONTROLLER_H

#include <Arduino.h>

// Period of the breathing cycle when signal is present (ms)
#define LED_BREATHE_PERIOD_MS   2000
// Blink half-period when in bind mode (ms) – full blink = 2×
#define LED_BIND_BLINK_MS       100
// Number of fast blinks fired when the model changes (one blink = model+1)
#define LED_MODEL_BLINK_MS      150
// Software PWM period (µs).  PC13 has no hardware PWM on the F401.
#define LED_PWM_PERIOD_US       1000

class LEDController
{
public:
    LEDController();

    // Call once in setup() with the LED pin number
    void begin(uint8_t pin);

    // Call every loop iteration to update LED state
    void refresh();

    // Signal-based brightness modes
    void setSignal(bool present);   // true = signal OK (breathe), false = off
    void setBinding(bool on);       // true = fast blink mode
    void modelChanged(int8_t model); // blink (model+1) times to confirm

private:
    uint8_t  _pin;
    bool     _signalPresent;
    bool     _binding;
    bool     _ledOn;          // current physical LED state

    // Model-confirmation blink state
    uint8_t  _blinkCount;     // remaining half-cycles
    uint32_t _blinkNext;      // millis() for next toggle

    // Breathing state
    // (computed from millis(), no extra state needed)

    void     writeBrightness(uint8_t brightness); // 0=off, 255=full (software PWM, active-LOW)
    uint8_t  breathValue() const;
};

#endif // LED_CONTROLLER_H
