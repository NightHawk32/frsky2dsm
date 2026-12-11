# SBUS2DSM

SBUS2DSM is STM32F401CCU6 Black Pill firmware that converts SBUS channel data into the serial DSMX stream expected by a Spektrum RF module.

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

- Board: Black Pill with STM32F401CCU6 (25 MHz crystal, 256 KB flash, 64 KB RAM)
- Framework: Arduino via PlatformIO
- CPU clock: 84 MHz
- Note: firmware built for the F411CE does not start on the F401CC (its stack lies outside the 64 KB RAM)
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
- validates 25-byte SBUS frame shape (start byte `0x0F`, end byte `0x00` or SBUS2 `0x04`/`0x14`/`0x24`/`0x34`)
- decodes 16 packed 11-bit channels
- stores the flags byte
- drops frames with the failsafe flag set
- marks signal loss if no valid, non-failsafe frame is seen for 500 ms

### 2. DSMX transmit path

The encoder keeps a snapshot of the latest SBUS channels and sends one DSMX frame on USART2 every 22 ms (`DSMX_FRAME_INTERVAL_MS`).

Output stops on SBUS signal loss or failsafe, so the RF module stops transmitting and the model's receiver enters its own failsafe.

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

- lower half selects the model: centre = model 0, full low = model 9 (10 equal steps)
- upper half above `SBUS_BIND_THRESHOLD` (1020) requests bind; the selected model is kept while in this position
- model changes are committed after `MODEL_CHANGE_FRAMES` consecutive frames
- bind via channel 7 is edge-triggered: moving into or out of the bind position switches bind on or off

## KEY button behavior

- **Held at power-up:** bind from the very first frame (see *Binding*). Bind frames are sent immediately, before SBUS arrives, with all channels centred and the throttle (channel 1) at minimum.
- **Pressed while running:** toggles the bind bit on a falling edge with 50 ms debounce.

The button works independently of channel 7: channel 7 only changes the bind state when it moves into or out of the bind position.

## Binding

Measured with a DX5e RF module and an AR6210 receiver (SDR captures, 2026-12):

1. The module evaluates the bind bit **only at its own power-up**. Setting the bind bit later (KEY press or channel 7 while running) is ignored by the module. Because the module shares the power supply with the Black Pill, binding means: hold KEY while powering up.
2. The receiver must already be **in bind mode before the module powers up**. Binding then completes within about a second. A receiver put into bind mode later did not bind.
3. Procedure: power off, put the receiver in bind mode, hold KEY, power on, release KEY after about a second. The LED blinks fast. Once the receiver has bound, power-cycle as usual.

What the module sends:
- During bind, ordinary DSM2 packets on two fixed channels, one every 22 ms on each.
- Without a receiver this goes on indefinitely.
- After binding, normal DSMX hopping on 23 channels.

## Test-pattern firmware

`pio run -e dsm_test_pattern` builds [src/TestPattern.cpp](src/TestPattern.cpp) instead of `main.cpp`. It drives the module with known values and needs no SBUS, for air captures and module tests:

- **Channels:** channel 1 counts 0..1023 and holds each value for 500 ms; channels 2..6 are fixed at 0, 1023, 512, 682 and 341. Model 0, DSMX + EU.
- **KEY:** short press toggles the bind bit; long press (≥ 1 s) toggles DSMX/DSM2; held at power-up binds from the first frame.
- **USB:** CDC serial (115200) prints the mode and every new channel 1 value with the board time.

## LED behavior

| LED pattern | Meaning |
|---|---|
| Off | No valid SBUS signal |
| Breathing (software PWM) | Valid SBUS signal present |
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

DFU tips:
- Enter DFU with BOOT0 held while tapping NRST, and keep BOOT0 held about a second longer.
- After the upload, press NRST once to start the firmware.
- Behind USB hubs, uploads can abort halfway ("SET_ADDRESS get_status"). Plug the board directly into the PC.