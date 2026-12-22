// ============================================================================
// PcC6.ino - Net Transfer en el menu de la MSXimus 60K y 138K (22/12/2026): la conexion virtual de las C6.
//
// El menu (tecla X, o F y "pc.") pregunta por el host "tsx.msximus": el DNS del UNAPI lo contesta con
// 127.0.0.1 y el TCP_OPEN a esa IP crea esta conexion en vez de un socket. Lo que se pide y lo que se
// contesta esta en PcWeb.cpp. En la S3 hace lo mismo TsxWeb.ino, que ademas lleva las cintas; por eso los
// nombres de las funciones son los mismos. El programa del PC es Net Transfer, de antxiko:
// https://github.com/antxiko/msx-net-transfer (aqui no hay codigo suyo; el protocolo, con su permiso).
// ============================================================================
#include "ESP32BOARDS.h"
#if defined(HAVE_PCWEB) && !defined(HAVE_TSXWEB)
#include <WiFi.h>
#include "PcWeb.h"

bool tsxWebDnsHook(const char* name) { return strcmp(name, "tsx.msximus") == 0; }
bool tsxWebIsMagic(IPAddress ip) { return ip == IPAddress(127, 0, 0, 1); }

class PcVirtualClient : public WiFiClient {
 public:
  PcVirtualClient() : _pc(NULL), _pos(0), _fin(0), _open(true), _answered(false), _no("") { for (int i = 0; i < 4; i++) if (!s_reg[i]) { s_reg[i] = this; break; } }
  ~PcVirtualClient() { stop(); }
  int connect(IPAddress ip, uint16_t port) override { return 1; }
  int connect(IPAddress ip, uint16_t port, int32_t t) override { return 1; }
  int connect(const char* h, uint16_t p) override { return 1; }
  int connect(const char* h, uint16_t p, int32_t t) override { return 1; }
  int fd() const override { return -1; }
  int availableForWrite() override { return 2048; }
  size_t write(uint8_t b) override { return write(&b, 1); }
  size_t write(const uint8_t* buf, size_t n) override {          // la peticion del menu
    if (!_open || _answered) return n;
    for (size_t i = 0; i < n && _req.length() < 700; i++) _req += (char)buf[i];
    if (_req.indexOf("\r\n\r\n") >= 0) { _answered = true; if (pcWebIsQuery(_req.c_str())) _pc = pcWebStart(_req.c_str()); if (!_pc) _no = "HTTP/1.0 503 Service Unavailable\r\nContent-Length: 0\r\nConnection: close\r\n\r\n"; }
    return n;
  }
  int available() override { if (_open && *_no) return strlen(_no); uint32_t a = _open && _pc ? pcWebAvail(_pc, _pos) : 0; return a > 32767 ? 32767 : (int)a; }
  int read() override { uint8_t b; return read(&b, 1) == 1 ? b : -1; }
  int read(uint8_t* buf, size_t n) override {
    if (_open && *_no) { size_t k = strlen(_no); if (k > n) k = n; memcpy(buf, _no, k); _no += k; return k; }
    return _open && _pc ? (int)pcWebRead(_pc, &_pos, buf, n) : 0;
  }
  int peek() override { return -1; }
  void flush() override {}
  uint8_t connected() override {                                  // 0 = entregado todo, el PC ha cortado o no era una busqueda "pc."
    if (!_open) return 0;
    if (!_answered || *_no || (_pc && pcWebOpen(_pc, _pos))) return 1;
    if (!_fin) _fin = millis();
    return 0;
  }
  bool finished() const { return _open && _fin && millis() - _fin > 3000; }
  void stop() override {
    if (!_open) return;
    _open = false; pcWebStop(_pc); _pc = NULL;
    for (int i = 0; i < 4; i++) if (s_reg[i] == this) s_reg[i] = NULL;
  }
  static PcVirtualClient* s_reg[4];
 private:
  String _req; PcJob* _pc; uint32_t _pos; unsigned long _fin; bool _open, _answered; const char* _no;     // _no: respuesta sin trabajo detras
};
PcVirtualClient* PcVirtualClient::s_reg[4] = {NULL, NULL, NULL, NULL};

WiFiClient* tsxWebNewClient() { return new PcVirtualClient(); }

void tsxWebPoll() {                                               // desde loop(): cierra las que el menu ha dejado entregadas y abiertas
  static unsigned long last = 0;
  if (millis() - last < 1000) return;
  last = millis();
  for (int i = 0; i < 4; i++) {
    PcVirtualClient* v = PcVirtualClient::s_reg[i];
    if (!v || !v->finished()) continue;
    for (int c = 0; c < 4; c++) if (ClientList[c] == v) { CloseTcpConnection(c + 1); btConnections[c] = CONN_CLOSED; break; }
  }
}
#endif
