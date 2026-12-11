#ifndef DSMX_ENCODER_H
#define DSMX_ENCODER_H

#include <Arduino.h>
#include "Defines.h"
#include "SBUSReader.h"
#include "LEDController.h"

class DSMXEncoder
{
public:
    DSMXEncoder();

    void begin(SBUSReader* reader, LEDController* led);

    // Call every loop iteration.  Picks up new SBUS frames from the reader and
    // transmits a DSMX frame every DSMX_FRAME_INTERVAL_MS while signal is valid.
    void update();

    // Read-back for main / debug
    bool       isBinding()     const { return _binding; }
    int8_t     selectedModel() const { return _selectedModel; }

    // Set bind mode from the onboard key button
    void setBinding(bool on);

    // Bind from the very first frame after power-up.  The RF module shares the
    // power supply and evaluates the bind bit only at its own power-up (DX5e
    // module, measured), so bind frames are sent at once, before SBUS arrives,
    // with all channels centred and the throttle (channel 1) at minimum.
    void beginBindAtBoot();

private:
    SBUSReader*   _reader;
    LEDController* _led;

    bool    _binding;
    bool    _bootBind;           // bind requested at power-up: send without SBUS
    bool    _lastChBind;         // last bind state requested via channel 7
    int8_t  _selectedModel;
    int8_t  _modelChangeTarget;
    int8_t  _modelChangeCounter; // counts down from MODEL_CHANGE_FRAMES to 0

    uint16_t _channels[SBUS_CHANNELS]; // latest SBUS snapshot
    bool     _haveChannels;
    uint32_t _lastTxMs;

    void transmitFrame(const uint16_t* sbusChannels);
    void refreshModel(uint16_t sbusModelCh);
    void commitModel(int8_t model);
};

#endif // DSMX_ENCODER_H
