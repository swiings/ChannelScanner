#pragma once
// ================================================================
// ChannelScanner.h — HAXX Channel Scanner firmware
// Two-phase passive LoRa frequency survey, US 915 MHz band
// Driven by SerialCommander; results streamed as JSON lines.
// ================================================================
#include <Arduino.h>
#include "RadioManager.h"

// ── Frequency plan ───────────────────────────────────────────────
// 107 slots: 902.000 MHz to 928.500 MHz in 250 kHz steps
// slot N → 902.000 + N × 0.250 MHz
static constexpr float   CS_FREQ_START  = 902.000f;
static constexpr float   CS_FREQ_STEP   = 0.250f;
static constexpr uint8_t CS_SLOT_COUNT  = 107;

// Phase 1 RSSI dwell per slot (ms) — fixed hardware timing
static constexpr uint32_t CS_P1_DWELL_MS = 100;

// Phase 2 packet-listen dwell per preset (ms) — default; overridden by start command
static constexpr uint32_t CS_P2_DWELL_MS_DEFAULT = 5000;

// ── Meshtastic modem presets ─────────────────────────────────────
struct PresetDef {
    const char* code;
    uint8_t     sf;
    float       bw; // kHz
};

static const PresetDef CS_PRESETS[] = {
    { "LF", 11, 250.0f },   // LONG_FAST
    { "LS", 12, 125.0f },   // LONG_SLOW
    { "MF", 10, 250.0f },   // MEDIUM_FAST
    { "MS", 11, 125.0f },   // MEDIUM_SLOW
    { "SF",  7, 250.0f },   // SHORT_FAST
    { "SS",  8, 125.0f },   // SHORT_SLOW
    { "VL", 12,  62.5f },   // VERY_LONG_SLOW
    { "LM", 11,  62.5f },   // LONG_MOD
    { "ST",  7, 500.0f },   // SHORT_TURBO
    { "??", 11, 250.0f },   // UNKNOWN — use LF parameters as a catch-all
};
static constexpr uint8_t CS_PRESET_COUNT = 10;

// ── Scanner state machine ────────────────────────────────────────
enum class ScanState : uint8_t {
    IDLE,
    P1_SWEEP,   // Phase 1: RSSI sweep across all 107 slots
    P2_DWELL,   // Phase 2: packet-listen per preset on each shortlist slot
    COMPLETE,
    STOPPING,
};

// ── ChannelScanner ───────────────────────────────────────────────
class ChannelScanner {
public:
    explicit ChannelScanner(RadioManager& radio);

    // Called by SerialCommander
    void start(int16_t threshold = -110, uint8_t p1Count = 1, uint32_t dwellMs = CS_P2_DWELL_MS_DEFAULT);
    void stop();

    // Called from loop() — advances the state machine one step
    void update();

    bool      isRunning()   const { return _state != ScanState::IDLE &&
                                           _state != ScanState::COMPLETE; }
    ScanState getState()    const { return _state; }

    static float slotToFreq(uint8_t slot) {
        return CS_FREQ_START + slot * CS_FREQ_STEP;
    }

private:
    // ── State transitions ──
    void _beginP1();
    void _beginP1Slot();
    void _finishP1Slot();
    void _finishP1();

    void _beginP2();
    void _beginP2Slot();   // configure radio for current shortlist[_p2FreqIdx] + preset
    void _finishP2Slot();
    void _finishP2Freq();
    void _finishP2();

    // ── JSON emitters ──
    void _emitReady();
    void _emitP1Step(uint8_t slot, float freq, float rssi, bool onList);
    void _emitP1Complete(uint8_t sweep, uint8_t of);
    void _emitP2Step(uint8_t slot, float freq, const char* preset,
                     uint8_t hits, float rssi);
    void _emitP2FreqComplete(uint8_t slot, float freq);
    void _emitScanComplete();

    RadioManager& _radio;
    ScanState     _state;
    int16_t       _threshold;

    // Phase 1
    uint8_t  _p1Slot;
    uint32_t _p1DwellStart;
    uint8_t  _p1SweepCount;   // total Phase 1 sweeps requested
    uint8_t  _p1SweepsDone;   // sweeps completed so far

    // Shortlist (union of slots above threshold across all Phase 1 sweeps)
    uint8_t  _shortList[CS_SLOT_COUNT];
    uint8_t  _shortListCount;

    // Phase 2
    uint8_t  _p2FreqIdx;    // index into _shortList[]
    uint8_t  _p2PresetIdx;  // index into CS_PRESETS[]
    uint32_t _p2DwellStart;
    uint32_t _p2DwellMs;    // configurable dwell per preset
    uint8_t  _p2Hits;
    float    _p2BestRssi;
};
