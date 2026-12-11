#ifndef DEFINES_H
#define DEFINES_H

#include <Arduino.h>

// ---- SBUS input (from radio) ----
// Physical SBUS is inverted TTL and typically uses 100000 baud, 8E2.
// USART1 RX is inverted in software via CR2.RXINV after begin().
#define SBUS_SERIAL     Serial1
#define SBUS_RX_PIN     PA10    // USART1 RX (connect SBUS signal here)
#define SBUS_BAUD       100000

// ---- DSMX output (to Spektrum RF module) ----
#define DSMX_SERIAL     dsmxSerial
#define DSMX_RX_PIN     PA3     // USART2 RX (unused, but required to instantiate the port)
#define DSMX_TX_PIN     PA2     // USART2 TX
#define DSMX_BAUD       125000
// Interval between DSMX frames sent to the RF module (ms)
#define DSMX_FRAME_INTERVAL_MS  22

extern HardwareSerial dsmxSerial;

// ---- Onboard peripherals (STM32F401CC Black Pill) ----
// LED on PC13 is active LOW (LED on = LOW)
#define LED_PIN         PC13
// KEY button on PA0 is active LOW (pressed = LOW), use INPUT_PULLUP
#define KEY_PIN         PA0

// ---- Channel configuration ----
// Total SBUS channels decoded
#define SBUS_CHANNELS       16
// Number of RC channels forwarded to DSMX (excludes model-select channel)
#define DSMX_CHANNELS       6
// 0-based channel index used for model selection (channel 7)
#define MODEL_SELECT_CH     6

// ---- SBUS value range ----
#define SBUS_MIN        172
#define SBUS_MAX        1811

// ---- Model selection logic ----
// Number of consecutive SBUS frames with the same model before a switch is committed
#define MODEL_CHANGE_FRAMES 20
// Ch7 above this value requests bind; at or below it selects the model
// (slightly above the SBUS midpoint of ~991 to give a dead band at centre)
#define SBUS_BIND_THRESHOLD 1020

// ---- Signal-loss timeout ----
// If no valid SBUS frame is received within this time (ms), signal is considered lost
#define SIGNAL_TIMEOUT_MS   500

#endif // DEFINES_H
