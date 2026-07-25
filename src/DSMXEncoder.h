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

    // Call every loop iteration.  Transmits a DSMX frame whenever a new
    // SBUS frame is available from the reader.
    void update();

    // Read-back for main / debug
    bool       isBinding()     const { return _binding; }
    int8_t     selectedModel() const { return _selectedModel; }

    // Set bind mode from the onboard key button
    void setBinding(bool on);

private:
    SBUSReader*   _reader;
    LEDController* _led;

    bool    _binding;
    int8_t  _selectedModel;
    int8_t  _modelChangeTarget;
    int8_t  _modelChangeCounter; // counts down from MODEL_CHANGE_FRAMES to 0

    void transmitFrame(const uint16_t* sbusChannels);
    void refreshModel(uint16_t sbusModelCh);
    void commitModel(int8_t model);
};

#endif // DSMX_ENCODER_H
