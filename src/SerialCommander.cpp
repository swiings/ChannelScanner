// ================================================================
// SerialCommander.cpp — JSON-line serial command parser
// ================================================================
#include "SerialCommander.h"

SerialCommander::SerialCommander(ChannelScanner& scanner)
    : _scanner(scanner)
{}

void SerialCommander::sendGreeting() {
    // {"type":"ready","hw":"HAXX Heltec V4","fw":"chanscan-1.0"}
    Serial.println(F("{\"type\":\"ready\",\"hw\":\"HAXX Heltec V4\",\"fw\":\"chanscan-1.0\"}"));
}

void SerialCommander::update() {
    while (Serial.available()) {
        char c = (char)Serial.read();
        if (c == '\n') {
            _buf.trim();
            if (_buf.length() > 0) _processLine(_buf);
            _buf = "";
        } else if (c != '\r') {
            // Guard against runaway input
            if (_buf.length() < 256) _buf += c;
        }
    }
}

// ── Command parsing ──────────────────────────────────────────────
// Minimal hand-rolled JSON parsing — no library dependency.
// Expected commands:
//   {"cmd":"start"}
//   {"cmd":"start","threshold":-110}
//   {"cmd":"stop"}
//   {"cmd":"status"}

void SerialCommander::_processLine(const String& line) {
    if (line.indexOf(F("\"start\"")) >= 0) {
        int16_t  threshold = -110;
        uint8_t  p1Count   = 1;
        uint32_t dwellMs   = 5000;

        int tIdx = line.indexOf(F("\"threshold\""));
        if (tIdx >= 0) {
            int colon = line.indexOf(':', tIdx);
            if (colon >= 0) {
                threshold = (int16_t)line.substring(colon + 1).toInt();
                if (threshold > -50)  threshold = -50;
                if (threshold < -130) threshold = -130;
            }
        }

        int p1Idx = line.indexOf(F("\"p1Count\""));
        if (p1Idx >= 0) {
            int colon = line.indexOf(':', p1Idx);
            if (colon >= 0) {
                int v = line.substring(colon + 1).toInt();
                if (v >= 1 && v <= 20) p1Count = (uint8_t)v;
            }
        }

        int dIdx = line.indexOf(F("\"dwell\""));
        if (dIdx >= 0) {
            int colon = line.indexOf(':', dIdx);
            if (colon >= 0) {
                long v = line.substring(colon + 1).toInt();
                if (v >= 100 && v <= 600000L) dwellMs = (uint32_t)v;
            }
        }

        _scanner.start(threshold, p1Count, dwellMs);

    } else if (line.indexOf(F("\"stop\"")) >= 0) {
        _scanner.stop();

    } else if (line.indexOf(F("\"status\"")) >= 0) {
        const char* stateStr = "idle";
        switch (_scanner.getState()) {
            case ScanState::P1_SWEEP: stateStr = "p1_sweep"; break;
            case ScanState::P2_DWELL: stateStr = "p2_dwell"; break;
            case ScanState::COMPLETE: stateStr = "complete";  break;
            case ScanState::STOPPING: stateStr = "stopping";  break;
            default: break;
        }
        Serial.print(F("{\"type\":\"status\",\"state\":\""));
        Serial.print(stateStr);
        Serial.println(F("\"}"));

    } else if (line.indexOf(F("\"ping\"")) >= 0) {
        Serial.println(F("{\"type\":\"pong\"}"));
    }
}
