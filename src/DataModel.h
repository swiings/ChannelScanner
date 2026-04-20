#pragma once
#include <Arduino.h>

// ================================================================
// HAXX Mesh Sniffer — Shared Data Model
// ================================================================

// ── Packet type (decoded from Meshtastic portnum) ────────────────
enum PacketType : uint8_t {
    PKT_UNKNOWN   = 0,
    PKT_ROUTING   = 1,
    PKT_POSITION  = 2,
    PKT_TELEMETRY = 3,
    PKT_TEXT      = 4,
    PKT_NODEINFO  = 5,
    PKT_WAYPOINT  = 6,
    PKT_OTHER     = 7,
    PKT_ENCRYPTED = 8   // valid Meshtastic frame, payload AES-encrypted
};

static const char* const PacketTypeNames[] = {
    "UNKNOWN", "ROUTING", "POSITION", "TELEMETRY", "TEXT", "NODEINFO", "WAYPOINT", "OTHER", "ENCRYPTED"
};

// ── Raw capture off the air ──────────────────────────────────────
// Passed from RadioManager callback → queue → PacketDecoder
struct RawCapture {
    uint8_t  data[256];
    uint8_t  length;
    float    frequency;     // MHz
    int16_t  rssi;          // dBm
    float    snr;           // dB
    uint8_t  spreadingFactor;
    float    bandwidth;     // kHz
};

// ── Fully-decoded (or attempted) packet record ───────────────────
struct PacketRecord {
    // ── Timing ──────────────────────────────────────────────────
    uint32_t timestamp;         // GPS epoch or millis()
    bool     gpsTimestamp;      // true = GPS epoch, false = millis()

    // ── Our position at capture (war-driving) ───────────────────
    float    rxLat;
    float    rxLon;
    int16_t  rxAlt;             // metres
    uint8_t  rxSatCount;
    bool     rxGpsLocked;
    float    rxSpeed;           // mph
    float    rxHeading;         // degrees

    // ── RF metadata ─────────────────────────────────────────────
    float    frequency;         // MHz
    int16_t  rssi;              // dBm
    float    snr;               // dB
    uint8_t  spreadingFactor;
    float    bandwidth;         // kHz
    uint8_t  payloadLength;

    // ── Meshtastic fields (valid when decoded == true) ───────────
    bool     decoded;
    uint8_t  packetType;        // PacketType enum
    uint32_t fromNode;
    uint32_t toNode;
    uint32_t packetId;
    uint8_t  hopLimit;
    uint8_t  hopStart;
    uint8_t  channelHash;       // from packet header byte 13
    uint8_t  portNum;           // raw Meshtastic PortNum value

    // ── Node-reported position (POSITION packets only) ───────────
    float    nodeReportedLat;
    float    nodeReportedLon;
    int16_t  nodeReportedAlt;

    // ── NodeInfo short name (NODEINFO packets only) ──────────────
    char     nodeShortName[5];   // 4 chars + null; empty string if not a NodeInfo
};

// ── Per-node rolling summary ─────────────────────────────────────
struct NodeRecord {
    uint32_t nodeId;
    char     shortName[5];      // from NodeInfo if decoded; else "!XXXX"
    uint32_t lastHeard;         // timestamp
    uint32_t firstHeard;        // timestamp
    int16_t  rssiLast;
    int16_t  rssiMin;
    int16_t  rssiMax;
    float    snrLast;
    float    snrMin;
    float    snrMax;
    uint32_t packetCount;
    uint8_t  lastHopLimit;
    uint8_t  lastPacketType;
    float    reportedLat;       // from POSITION packets
    float    reportedLon;
    bool     hasPosition;
    float    distanceMiles;     // calculated when GPS locked
    float    bearingDegrees;
};

// ── Session-wide aggregate statistics ────────────────────────────
struct SessionStats {
    uint32_t sessionStart;      // millis() at startup
    uint32_t totalPackets;
    float    packetsPerMin;     // 60-second rolling average
    uint8_t  uniqueNodes;
    float    airTimePercent;    // estimated channel occupancy
    uint32_t countByType[9];   // indexed by PacketType (0=UNKNOWN..8=ENCRYPTED)

    // Current radio config (mirrored from RadioManager)
    float    currentFreqMHz;
    uint8_t  currentSF;
    float    currentBW;
    uint8_t  currentSlot;       // 0, 9, or 255 = custom
    bool     scanMode;

    // Signal summary
    int16_t  bestRSSI;
    int16_t  worstRSSI;
    float    avgRSSI;
    float    bestSNR;
    float    worstSNR;
    float    avgSNR;
    float    snrSpread;         // bestSNR - worstSNR

    // RSSI histogram — buckets: ≥-80, -81..-90, -91..-100,
    //                            -101..-110, -111..-120, <-120
    uint32_t rssiHistogram[6];
};
