#include "SBUSReader.h"

SBUSReader::SBUSReader()
    : _bufLen(0), _lastByteMs(0), _lastValidFrameMs(0),
      _frameReady(false), _hadValidFrame(false), _flags(0)
{
    memset(_channels, 0, sizeof(_channels));
}

void SBUSReader::begin()
{
    // SBUS is inverted serial and usually transmitted as 100000 8E2.
    SBUS_SERIAL.begin(SBUS_BAUD, SERIAL_8E2);

    // Invert RX in hardware to match the electrical SBUS polarity.
#if defined(USART1) && defined(USART_CR2_RXINV)
    USART1->CR2 |= USART_CR2_RXINV;
#endif
}

void SBUSReader::process()
{
    const uint32_t now = millis();

    if (_bufLen > 0 && (now - _lastByteMs) >= SBUS_FRAME_GAP_MS) {
        _bufLen = 0;
    }

    while (SBUS_SERIAL.available()) {
        _lastByteMs = millis();

        if (_bufLen < SBUS_FRAME_SIZE) {
            _buf[_bufLen++] = (uint8_t)SBUS_SERIAL.read();
        } else {
            SBUS_SERIAL.read();
            _bufLen = 0;
        }

        processBuffer();
    }
}

bool SBUSReader::isFrameReady()
{
    if (_frameReady) {
        _frameReady = false;
        return true;
    }
    return false;
}

uint16_t SBUSReader::getChannel(uint8_t index) const
{
    if (index >= SBUS_CHANNELS) return SBUS_MIN;
    return _channels[index];
}

uint8_t SBUSReader::getFlags() const
{
    return _flags;
}

bool SBUSReader::hasSignal() const
{
    return _hadValidFrame && (millis() - _lastValidFrameMs) < SIGNAL_TIMEOUT_MS;
}

void SBUSReader::decodeChannels(const uint8_t* data)
{
    // data points to byte 1 of SBUS frame, where channels are packed.
    for (uint8_t ch = 0; ch < SBUS_CHANNELS; ch++) {
        const uint8_t bitPos   = ch * 11;
        const uint8_t byteIdx  = bitPos / 8;
        const uint8_t bitShift = bitPos % 8;

        uint32_t value = (uint32_t)data[byteIdx];
        value |= (uint32_t)data[byteIdx + 1] << 8;
        if (bitShift > 5) {
            value |= (uint32_t)data[byteIdx + 2] << 16;
        }
        _channels[ch] = (uint16_t)((value >> bitShift) & 0x07FF);
    }
}

void SBUSReader::processBuffer()
{
    if (_bufLen == 0) return;

    // Re-sync if the first byte is not an SBUS start byte.
    if (_buf[0] != SBUS_START_BYTE) {
        _bufLen = 0;
        return;
    }

    if (_bufLen < SBUS_FRAME_SIZE) {
        return;
    }

    // Frame validation: standard end byte or one of the SBUS2 variants.
    const uint8_t end = _buf[24];
    if (end != SBUS_END_BYTE && (end & SBUS2_END_MASK) != SBUS2_END_BYTE) {
        _bufLen = 0;
        return;
    }

    _flags = _buf[23];

    // In failsafe the channel values are not from the pilot; drop the frame
    // so hasSignal() times out and DSMX output stops.
    if (_flags & SBUS_FLAG_FAILSAFE) {
        _bufLen = 0;
        return;
    }

    decodeChannels(_buf + 1);

    _frameReady = true;
    _hadValidFrame = true;
    _lastValidFrameMs = millis();
    _bufLen = 0;
}