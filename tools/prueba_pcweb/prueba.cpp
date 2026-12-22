// PcWeb.cpp de la S3 (o de las C6, sin PSRAM: /DPCWEB_STREAM) en el PC, con un Arduino de mentira y el servidor de Net Transfer de verdad (el banco del companion lo arranca).
#define _CRT_SECURE_NO_WARNINGS
#define PC_CRCMS g_crcms
int g_crcms = 12000;
#include "../../PcWeb.cpp"
#pragma comment(lib, "ws2_32")
SerialT Serial; WiFiT WiFi; volatile long g_hilos = 0; int g_live;
static int mal, bien; static std::string R; static unsigned long ms;
#define CHECK(c, ...) do { if (c) bien++; else { mal++; printf("MAL %d: ", __LINE__); printf(__VA_ARGS__); puts(""); } } while (0)
static uint32_t corta = ~0u;   // lee como el menu: trozos de 512, hasta que pcWebOpen dice que no hay mas
static void lee(PcJob* j) { uint32_t pos = 0; uint8_t b[512]; unsigned long t = millis(); R.clear(); while (pcWebOpen(j, pos) && pos < corta && millis() - t < 20000) { uint32_t a = pcWebAvail(j, pos), k = a ? pcWebRead(j, &pos, b, a > sizeof b ? sizeof b : a) : 0; CHECK(!a || k, "avail %u y no da nada", a); if (k) R.append((char*)b, k); else Sleep(1); } }
static void pide(const char* type, const char* q, int item) {
  char r[300]; int n = sprintf(r, "GET /MSXnano.php?base=1BA0&type=%s&msx=&char=%s", type, q); if (item >= 0) n += sprintf(r + n, "&download=%d", item); strcpy(r + n, " HTTP/1.1\r\n\r\n");
  unsigned long t = millis(); CHECK(pcWebIsQuery(r), "consulta"); PcJob* j = pcWebStart(r); while (!j->done && millis() - t < 20000) Sleep(1); ms = millis() - t; CHECK(j->done, "no acaba"); lee(j); pcWebStop(j); }
static std::string cuerpo() { size_t p = R.find("\r\n\r\n"); return p == std::string::npos ? "" : R.substr(p + 4); }
static int n_lista() { std::string b = cuerpo(); int n = 0; while (b.size() >= 4 && memcmp(b.data() + n * 7, "\0\0\0\0", 4)) n++; return n; }
static void baja(const char* type, const char* q, int item, const char* path, const char* name) {
  pide(type, q, item); FILE* f = fopen(path, "rb"); std::string d; char b[4096]; size_t k; CHECK(f, "abrir %s", path); if (!f) return; while ((k = fread(b, 1, sizeof b, f)) > 0) d.append(b, k); fclose(f);
  std::string c = cuerpo(); size_t l = c.find('\n'); std::string m = c.substr(0, l); CHECK(c.substr(l + 1) == d, "contenido %s", path); CHECK(m.find(name) != std::string::npos && m.find(name) + strlen(name) == m.size(), "meta %s", m.c_str());
  char x[40]; sprintf(x, "crc:%08x,", ~pcw_crc(~0u, (const uint8_t*)d.data(), (uint32_t)d.size())); CHECK(m.find(x) != std::string::npos, "crc %s", m.c_str()); printf("   %s %u B en %lu ms\n", name, (unsigned)d.size(), ms); }
