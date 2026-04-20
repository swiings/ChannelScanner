// ================================================================
// ChannelScanner.cpp — HAXX Channel Scanner firmware
// ================================================================
#include "ChannelScanner.h"

// ── Constructor ──────────────────────────────────────────────────
ChannelScanner::ChannelScanner(RadioManager& radio)
    : _radio(radio)
    , _state(ScanState::IDLE)
    , _threshold(-110)
    , _p1Slot(0)
    , _p1DwellStart(0)
    , _p1SweepCount(1)
    , _p1SweepsDone(0)
    , _shortListCount(0)
    , _p2FreqIdx(0)
    , _p2PresetIdx(0)
    , _p2DwellStart(0)
    , _p2DwellMs(CS_P2_DWELL_MS_DEFAULT)
    , _p2Hits(0)
    , _p2BestRssi(-128.0f)
{}

// ── Public API ───────────────────────────────────────────────────

void ChannelScanner::start(int16_t threshold, uint8_t p1Count, uint32_t dwellMs) {
    if (_state != ScanState::IDLE && _state != ScanState::COMPLETE) return;
    _threshold      = threshold;
    _p1SweepCount   = (p1Count >= 1 && p1Count <= 20) ? p1Count : 1;
    _p1SweepsDone   = 0;
    _p2DwellMs      = (dwellMs >= 100 && dwellMs <= 600000UL) ? dwellMs : CS_P2_DWELL_MS_DEFAULT;
    _shortListCount = 0;
    _beginP1();
}

void ChannelScanner::stop() {
    if (_state == ScanState::IDLE || _state == ScanState::COMPLETE) return;
    _state = ScanState::STOPPING;
    Serial.println(F("{\"type\":\"scan_stopped\"}"));
    _state = ScanState::IDLE;
}

// ── Main loop tick ───────────────────────────────────────────────

void ChannelScanner::update() {
    switch (_state) {

    case ScanState::P1_SWEEP: {
        // Wait for Phase 1 dwell to expire, then sample RSSI
        if (millis() - _p1DwellStart >= CS_P1_DWELL_MS) {
            _finishP1Slot();
        }
        break;
    }

    case ScanState::P2_DWELL: {
        float pktRssi;
        if (_radio.readPacketRSSI(pktRssi)) {
            // Packet received during this dwell slot
            _p2Hits++;
            if (pktRssi > _p2BestRssi) _p2BestRssi = pktRssi;
        }
        if (millis() - _p2DwellStart >= _p2DwellMs) {
            _finishP2Slot();
        }
        break;
    }

    case ScanState::STOPPING:
        _state = ScanState::IDLE;
        break;

    default:
        break;
    }
}

// ── Phase 1 ──────────────────────────────────────────────────────

void ChannelScanner::_beginP1() {
    _p1Slot  = 0;
    _state   = ScanState::P1_SWEEP;
    Serial.println(F("{\"type\":\"scan_start\",\"phase\":1}"));
    _beginP1Slot();
}

void ChannelScanner::_beginP1Slot() {
    float freq = slotToFreq(_p1Slot);
    // setFrequency() internally calls startReceive() — radio is in Rx mode
    _radio.setFrequency(freq);
    _p1DwellStart = millis();
}

void ChannelScanner::_finishP1Slot() {
    float freq  = slotToFreq(_p1Slot);
    float rssi  = _radio.getRSSIInst();
    bool  onList = (rssi > (float)_threshold);

    if (onList) {
        // Only add if not already shortlisted from a previous sweep
        bool already = false;
        for (uint8_t i = 0; i < _shortListCount; i++) {
            if (_shortList[i] == _p1Slot) { already = true; break; }
        }
        if (!already) _shortList[_shortListCount++] = _p1Slot;
    }

    _emitP1Step(_p1Slot, freq, rssi, onList);

    _p1Slot++;
    if (_p1Slot >= CS_SLOT_COUNT) {
        _finishP1();
    } else {
        _beginP1Slot();
    }
}

void ChannelScanner::_finishP1() {
    _p1SweepsDone++;
    _emitP1Complete(_p1SweepsDone, _p1SweepCount);

    if (_p1SweepsDone < _p1SweepCount) {
        // More sweeps requested — restart Phase 1, keep accumulated shortlist
        _p1Slot = 0;
        // _state stays P1_SWEEP
        Serial.println(F("{\"type\":\"scan_start\",\"phase\":1}"));
        _beginP1Slot();
        return;
    }

    // All sweeps done — proceed to Phase 2
    if (_shortListCount == 0) {
        _finishP2(); // nothing to dwell on
    } else {
        _beginP2();
    }
}

