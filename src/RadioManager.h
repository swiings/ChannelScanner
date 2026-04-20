#pragma once
#include <Arduino.h>
#include <SPI.h>
#include <RadioLib.h>
#include "Config.h"
#include "DataModel.h"

// Callback fires from RadioManager::update() (task context, NOT ISR)
typedef void (*RadioCallback)(const RawCapture& capture);

class RadioManager {
public:
    RadioManager();

    // Call once from setup/task before using
    bool begin();

    // Call continuously from radio task to drain ISR flag → queue callback
    void update();

    void setCallback(RadioCallback cb);

    // Runtime reconfiguration (each also restarts RX)
    bool setFrequency(float freqMHz);
    bool setSpreadingFactor(uint8_t sf);
    bool setBandwidth(float bwKHz);
    bool configure(float freqMHz, uint8_t sf, float bwKHz);

    float   getFrequency()     const { return _frequency; }
    uint8_t getSF()            const { return _sf; }
    float   getBW()            const { return _bw; }
    bool    isInitialized()    const { return _initialized; }

    // ── ChannelScan extensions ───────────────────────────────────
    // Instantaneous RSSI while in Rx mode (no packet required).
    // Uses SX1262 GetRssiInst command — call after startReceive + dwell.
    float getRSSIInst();

    // Returns true if a packet arrived since last call; fills rssi_out
    // with the packet RSSI and restarts Rx.  Does NOT invoke the callback.
    bool readPacketRSSI(float& rssi_out);

    // ISR — set as RadioLib packet-received action; IRAM_ATTR required
    static void IRAM_ATTR onPacketISR();

private:
    bool restartRX();

    SPIClass       _spi;
    Module*        _module;
    SX1262*        _radio;
    RadioCallback  _callback;

    float   _frequency;
    uint8_t _sf;
    float   _bw;
    bool    _initialized;

    static volatile bool  _packetFlag;
    static RadioManager*  _instance;
};
