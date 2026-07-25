# SBUS2DSM

SBUS2DSM is STM32F411CE Black Pill firmware that converts SBUS channel data into the serial DSMX stream expected by a Spektrum RF module.

The firmware reads inverted SBUS on USART1, decodes 16 SBUS channels, and transmits a 6-channel DSMX frame on USART2. It also supports Spektrum ModelMatch model selection, bind control, and onboard LED diagnostics.

## Features

- SBUS input at 100000 baud, 8E2 (inverted)
- Spektrum DSMX output at 125000 baud, 8N1
- 16 SBUS channels decoded
- First 6 channels forwarded to DSMX
- ModelMatch selection from SBUS channel 7
- Bind mode from SBUS channel 7 and onboard KEY button
- Onboard LED status indication on the Black Pill

## Hardware target

- Board: STM32F411CE Black Pill
- Framework: Arduino via PlatformIO
- CPU clock: 96 MHz
- Upload method: USB DFU by default

The code is configured in [platformio.ini](platformio.ini) and pin definitions live in [src/Defines.h](src/Defines.h).

## Black Pill pinout

| Black Pill label | MCU pin | Direction | Function | Notes |
|---|---|---|---|---|
| A10 | PA10 | Input | SBUS signal input | USART1 RX, 100000 baud, 8E2, RX inverted by `USART_CR2.RXINV` |
| A2 | PA2 | Output | DSMX serial output | USART2 TX, 125000 baud |
| A3 | PA3 | Unused in app | USART2 RX reserve | Required to instantiate STM32 Arduino `HardwareSerial` for USART2 |
| A0 | PA0 | Input | KEY button / bind request | Active low, internal pull-up enabled |
| C13 | PC13 | Output | Onboard status LED | Active low |
| GND | GND | Power reference | Common ground | Must be shared with radio and DSMX RF module |

### Wiring summary

- Connect the radio SBUS signal to Black Pill A10.
- Connect the Spektrum RF module serial input to Black Pill A2.
- Connect grounds together.
- Keep all signal levels at 3.3 V logic.

## Runtime behavior

### 1. SBUS receive path

The SBUS reader:

- listens on USART1 at 100000 baud, 8E2
- validates 25-byte SBUS frame shape (start and end byte)
- decodes 16 packed 11-bit channels
- stores the flags byte
- marks signal loss if no valid frame is seen for 500 ms

### 2. DSMX transmit path

Whenever a fresh SBUS frame is available, the encoder sends one DSMX frame on USART2.

Current DSMX output format:

- DSMX mode enabled
- EU bit enabled
- bind bit set only when bind mode is active
- model byte set to current ModelMatch slot
- channels 1 through 6 encoded as 10-bit DSM values

The channel conversion is linear:

- SBUS range: 172 to 1811
- DSMX output range: 0 to 1023

## Channel usage

The firmware forwards the first 6 decoded SBUS channels directly and in order.

SBUS channel 7 (index 6) is reserved for module control:

- model select from 0 to 9 (distance from center)
- bind active above `SBUS_BIND_THRESHOLD`
- model changes are committed after `MODEL_CHANGE_FRAMES` consecutive frames

## KEY button behavior

The onboard KEY button on A0 toggles bind mode on a falling edge with 50 ms debounce.

When valid SBUS frames are present, channel 7 bind state continues to be applied by the encoder.

## LED behavior

| LED pattern | Meaning |
|---|---|
| Off | No valid SBUS signal |
| Breathing | Valid SBUS signal present |
| Fast blink | Bind mode active |
| 1 to 10 short flashes | Model changed to slot 0 through 9 |

## Software structure

- [src/main.cpp](src/main.cpp): setup loop, button handling, top-level orchestration
- [src/SBUSReader.h](src/SBUSReader.h) and [src/SBUSReader.cpp](src/SBUSReader.cpp): SBUS receive, frame decode, signal timeout
- [src/DSMXEncoder.h](src/DSMXEncoder.h) and [src/DSMXEncoder.cpp](src/DSMXEncoder.cpp): DSMX frame generation, model selection, bind handling
- [src/LEDController.h](src/LEDController.h) and [src/LEDController.cpp](src/LEDController.cpp): LED patterns
- [src/Defines.h](src/Defines.h): pins and protocol constants

## Build and flash

```powershell
pio run
```

Default upload is DFU (configured in [platformio.ini](platformio.ini)):

```powershell
pio run -t upload
```