// ── Phase 2 ──────────────────────────────────────────────────────

void ChannelScanner::_beginP2() {
    _p2FreqIdx   = 0;
    _p2PresetIdx = 0;
    _state       = ScanState::P2_DWELL;   // ← must set before _beginP2Slot()
    Serial.println(F("{\"type\":\"scan_start\",\"phase\":2}"));
    _beginP2Slot();
}

void ChannelScanner::_beginP2Slot() {
    uint8_t      slot   = _shortList[_p2FreqIdx];
    float        freq   = slotToFreq(slot);
    const PresetDef& pr = CS_PRESETS[_p2PresetIdx];

    _radio.configure(freq, pr.sf, pr.bw);
    _p2DwellStart = millis();
    _p2Hits       = 0;
    _p2BestRssi   = -128.0f;
}

void ChannelScanner::_finishP2Slot() {
    uint8_t      slot   = _shortList[_p2FreqIdx];
    float        freq   = slotToFreq(slot);
    const char*  preset = CS_PRESETS[_p2PresetIdx].code;

    _emitP2Step(slot, freq, preset, _p2Hits, _p2Hits > 0 ? _p2BestRssi : 0.0f);

    _p2PresetIdx++;
    if (_p2PresetIdx >= CS_PRESET_COUNT) {
        _finishP2Freq();
    } else {
        _beginP2Slot();
    }
}

void ChannelScanner::_finishP2Freq() {
    uint8_t slot = _shortList[_p2FreqIdx];
    float   freq = slotToFreq(slot);
    _emitP2FreqComplete(slot, freq);

    _p2FreqIdx++;
    _p2PresetIdx = 0;
    if (_p2FreqIdx >= _shortListCount) {
        _finishP2();
    } else {
        _beginP2Slot();
    }
}

void ChannelScanner::_finishP2() {
    _emitScanComplete();
    _state = ScanState::COMPLETE;
}

// ── JSON emitters ─────────────────────────────────────────────────

void ChannelScanner::_emitP1Step(uint8_t slot, float freq, float rssi, bool onList) {
    // {"type":"p1_step","slot":N,"freq":902.000,"rssi":-95,"shortlist":false}
    Serial.print(F("{\"type\":\"p1_step\",\"slot\":"));
    Serial.print(slot);
    Serial.print(F(",\"freq\":"));
    Serial.print(freq, 3);
    Serial.print(F(",\"rssi\":"));
    Serial.print((int)rssi);
    Serial.print(F(",\"shortlist\":"));
    Serial.print(onList ? F("true") : F("false"));
    Serial.println('}');
}

void ChannelScanner::_emitP1Complete(uint8_t sweep, uint8_t of) {
    // {"type":"p1_complete","sweep":1,"of":3,"shortlist":[19,42,61]}
    Serial.print(F("{\"type\":\"p1_complete\",\"sweep\":"));
    Serial.print(sweep);
    Serial.print(F(",\"of\":"));
    Serial.print(of);
    Serial.print(F(",\"shortlist\":["));
    for (uint8_t i = 0; i < _shortListCount; i++) {
        if (i) Serial.print(',');
        Serial.print(_shortList[i]);
    }
    Serial.println(F("]}"));
}

void ChannelScanner::_emitP2Step(uint8_t slot, float freq,
                                  const char* preset,
                                  uint8_t hits, float rssi) {
    // {"type":"p2_step","slot":19,"freq":906.750,"preset":"LF","hits":2,"rssi":-91}
    Serial.print(F("{\"type\":\"p2_step\",\"slot\":"));
    Serial.print(slot);
    Serial.print(F(",\"freq\":"));
    Serial.print(freq, 3);
    Serial.print(F(",\"preset\":\""));
    Serial.print(preset);
    Serial.print(F("\",\"hits\":"));
    Serial.print(hits);
    if (hits > 0) {
        Serial.print(F(",\"rssi\":"));
        Serial.print((int)rssi);
    }
    Serial.println('}');
}

void ChannelScanner::_emitP2FreqComplete(uint8_t slot, float freq) {
    // {"type":"p2_freq_complete","slot":19,"freq":906.750}
    Serial.print(F("{\"type\":\"p2_freq_complete\",\"slot\":"));
    Serial.print(slot);
    Serial.print(F(",\"freq\":"));
    Serial.print(freq, 3);
    Serial.println('}');
}

void ChannelScanner::_emitScanComplete() {
    Serial.println(F("{\"type\":\"scan_complete\"}"));
}