int main(int, char** v) {
  WSADATA w; WSAStartup(0x202, &w);
  if (!strcmp(v[2], "sin")) { pide("rom", "pc.", -1); CHECK(n_lista() == 1 && cuerpo().find("PC no encontrado") != std::string::npos && ms < 9000, "aviso %lu", ms); printf("   aviso en %lu ms\n", ms); pide("dsk", "pc.", -1); CHECK(n_lista() == 0 && ms < 100, "dsk"); pide("rom", "pc.", 0); CHECK(R.compare(9, 3, "503") == 0, "503"); }
  else {
    std::string d = v[1]; pide("rom", "pc.", -1); CHECK(n_lista() == 112, "112: %d", n_lista()); printf("   lista en %lu ms\n", ms); pide("rom", "pc.zanac", -1); CHECK(n_lista() == 2 && ms < 1500, "zanac");
    baja("rom", "pc.zanac", 0, (d + "/ZANAC-EX.MX2").c_str(), "ZANAC-EX.MX2.rom"); pide("rom", "pc.zz", -1); pide("dsk", "pc.zz", -1); CHECK(n_lista() == 1 && ms < 100, "dsk"); baja("dsk", "pc.zz", 0, (d + "/zz disco.dsk").c_str(), "zz disco.dsk"); baja("tsx", "pc.zz", 0, (d + "/zz cinta.tsx").c_str(), "zz cinta.tsx");
    pide("rom", "pc.ip1+grande", -1); CHECK(n_lista() == 1, "ip1"); baja("rom", "pc.ip1+grande", 0, (d + "/grande8M.rom").c_str(), "grande8M.rom"); pide("rom", "pc.zanac", 1); CHECK(R.compare(9, 3, "200") == 0, "otra lista"); pide("rom", "pc.zanac", 9); CHECK(R.compare(9, 3, "503") == 0, "no existe");
    pcIp = IPAddress(127, 0, 0, 1); pcPort = 9; pide("rom", "pc.zanac", -1); CHECK(n_lista() == 2 && ms < 8000, "PC cambiado de sitio: %lu ms", ms); printf("   PC que ha cambiado, encontrado en %lu ms\n", ms);
    for (int i = 0; i < 40; i++) { PcJob* j = pcWebStart("GET /x?type=rom&char=pc.ip1+grande&download=0 HTTP/1.1\r\n\r\n"); Sleep(i * 3 % 50); pcWebStop(j); } pide("rom", "pc.zanac", -1); CHECK(n_lista() == 2, "tras 40 abortos"); }
#ifdef PCWEB_STREAM
  if (!strcmp(v[2], "con")) { extern int g_crcms; std::string d = v[1]; PcJob* j = pcWebStart("GET /x?type=rom&char=pc.ip1+grande&download=0 HTTP/1.1\r\n\r\n"); while (!j->done) Sleep(1); CHECK(j->net && !j->file, "va por la red"); corta = 100000; lee(j); CHECK(R.size() >= 100000 && R.size() < 101000, "a medias"); pcWebStop(j); corta = ~0u; pide("rom", "pc.zanac", -1); CHECK(n_lista() == 2, "tras dejarlo a medias");
    g_crcms = -1; pide("rom", "pc.ip1+grande", -1); pide("rom", "pc.ip1+grande", 0); std::string c = cuerpo(); size_t l = c.find('\n'); CHECK(c.compare(0, l, "size:8388608,load:R,name:grande8M.rom") == 0, "sin crc: %s", c.substr(0, l).c_str()); CHECK(c.size() - l - 1 == 8388608, "entero sin crc: %u", (unsigned)(c.size() - l - 1)); g_crcms = 12000; }
  if (!strcmp(v[2], "lento")) {   // la placa: 80 KB/s, y una parada de 15 s con el fichero a medias; el PC no puede cortar
    PcJob* j = pcWebStart("GET /x?type=rom&char=pc.ip1+grande&download=0 HTTP/1.1\r\n\r\n"); while (!j->done) Sleep(1);
    CHECK(j->net != NULL, "sin conexion"); std::string x; uint8_t b[2048]; uint32_t pos = 0; unsigned long t = millis(), quieto = t; bool parado = false; printf("   pcw_http_t %u B, pcw_query_t %u B, pcw_list_t %u B, rsp %u B\n", (unsigned)sizeof(pcw_http_t), (unsigned)sizeof(pcw_query_t), (unsigned)sizeof(pcw_list_t), (unsigned)PCW_RSPMAX);
    while (pcWebOpen(j, pos) && millis() - quieto < 10000) {
      uint32_t a = pcWebAvail(j, pos), k = a ? pcWebRead(j, &pos, b, a > sizeof b ? sizeof b : a) : 0;
      if (k) { x.append((char*)b, k); quieto = millis(); } else Sleep(1);
      if (!parado && pos > 100000) { Sleep(15000); parado = true; quieto = millis(); }
      if (millis() - t < 40000) Sleep(k / 80);       // 40 s despacio y el resto a tope
    }
    printf("   lector lento: %u B en %lu s\n", (unsigned)x.size(), (millis() - t) / 1000);
    size_t l = x.find("size:"), n = x.find('\n', l), q = x.find("crc:", l); CHECK(l != std::string::npos && q < n, "meta");
    CHECK(x.size() - n - 1 == 8388608, "entero: %u", (unsigned)(x.size() - n - 1)); CHECK((uint32_t)strtoul(x.c_str() + q + 4, 0, 16) == (uint32_t)~pcw_crc(~0u, (const uint8_t*)x.data() + n + 1, x.size() - n - 1), "crc"); pcWebStop(j);
  }
#endif
  unsigned long t = millis(); while (g_hilos && millis() - t < 10000) Sleep(10); CHECK(!g_hilos && !pcBusy, "hilos vivos: %ld", g_hilos);
  printf("%s: %d bien, %d mal\n", mal ? "FALLO" : "TODO BIEN", bien, mal); return mal != 0; }
