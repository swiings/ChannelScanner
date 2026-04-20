#include "RadioManager.h"

// ── Static members ───────────────────────────────────────────────
volatile bool RadioManager::_packetFlag = false;
RadioManager* RadioManager::_instance   = nullptr;

void IRAM_ATTR RadioManager::onPacketISR() {
    if (_instance) _instance->_packetFlag = true;
}

// ── Constructor ──────────────────────────────────────────────────
RadioManager::RadioManager()
    : _spi(FSPI)
    , _module(nullptr)
    , _radio(nullptr)
    , _callback(nullptr)
    , _frequency(SLOT_0_FREQ)
    , _sf(DEFAULT_SF)
    , _bw(DEFAULT_BW)
    , _initialized(false)
{
    _instance = this;
}

// ── begin() ──────────────────────────────────────────────────────
bool RadioManager::begin() {
    // Bring up FSPI on the radio pins
    _spi.begin(RADIO_SCK_PIN, RADIO_MISO_PIN, RADIO_MOSI_PIN, RADIO_CS_PIN);

    _module = new Module(
        RADIO_CS_PIN,
        RADIO_IRQ_PIN,
        RADIO_RST_PIN,
        RADIO_BUSY_PIN,
        _spi
    );
    _radio = new SX1262(_module);

    Serial.println("[Radio] Initializing SX1262...");

    int state = _radio->begin(
        _frequency,         // carrier frequency MHz
        _bw,                // bandwidth kHz
        _sf,                // spreading factor
        DEFAULT_CR,         // coding rate (5 = 4/5)
        DEFAULT_SYNC_WORD,  // Meshtastic sync word 0x2B
        22,                 // TX power dBm (unused — RX only)
        DEFAULT_PREAMBLE,   // preamble length symbols
        1.8f                // tcxoVoltage — DIO3, 1.8 V (confirmed from flash log)
        // useRegulatorLDO defaults to false
    );

    if (state != RADIOLIB_ERR_NONE) {
        Serial.printf("[Radio] begin() error: %d\n", state);
        return false;
    }

    // DIO2 drives the RF switch on this module (confirmed: Meshtastic sets this)
    state = _radio->setDio2AsRfSwitch(true);
    if (state != RADIOLIB_ERR_NONE) {
        Serial.printf("[Radio] setDio2AsRfSwitch error: %d\n", state);
        // Non-fatal — continue
    }

    // Boosted LNA gain for best RX sensitivity (Meshtastic also enables this)
    state = _radio->setRxBoostedGainMode(true);
    if (state != RADIOLIB_ERR_NONE) {
        Serial.printf("[Radio] setRxBoostedGainMode error: %d\n", state);
        // Non-fatal — continue
    }

    // Passive RX only — never call transmit
    _radio->setPacketReceivedAction(onPacketISR);

    state = _radio->startReceive();
    if (state != RADIOLIB_ERR_NONE) {
        Serial.printf("[Radio] startReceive() error: %d\n", state);
        return false;
    }

    _initialized = true;
    Serial.printf("[Radio] Ready — %.3f MHz  SF%u  BW%.0f kHz  sync=0x%02X\n",
                  _frequency, _sf, _bw, DEFAULT_SYNC_WORD);
    return true;
}

// ── update() — call from radio task, drains ISR flag ─────────────
void RadioManager::update() {
    if (!_initialized || !_packetFlag) return;
    _packetFlag = false;

    int len = _radio->getPacketLength();
    if (len <= 0 || len > 255) {
        restartRX();
        return;
    }

    RawCapture cap;
    cap.length          = (uint8_t)len;
    cap.frequency       = _frequency;
    cap.rssi            = (int16_t)_radio->getRSSI();
    cap.snr             = _radio->getSNR();
    cap.spreadingFactor = _sf;
    cap.bandwidth       = _bw;

    int state = _radio->readData(cap.data, len);
    if (state != RADIOLIB_ERR_NONE && state != RADIOLIB_ERR_CRC_MISMATCH) {
        Serial.printf("[Radio] readData error: %d\n", state);
        restartRX();
        return;
    }

    Serial.printf("[Radio] PKT len=%-3u  RSSI=%-5d  SNR=%+.1f  %.3f MHz\n",
                  len, cap.rssi, cap.snr, cap.frequency);

    if (_callback) _callback(cap);

    restartRX();
}

// ── restartRX() ──────────────────────────────────────────────────
bool RadioManager::restartRX() {
    int state = _radio->startReceive();
    if (state != RADIOLIB_ERR_NONE) {
        Serial.printf("[Radio] restartRX error: %d\n", state);
        return false;
    }
    return true;
}

// ── ChannelScan extensions ────────────────────────────────────────

float RadioManager::getRSSIInst() {
    if (!_initialized) return -128.0f;
    // SX1262 GetRssiInst (0x15): valid any time radio is in Rx mode.
    // RadioLib exposes this as getRSSI(false) — packet=false reads the
    // instantaneous register rather than the last-packet latch.
    return _radio->getRSSI(false);
}

bool RadioManager::readPacketRSSI(float& rssi_out) {
    if (!_initialized || !_packetFlag) return false;
    _packetFlag = false;

    int len = _radio->getPacketLength();
    if (len <= 0) { restartRX(); return false; }

    rssi_out = _radio->getRSSI(); // packet RSSI (getRSSI(true))

    // Drain packet data so the radio buffer is clear for the next Rx
    uint8_t dummy[256];
    _radio->readData(dummy, (uint8_t)min(len, 255));

    restartRX();
    return true;
}

// ── Reconfiguration helpers ──────────────────────────────────────
void RadioManager::setCallback(RadioCallback cb) { _callback = cb; }

bool RadioManager::setFrequency(float freqMHz) {
    if (!_initialized) return false;
    if (_radio->setFrequency(freqMHz) != RADIOLIB_ERR_NONE) return false;
    _frequency = freqMHz;
    return restartRX();
}

bool RadioManager::setSpreadingFactor(uint8_t sf) {
    if (!_initialized) return false;
    if (_radio->setSpreadingFactor(sf) != RADIOLIB_ERR_NONE) return false;
    _sf = sf;
    return restartRX();
}

bool RadioManager::setBandwidth(float bwKHz) {
    if (!_initialized) return false;
    if (_radio->setBandwidth(bwKHz) != RADIOLIB_ERR_NONE) return false;
    _bw = bwKHz;
    return restartRX();
}

bool RadioManager::configure(float freqMHz, uint8_t sf, float bwKHz) {
    if (!_initialized) return false;
    if (_radio->setFrequency(freqMHz)     != RADIOLIB_ERR_NONE) return false;
    if (_radio->setSpreadingFactor(sf)    != RADIOLIB_ERR_NONE) return false;
    if (_radio->setBandwidth(bwKHz)       != RADIOLIB_ERR_NONE) return false;
    _frequency = freqMHz;
    _sf        = sf;
    _bw        = bwKHz;
    return restartRX();
}
