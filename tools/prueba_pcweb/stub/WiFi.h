#pragma once
#include "Arduino.h"
struct IPAddress { uint8_t b[4]; IPAddress() { memset(b, 0, 4); } IPAddress(uint8_t a, uint8_t c, uint8_t d, uint8_t e) { b[0] = a; b[1] = c; b[2] = d; b[3] = e; } uint8_t& operator[](int i) { return b[i]; } String toString() const { char t[20]; sprintf(t, "%d.%d.%d.%d", b[0], b[1], b[2], b[3]); return String(t); } };
struct WiFiT { IPAddress localIP() { return IPAddress(127, 0, 0, 9); } }; extern WiFiT WiFi;
struct WiFiClient { SOCKET s = INVALID_SOCKET; bool eof = false; std::string q;
  bool connect(IPAddress ip, uint16_t port, int tmo) { sockaddr_in a = {}; u_long nb = 1; fd_set w; timeval tv = {tmo / 1000, (tmo % 1000) * 1000}; s = socket(AF_INET, SOCK_STREAM, 0); ioctlsocket(s, FIONBIO, &nb); a.sin_family = AF_INET; a.sin_port = htons(port); memcpy(&a.sin_addr, ip.b, 4); ::connect(s, (sockaddr*)&a, sizeof a); FD_ZERO(&w); FD_SET(s, &w); return select(0, 0, &w, 0, &tv) == 1; }
  void setNoDelay(bool) {} size_t write(const uint8_t* p, size_t n) { return send(s, (const char*)p, (int)n, 0); }
  void pump() { char b[4096]; int n; if (s == INVALID_SOCKET || eof || q.size() > 20000) return; n = recv(s, b, sizeof b, 0); if (n > 0) q.append(b, n); else if (n == 0) eof = true; }
  int available() { pump(); return (int)q.size(); } bool connected() { pump(); return !eof; }
  int read(uint8_t* b, size_t n) { if (n > q.size()) n = q.size(); memcpy(b, q.data(), n); q.erase(0, n); return (int)n; }
  void stop() { if (s != INVALID_SOCKET) closesocket(s); s = INVALID_SOCKET; } };
