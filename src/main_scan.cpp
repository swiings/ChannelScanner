// ================================================================
// main_scan.cpp — HAXX Channel Scanner firmware entry point
// PlatformIO env: channelscan
//
// Minimal setup: radio only (no display, GPS, or SD).
// USB CDC serial at 115200 — same USB cable as Mesh Sniffer.
//
// Flash this to use ChannelScan PWA.
// Flash [env:heltec_wifi_lora_32_V3] to restore Mesh Sniffer / NodeMonitor.
// ================================================================
#ifdef CHANNELSCAN_BUILD

#include <Arduino.h>
#include "Config.h"
#include "RadioManager.h"
#include "ChannelScanner.h"
#include "SerialCommander.h"

static RadioManager    radio;
static ChannelScanner  scanner(radio);
static SerialCommander commander(scanner);

void setup() {
    Serial.begin(SERIAL_BAUD);
    delay(2500);    // USB CDC re-enumeration after reset

    // VEXT: enable power rail that feeds the radio module on Heltec V4
    pinMode(VEXT_PIN, OUTPUT);
    digitalWrite(VEXT_PIN, LOW);   // LOW = power on
    delay(50);

    // The ChannelScan firmware owns the radio — no callback needed
    // (ChannelScanner polls readPacketRSSI() directly)
    radio.setCallback(nullptr);

    if (!radio.begin()) {
        Serial.println(F("{\"type\":\"error\",\"msg\":\"radio init failed\"}"));
        // Halt — no recovery possible without the radio
        while (true) delay(1000);
    }

    commander.sendGreeting();
}

void loop() {
    commander.update();   // parse incoming JSON commands
    scanner.update();     // advance scan state machine
    // No delay — tight loop keeps Phase 1 dwell timing accurate
    yield();
}

#endif // CHANNELSCAN_BUILD
