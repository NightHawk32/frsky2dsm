#ifndef SBUS_READER_H
#define SBUS_READER_H

#include <Arduino.h>
#include "Defines.h"

// Standard SBUS frame format: 25 bytes
// [0]   = 0x0F start byte
// [1-22]= 16 channels packed as 11-bit values
// [23]  = flags
// [24]  = end byte (0x00, or 0x04/0x14/0x24/0x34 for SBUS2)
#define SBUS_FRAME_SIZE     25
#define SBUS_START_BYTE     0x0F
#define SBUS_END_BYTE       0x00
#define SBUS2_END_MASK      0xCF
#define SBUS2_END_BYTE      0x04

// Flags byte bits
#define SBUS_FLAG_FRAME_LOST 0x04
#define SBUS_FLAG_FAILSAFE   0x08

// If there is a long byte gap, restart frame assembly.
#define SBUS_FRAME_GAP_MS   3

class SBUSReader
{
public:
    SBUSReader();

    // Call once in setup()
    void begin();

    // Call every loop iteration - drains the UART receive buffer
    void process();

    // Returns true if a fresh, validated frame is available since last call
    bool isFrameReady();

    // Returns the raw 11-bit SBUS channel value (0-based index)
    uint16_t getChannel(uint8_t index) const;

    // Returns the raw SBUS flags byte
    uint8_t getFlags() const;

    // Returns true if a valid, non-failsafe frame has been received within
    // SIGNAL_TIMEOUT_MS
    bool hasSignal() const;

private:
    uint8_t  _buf[SBUS_FRAME_SIZE];
    uint8_t  _bufLen;
    uint32_t _lastByteMs;
    uint32_t _lastValidFrameMs;
    bool     _frameReady;
    bool     _hadValidFrame;
    uint16_t _channels[SBUS_CHANNELS];
    uint8_t  _flags;

    void decodeChannels(const uint8_t* data);
    void processBuffer();
};

#endif // SBUS_READER_H