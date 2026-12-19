#pragma once
#include "WiFi.h"
struct WiFiUDP { SOCKET s; sockaddr_in f; char b[512]; int n = 0;
  bool begin(int port) { sockaddr_in a = {}; u_long nb = 1; s = socket(AF_INET, SOCK_DGRAM, 0); ioctlsocket(s, FIONBIO, &nb); a.sin_family = AF_INET; a.sin_port = htons(port); a.sin_addr.s_addr = htonl(INADDR_LOOPBACK); return bind(s, (sockaddr*)&a, sizeof a) == 0; }
  int parsePacket() { int l = sizeof f; n = recvfrom(s, b, sizeof b, 0, (sockaddr*)&f, &l); return n > 0 ? n : 0; } int read(uint8_t* d, size_t k) { if ((int)k > n) k = n; memcpy(d, b, k); return (int)k; }
  IPAddress remoteIP() { IPAddress i; memcpy(i.b, &f.sin_addr, 4); return i; } void stop() { closesocket(s); } };
