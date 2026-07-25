#include "DSMXEncoder.h"

// ─── DSM header byte 0 bit flags ─────────────────────────────────────────────
// Bit 7  (0x80) : 1 = Bind
// Bit 6  (0x40) : 1 = Extended transmitter range (US)
// Bit 5  (0x20) : 1 = Range test
// Bit 4  (0x10) : 1 = EU frequency band
// Bit 3  (0x08) : 1 = DSMX, 0 = DSM2
// Bit 0  (0x01) : 1 = Heli mode
#define DSM_HDR0_DSMX   0x08
#define DSM_HDR0_EU     0x10
#define DSM_HDR0_BIND   0x80

DSMXEncoder::DSMXEncoder()
    : _reader(nullptr), _led(nullptr),
      _binding(false), _selectedModel(-2),
      _modelChangeTarget(-1), _modelChangeCounter(-1)
{
}

void DSMXEncoder::begin(SBUSReader* reader, LEDController* led)
{
    _reader = reader;
    _led    = led;

    DSMX_SERIAL.begin(DSMX_BAUD, SERIAL_8N1);
}

void DSMXEncoder::update()
{
    if (!_reader->isFrameReady()) return;

    // Build a local snapshot of SBUS channel values
    uint16_t ch[SBUS_CHANNELS];
    for (uint8_t i = 0; i < SBUS_CHANNELS; i++) {
        ch[i] = _reader->getChannel(i);
    }

    // Update model selection using channel 7 (index MODEL_SELECT_CH)
    refreshModel(ch[MODEL_SELECT_CH]);

    transmitFrame(ch);
}

void DSMXEncoder::setBinding(bool on)
{
    if (_binding != on) {
        _binding = on;
        _led->setBinding(_binding);
    }
}

// ─── Private ─────────────────────────────────────────────────────────────────

// Map a SBUS value (172–1811) to a DSMX 10-bit value (0–1023).
static inline uint16_t sbusToDSM(uint16_t sbus)
{
    // constrain to valid SBUS range, then map linearly
    if (sbus < SBUS_MIN) sbus = SBUS_MIN;
    if (sbus > SBUS_MAX) sbus = SBUS_MAX;
    return (uint16_t)(((uint32_t)(sbus - SBUS_MIN) * 1023u) / (SBUS_MAX - SBUS_MIN));
}

void DSMXEncoder::transmitFrame(const uint16_t* sbusChannels)
{
    // Frame layout:
    //   Byte 0 : DSM header 0  (mode flags)
    //   Byte 1 : model number  (0–9)
    //   Bytes 2–13 : 6 channel pairs  (channel index + 10-bit value)
    uint8_t frame[2 + DSMX_CHANNELS * 2];

    frame[0] = DSM_HDR0_DSMX | DSM_HDR0_EU | (_binding ? DSM_HDR0_BIND : 0x00);
    frame[1] = (uint8_t)(_selectedModel < 0 ? 0 : _selectedModel);

    for (uint8_t i = 0; i < DSMX_CHANNELS; i++) {
        const uint16_t val = sbusToDSM(sbusChannels[i]);
        // Upper byte: [channel(4 bits) | val high 2 bits]
        // Lower byte: val low 8 bits
        frame[2 + i * 2]     = (uint8_t)((i << 2) | (val >> 8));
        frame[2 + i * 2 + 1] = (uint8_t)(val & 0xFF);
    }

    DSMX_SERIAL.write(frame, sizeof(frame));
}

// ─── Model selection ─────────────────────────────────────────────────────────
// Channel 7 (MODEL_SELECT_CH) selects the model.
//
// The SBUS range (172–1811) is mapped to 0–1535 after subtracting the
// midpoint.  The absolute value is then divided into 10 model slots.
//
// If the SBUS value is above SBUS_BIND_THRESHOLD (~1020), bind mode is
// additionally activated via the channel position (mirrors PPM2DSM behaviour
// where the positive half of the stick triggered bind).
void DSMXEncoder::refreshModel(uint16_t sbusModelCh)
{
    // Map full SBUS range to ±range around centre (equivalent to PPM µs logic)
    const int16_t centre  = (SBUS_MIN + SBUS_MAX) / 2;              // ~992
    const int16_t halfRange = (SBUS_MAX - SBUS_MIN) / 2;            // ~820

    int16_t clamped = (int16_t)sbusModelCh;
    if (clamped < SBUS_MIN) clamped = SBUS_MIN;
    if (clamped > SBUS_MAX) clamped = SBUS_MAX;

    // Absolute distance from centre → 0 = centre, halfRange = extremes
    const int16_t dist = abs(clamped - centre);

    // Map distance to model index 0–9
    int8_t model = (int8_t)((int32_t)dist * 10 / halfRange);
    if (model > 9) model = 9;

    // Hysteresis: only commit the new model after MODEL_CHANGE_FRAMES
    // consecutive frames with the same target (mirrors PPM2DSM logic).
    if (_modelChangeCounter == -1) {
        // Very first frame – commit immediately
        commitModel(model);
        // Detect "corners" bind: above bind threshold on first frame
        if (sbusModelCh > SBUS_BIND_THRESHOLD && !_binding) {
            _binding = true;
            _led->setBinding(true);
        }
    } else if (model == _selectedModel) {
        // Already on this model – nothing to do
        _modelChangeTarget  = model;
        _modelChangeCounter = MODEL_CHANGE_FRAMES;
    } else if (model != _modelChangeTarget) {
        // New target, start countdown
        _modelChangeTarget  = model;
        _modelChangeCounter = MODEL_CHANGE_FRAMES;
    } else if (_modelChangeCounter > 0) {
        _modelChangeCounter--;
    } else {
        // Counter reached 0 – commit
        commitModel(model);
    }

    // Bind-via-channel: high half of ch7 activates bind
    const bool chBind = (sbusModelCh > SBUS_BIND_THRESHOLD);
    if (chBind != _binding && _modelChangeCounter != -1) {
        _binding = chBind;
        _led->setBinding(_binding);
    }
}

void DSMXEncoder::commitModel(int8_t model)
{
    _selectedModel      = model;
    _modelChangeTarget  = model;
    _modelChangeCounter = MODEL_CHANGE_FRAMES; // arm hysteresis for next change
    _led->modelChanged(model);
}
