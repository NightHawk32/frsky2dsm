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
      _binding(false), _bootBind(false), _lastChBind(false), _selectedModel(-2),
      _modelChangeTarget(-1), _modelChangeCounter(-1),
      _haveChannels(false), _lastTxMs(0)
{
    memset(_channels, 0, sizeof(_channels));
}

void DSMXEncoder::begin(SBUSReader* reader, LEDController* led)
{
    _reader = reader;
    _led    = led;

    DSMX_SERIAL.begin(DSMX_BAUD, SERIAL_8N1);
}

void DSMXEncoder::update()
{
    if (_reader->isFrameReady()) {
        // Take a snapshot of the latest SBUS channel values
        for (uint8_t i = 0; i < SBUS_CHANNELS; i++) {
            _channels[i] = _reader->getChannel(i);
        }
        _haveChannels = true;

        // Update model selection / bind using channel 7 (index MODEL_SELECT_CH)
        refreshModel(_channels[MODEL_SELECT_CH]);
    }

    const bool live = _haveChannels && _reader->hasSignal();

    // Stop transmitting on signal loss or SBUS failsafe so the RF module
    // stops sending and the model's receiver enters its own failsafe.
    // Exception: bind requested at power-up, which has to reach the module
    // before SBUS is available.
    if (!live && !_bootBind) return;

    // SBUS arrives every 7-14 ms; the module expects a fixed, slower rate.
    const uint32_t now = millis();
    if (_lastTxMs != 0 && (now - _lastTxMs) < DSMX_FRAME_INTERVAL_MS) return;
    _lastTxMs = now;

    if (live) {
        transmitFrame(_channels);
    } else {
        uint16_t neutral[SBUS_CHANNELS];
        for (uint8_t i = 0; i < SBUS_CHANNELS; i++) neutral[i] = (SBUS_MIN + SBUS_MAX) / 2;
        neutral[0] = SBUS_MIN;                          // throttle low
        transmitFrame(neutral);
    }
}

void DSMXEncoder::beginBindAtBoot()
{
    _bootBind = true;
    setBinding(true);
    update();                                           // first frame right away
}

void DSMXEncoder::setBinding(bool on)
{
    if (!on) _bootBind = false;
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
// Channel 7 (MODEL_SELECT_CH) selects the model and requests bind.
//
// Lower half (centre down to SBUS_MIN): the distance below centre is divided
// into 10 model slots, centre = model 0, full low = model 9.
//
// Upper half above SBUS_BIND_THRESHOLD: bind request.  The model selection is
// left unchanged while the channel is in the bind position.  Bind is
// edge-triggered so the KEY button can still toggle bind independently.
void DSMXEncoder::refreshModel(uint16_t sbusModelCh)
{
    const bool chBind = (sbusModelCh > SBUS_BIND_THRESHOLD);
    if (chBind != _lastChBind) {
        _lastChBind = chBind;
        setBinding(chBind);
    }
    if (chBind) return;

    const int16_t centre    = (SBUS_MIN + SBUS_MAX) / 2;            // ~991
    const int16_t halfRange = (SBUS_MAX - SBUS_MIN) / 2;            // ~819

    int16_t clamped = (int16_t)sbusModelCh;
    if (clamped < SBUS_MIN) clamped = SBUS_MIN;

    // Distance below centre → 0 = centre, halfRange = full low
    const int16_t dist = (clamped < centre) ? (centre - clamped) : 0;

    // Map distance to model index 0–9
    int8_t model = (int8_t)((int32_t)dist * 10 / halfRange);
    if (model > 9) model = 9;

    // Hysteresis: only commit the new model after MODEL_CHANGE_FRAMES
    // consecutive frames with the same target (mirrors PPM2DSM logic).
    if (_modelChangeCounter == -1) {
        // Very first frame – commit immediately
        commitModel(model);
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
}

void DSMXEncoder::commitModel(int8_t model)
{
    _selectedModel      = model;
    _modelChangeTarget  = model;
    _modelChangeCounter = MODEL_CHANGE_FRAMES; // arm hysteresis for next change
    _led->modelChanged(model);
}
