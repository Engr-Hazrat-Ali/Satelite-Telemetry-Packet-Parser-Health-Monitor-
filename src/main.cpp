#include <winsock2.h>
#include <iostream>
#include <iomanip>
#include "parser.h"

#pragma comment(lib, "ws2_32.lib")

#define PORT 5005
#define BUFLEN 1024

using namespace std;

int main()
{
    WSADATA wsa;
    if (WSAStartup(MAKEWORD(2,2), &wsa) != 0) {
        cerr << "WSAStartup failed: " << WSAGetLastError() << "\n";
        return 1;
    }

    SOCKET sock = socket(AF_INET, SOCK_DGRAM, 0);
    if (sock == INVALID_SOCKET) {
        cerr << "socket() failed: " << WSAGetLastError() << "\n";
        WSACleanup();
        return 1;
    }

    sockaddr_in srv{};
    srv.sin_family      = AF_INET;
    srv.sin_port        = htons(PORT);
    srv.sin_addr.s_addr = INADDR_ANY;

    if (bind(sock, (sockaddr*)&srv, sizeof(srv)) == SOCKET_ERROR) {
        cerr << "bind() failed: " << WSAGetLastError() << "\n";
        closesocket(sock);
        WSACleanup();
        return 1;
    }

    cout << "listening on UDP port " << PORT << "\n";

    uint8_t buf[BUFLEN];

    while (true) {
        sockaddr_in cli{};
        int cli_len = sizeof(cli);

        int n = recvfrom(sock, (char*)buf, BUFLEN, 0, (sockaddr*)&cli, &cli_len);
        if (n == SOCKET_ERROR) {
            cerr << "recvfrom error: " << WSAGetLastError() << "\n";
            continue;
        }
        if (n == 0) continue;

        cout << "\ngot " << n << " bytes: ";
        for (int i = 0; i < n; i++)
            cout << hex << uppercase << setw(2) << setfill('0') << (int)buf[i] << " ";
        cout << dec << "\n";

        TelemetryPacket pkt;
        if (parse_packet(buf, n, pkt)) {
            cout << "  sat_id    : " << pkt.sat_id << "\n";
            cout << "  timestamp : " << pkt.timestamp << " s\n";
            cout << "  voltage   : " << pkt.hk.battery_voltage << " mV\n";
            cout << "  bat temp  : " << (int)pkt.hk.battery_temp << " C\n";
            cout << "  msi temp  : " << (int)pkt.hk.msi_temperature << " C\n";
            cout << "  ssr used  : " << pkt.hk.ssr_used << " MB\n";
            cout << "  status    : " << health_check(pkt) << "\n";
        } else {
            cerr << "  [WARN] dropped - bad sync/len/crc\n";
        }
    }

    closesocket(sock);
    WSACleanup();
    return 0;
}