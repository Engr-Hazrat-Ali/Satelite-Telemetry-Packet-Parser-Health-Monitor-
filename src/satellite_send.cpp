#include <winsock2.h>
#include <iostream>
#include <iomanip>
#include <windows.h>
#include "parser.h"

#pragma comment(lib, "ws2_32.lib")

#define PORT 5005

using namespace std;

// builds a 20-byte HK frame and sends it
// voltage in mV, temps in C, ssr in MB
static void send_hk(SOCKET sock, sockaddr_in& dst,
                    uint16_t voltage, int8_t bat_temp, uint8_t msi_temp,
                    uint32_t ssr_mb, const char* tag)
{
    uint8_t pkt[20];
    memset(pkt, 0, sizeof(pkt));

    pkt[0] = SYNC0;
    pkt[1] = SYNC1;
    pkt[2] = 0x14;           // total length = 20
    pkt[3] = PKT_HK;
    pkt[4] = 0x00;
    pkt[5] = 0x01;           // sat id = 1
    // timestamp (hardcoded for test)
    pkt[6] = 0x65;
    pkt[7] = 0x5A;
    pkt[8] = 0xB3;
    pkt[9] = 0x00;

    // HK fields - big endian
    pkt[10] = (voltage >> 8) & 0xFF;
    pkt[11] =  voltage & 0xFF;
    pkt[12] = (uint8_t)bat_temp;
    pkt[13] = msi_temp;
    pkt[14] = (ssr_mb >> 24) & 0xFF;
    pkt[15] = (ssr_mb >> 16) & 0xFF;
    pkt[16] = (ssr_mb >>  8) & 0xFF;
    pkt[17] =  ssr_mb & 0xFF;

    uint16_t crc = crc16_ccitt(pkt, 18);
    pkt[18] = (crc >> 8) & 0xFF;
    pkt[19] =  crc & 0xFF;

    sendto(sock, (char*)pkt, sizeof(pkt), 0, (sockaddr*)&dst, sizeof(dst));

    // dump what we sent
    cout << "[" << tag << "] ";
    for (int i = 0; i < 20; i++)
        cout << hex << uppercase << setw(2) << setfill('0') << (int)pkt[i] << " ";
    cout << dec << "\n";
}

int main()
{
    WSADATA wsa;
    WSAStartup(MAKEWORD(2,2), &wsa);

    SOCKET sock = socket(AF_INET, SOCK_DGRAM, 0);

    sockaddr_in dst{};
    dst.sin_family      = AF_INET;
    dst.sin_port        = htons(PORT);
    dst.sin_addr.s_addr = inet_addr("127.0.0.1");

    // test sequence: green -> yellow -> red
    send_hk(sock, dst, 13000, 25, 35, 100,  "GREEN ");
    Sleep(500);
    send_hk(sock, dst, 11500, 25, 35, 200,  "YELLOW");
    Sleep(500);
    send_hk(sock, dst, 13000, 30, 42, 300,  "RED   ");

    closesocket(sock);
    WSACleanup();
    return 0;
}