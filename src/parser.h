#ifndef PARSER_H
#define PARSER_H

#include <cstdint>

// sync bytes per ICD rev 2.1
#define SYNC0  0x1A
#define SYNC1  0xCF

// packet type codes
#define PKT_HK       0x10
#define PKT_PAYLOAD  0x20

// alert thresholds (from ops team email 14-Mar)
#define MSI_TEMP_RED     40      // degrees C
#define BAT_LOW_MV    12000      // millivolts

// byte offsets inside the frame
#define OFF_SYNC0      0
#define OFF_SYNC1      1
#define OFF_LEN        2
#define OFF_TYPE       3
#define OFF_SAT_ID     4   // 2 bytes
#define OFF_TIMESTAMP  6   // 4 bytes
#define OFF_HK_DATA   10   // housekeeping starts here

#define MIN_PKT_LEN   18

// housekeeping telemetry fields
struct HKPayload {
    uint16_t battery_voltage;   // mV
    int8_t   battery_temp;      // signed, degrees C
    uint8_t  msi_temperature;
    uint32_t ssr_used;          // SSR used in MB
};

struct TelemetryPacket {
    uint8_t  packet_type;
    uint16_t sat_id;
    uint32_t timestamp;
    HKPayload hk;
};

uint16_t    crc16_ccitt(const uint8_t* buf, int len);
bool        parse_packet(const uint8_t* buf, int len, TelemetryPacket& out);
const char* health_check(const TelemetryPacket& pkt);

#endif