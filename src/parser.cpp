#include "parser.h"
#include <cstring>

// standard CRC-16/CCITT, init 0xFFFF, poly 0x1021
// wrote this based on the wikipedia table method but unrolled manually
uint16_t crc16_ccitt(const uint8_t* buf, int len)
{
    uint16_t crc = 0xFFFF;
    for (int i = 0; i < len; i++) {
        crc ^= (uint16_t)buf[i] << 8;
        for (int b = 0; b < 8; b++) {
            if (crc & 0x8000)
                crc = (uint16_t)((crc << 1) ^ 0x1021);
            else
                crc = (uint16_t)(crc << 1);
        }
    }
    return crc;
}

bool parse_packet(const uint8_t* buf, int len, TelemetryPacket& out)
{
    memset(&out, 0, sizeof(out));

    if (len < MIN_PKT_LEN)
        return false;

    if (buf[OFF_SYNC0] != SYNC0 || buf[OFF_SYNC1] != SYNC1)
        return false;

    if ((int)buf[OFF_LEN] != len)
        return false;

    // check CRC over everything except the last 2 bytes
    uint16_t calc = crc16_ccitt(buf, len - 2);
    uint16_t recv = ((uint16_t)buf[len-2] << 8) | buf[len-1];
    if (calc != recv)
        return false;

    out.packet_type = buf[OFF_TYPE];
    out.sat_id    = ((uint16_t)buf[OFF_SAT_ID] << 8) | buf[OFF_SAT_ID+1];
    out.timestamp = ((uint32_t)buf[OFF_TIMESTAMP]   << 24)
                  | ((uint32_t)buf[OFF_TIMESTAMP+1] << 16)
                  | ((uint32_t)buf[OFF_TIMESTAMP+2] <<  8)
                  |  (uint32_t)buf[OFF_TIMESTAMP+3];

    if (out.packet_type == PKT_HK) {
        int o = OFF_HK_DATA;
        out.hk.battery_voltage = ((uint16_t)buf[o] << 8) | buf[o+1];
        out.hk.battery_temp    = (int8_t)buf[o+2];
        out.hk.msi_temperature = buf[o+3];
        out.hk.ssr_used        = ((uint32_t)buf[o+4] << 24)
                               | ((uint32_t)buf[o+5] << 16)
                               | ((uint32_t)buf[o+6] <<  8)
                               |  (uint32_t)buf[o+7];
    }

    return true;
}

const char* health_check(const TelemetryPacket& pkt)
{
    if (pkt.packet_type == PKT_PAYLOAD)
        return "INFO: Payload Data packet";

    if (pkt.packet_type != PKT_HK)
        return "INFO: Unknown packet type";

    // MSI temp is the most critical - check it first
    if (pkt.hk.msi_temperature > MSI_TEMP_RED)
        return "RED ALERT: MSI Temp High";

    if (pkt.hk.battery_voltage < BAT_LOW_MV)
        return "YELLOW ALERT: Low Voltage";

    return "GREEN: System Normal";
}