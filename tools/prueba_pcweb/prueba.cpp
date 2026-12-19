// PcWeb.cpp de la S3 en el PC, con un Arduino de mentira y el servidor de Net Transfer de verdad (el banco del companion lo arranca).
#define _CRT_SECURE_NO_WARNINGS
#include "../../PcWeb.cpp"
#pragma comment(lib, "ws2_32")
SerialT Serial; WiFiT WiFi; volatile long g_hilos = 0; int g_live;
static int mal, bien; static std::string R; static unsigned long ms;
#define CHECK(c, ...) do { if (c) bien++; else { mal++; printf("MAL %d: ", __LINE__); printf(__VA_ARGS__); puts(""); } } while (0)
static void pide(const char* type, const char* q, int item) {
  char r[300]; int n = sprintf(r, "GET /MSXnano.php?base=1BA0&type=%s&msx=&char=%s", type, q); if (item >= 0) n += sprintf(r + n, "&download=%d", item); strcpy(r + n, " HTTP/1.1\r\n\r\n");
  unsigned long t = millis(); CHECK(pcWebIsQuery(r), "consulta"); PcJob* j = pcWebStart(r); while (!j->done && millis() - t < 20000) Sleep(1); ms = millis() - t; CHECK(j->done, "no acaba"); R.assign(j->rsp, j->rsplen); R.append((char*)j->file, j->filelen); pcWebStop(j); }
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
  unsigned long t = millis(); while (g_hilos && millis() - t < 10000) Sleep(10); CHECK(!g_hilos && !pcBusy, "hilos vivos: %ld", g_hilos);
  printf("%s: %d bien, %d mal\n", mal ? "FALLO" : "TODO BIEN", bien, mal); return mal != 0; }
