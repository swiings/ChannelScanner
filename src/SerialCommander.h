#pragma once
// ================================================================
// SerialCommander.h — JSON-line serial command parser
// Reads newline-delimited JSON from USB CDC serial and drives
// ChannelScanner.  Non-blocking; call update() from loop().
// ================================================================
#include <Arduino.h>
#include "ChannelScanner.h"

class SerialCommander {
public:
    explicit SerialCommander(ChannelScanner& scanner);

    // Drain available Serial bytes; parse complete lines
    void update();

    // Send the firmware greeting (call once from setup)
    void sendGreeting();

private:
    void _processLine(const String& line);

    ChannelScanner& _scanner;
    String          _buf;
};
