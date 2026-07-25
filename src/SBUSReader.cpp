#include "SBUSReader.h"

SBUSReader::SBUSReader()
    : _bufLen(0), _lastByteMs(0), _lastValidFrameMs(0),
      _frameReady(false), _flags(0)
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
    return (millis() - _lastValidFrameMs) < SIGNAL_TIMEOUT_MS;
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

    // Basic frame validation: start byte and standard end byte.
    // Some receivers may emit 0x04/0x14 variants, but 0x00 is expected here.
    if (_buf[24] != SBUS_END_BYTE) {
        _bufLen = 0;
        return;
    }

    decodeChannels(_buf + 1);
    _flags = _buf[23];

    _frameReady = true;
    _lastValidFrameMs = millis();
    _bufLen = 0;
}