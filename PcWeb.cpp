// ============================================================================
// PcWeb.cpp - "Mi PC" en el File-Hunter de la MSXimus Z (19/12/2026): las busquedas "pc." del menu
// (pc. = todo, pc.zanac, pc.ip15 = el PC es la x.x.x.15) las contesta esta S3 con la carpeta que
// comparte el programa Net Transfer del PC (github.com/antxiko/msx-net-transfer). Llegan por la
// conexion virtual de TsxWeb.ino ("tsx.msximus" = 127.0.0.1); el protocolo, en pcweb_core.h (el
// mismo fichero que el companion del ARM, que hace esto cuando la red va por cable).
//
// Un hilo aparte busca el PC (anuncio UDP 8089, cada segundo), pide la lista o el fichero y deja la
// respuesta hecha. El fichero se baja ENTERO a la PSRAM antes de contestar, para dar su CRC32: el
// menu lo compara con lo que ha quedado en la tarjeta. Tope: lo que quepa en la PSRAM (unos 7 MB).
// ============================================================================
#include <Arduino.h>
#include "ESP32BOARDS.h"
#ifdef HAVE_TSXWEB
#include <WiFi.h>
#include <WiFiUdp.h>
#include "pcweb_core.h"
#include "PcWeb.h"

static portMUX_TYPE pcMux = portMUX_INITIALIZER_UNLOCKED;
static volatile bool pcBusy = false;             // un hilo a la vez: la lista es comun
static pcw_list_t* pcList = NULL;                // en la PSRAM (~70 KB)
static bool pcListOk = false, pcListNone = false;
static unsigned long pcListMs = 0;
static char pcListQ[64] = "";
static IPAddress pcIp; static uint16_t pcPort = 0;   // el ultimo PC que se anuncio

static void pcFree(PcJob* j) { if (j) { free(j->rsp); free(j->file); delete j; } }

static bool pcDiscover() {                       // hasta 3,5 s; deja pcIp/pcPort
  WiFiUDP u; uint8_t b[64]; unsigned long t0 = millis(); bool hit = false;
  if (!u.begin(PCW_PORT_UDP)) { Serial.println("[pcweb] no puedo escuchar en el UDP 8089"); return false; }
  while (!hit && millis() - t0 < 3500) {
    int n = u.parsePacket();
    if (n > 0) {
      int r = u.read(b, sizeof b); uint16_t p;
      if (r > 0 && pcw_announce(b, r, &p)) { pcIp = u.remoteIP(); pcPort = p; hit = true; Serial.printf("[pcweb] Net Transfer en %s:%u\n", pcIp.toString().c_str(), p); }
    } else delay(20);
  }
  u.stop();
  return hit;
}

// GET: la lista (j->file NULL, e NULL) o un fichero. true = entero
static bool pcGet(PcJob* j, const pcw_ent_t* e, IPAddress ip, uint16_t port, uint32_t* crc) {
  WiFiClient c; pcw_http_t h; int code = 0; uint32_t got = 0; unsigned long idle = millis();
  char* req = (char*)malloc(3 * PCW_LINE + 80); uint8_t* b = (uint8_t*)malloc(2920); bool ok = false;
  if (req && b && c.connect(ip, port, 1500)) {
    uint32_t n = e ? pcw_getfile(pcList, e, req) : pcw_getlist(req);
    c.setNoDelay(true); c.write((const uint8_t*)req, n); pcw_httpinit(&h); *crc = 0xFFFFFFFFu; ok = true;
    while (ok && !j->abandoned) {
      int av = c.available();
      if (av <= 0) {
        if (!c.connected() && c.available() <= 0) { ok = code == 200 && !e && !h.haslen; break; }
        if (millis() - idle > 8000) { Serial.println("[pcweb] el PC dejo de mandar"); ok = false; break; }
        delay(1); continue;
      }
      int r = c.read(b, av > 2920 ? 2920 : av), i = 0;
      if (r <= 0) continue;
      idle = millis();
      while (i < r && !code) { int k = pcw_httpbyte(&h, (char)b[i++]); if (k < 0) { ok = false; break; } code = k; }
      if (!ok || !code) continue;
      if (code != 200) { ok = false; break; }
      if (e && !j->file) {                       // el tamano de ahora, no el de la lista: puede haber cambiado
        if (!h.haslen || !h.len || h.len > PCW_MAXFILE || !(j->file = (uint8_t*)ps_malloc(h.len))) { Serial.printf("[pcweb] no cabe: %u B\n", (unsigned)h.len); ok = false; break; }
      }
      uint32_t k = r - i; if (h.haslen && k > h.len - got) k = h.len - got;
      if (e) { memcpy(j->file + got, b + i, k); *crc = pcw_crc(*crc, b + i, k); } else pcw_feed(pcList, b + i, k);
      got += k;
      if (h.haslen && got >= h.len) break;
    }
    if (j->abandoned) ok = false;
  }
  c.stop(); free(req); free(b);
  if (e) j->filelen = ok ? got : 0;
  return ok;
}

static void pcWork(PcJob* j) {
  pcw_query_t q; uint32_t crc = 0; IPAddress ip; uint16_t port = PCW_PORT_HTTP; bool ok = false;
  pcw_query(j->q, &q);
  j->rsp = (char*)ps_malloc(PCW_RSPMAX); if (!j->rsp) return;
  if (j->type < 0) { j->rsplen = pcw_head(j->rsp, 404, 0); return; }
  if (!pcList) { pcList = (pcw_list_t*)ps_calloc(1, sizeof(pcw_list_t)); if (!pcList) return; }
  bool same = !strcmp(pcListQ, j->q);
  if (j->item < 0 && j->type != PCW_ROM && millis() - pcListMs < 60000 && (pcListNone || (pcListOk && same))) {
    if (pcListNone) { pcw_begin(pcList, ""); pcListOk = false; }      // dsk, cas y tsx van detras de rom: la misma lista
    j->rsplen = pcw_rsplist(pcList, j->type, j->rsp); return;
  }
  for (int i = 0; i < 2 && !ok && !j->abandoned; i++) {               // con el PC que ya se conoce; si no contesta, se busca otra vez
    if (q.iplast) { if (i) break; ip = WiFi.localIP(); ip[3] = q.iplast; }
    else {
      if (i || !pcPort) { if (!pcDiscover()) { pcPort = 0; break; } }
      ip = pcIp; port = pcPort;
    }
    if (j->item >= 0 && pcListOk && same) ok = true;                  // la lista que esta viendo el usuario
    else {
      pcListOk = false; pcw_begin(pcList, q.filter);
      if (pcGet(j, NULL, ip, port, &crc)) { pcw_end(pcList); ok = pcListOk = true; pcListNone = false; pcListMs = millis(); strlcpy(pcListQ, j->q, sizeof pcListQ); }
    }
    if (!ok) { Serial.printf("[pcweb] %s:%u no contesta\n", ip.toString().c_str(), port); continue; }
    if (j->item < 0) { Serial.printf("[pcweb] lista '%s': %u ficheros\n", q.filter, (unsigned)pcList->n); j->rsplen = pcw_rsplist(pcList, j->type, j->rsp); return; }
    const pcw_ent_t* e = pcw_item(pcList, j->type, j->item);
    unsigned long t0 = millis();
    ok = e && pcGet(j, e, ip, port, &crc);
    if (ok) {
      ((pcw_ent_t*)e)->size = j->filelen; j->rsplen = pcw_rspmeta(pcList, e, ~crc, j->rsp);
      Serial.printf("[pcweb] %s: %u B en %lu ms, crc %08x\n", pcList->pool + e->off, (unsigned)j->filelen, millis() - t0, (unsigned)~crc);
      return;
    }
    free(j->file); j->file = NULL; j->filelen = 0;
    break;                                                           // el PC contesta pero ese fichero no: no hay que buscarlo otra vez
  }
  if (j->item >= 0) { j->rsplen = pcw_head(j->rsp, 503, 0); return; }
  pcListOk = false; pcListNone = true; pcListMs = millis();
  j->rsplen = pcw_rspmsg(PCW_NOPC, j->rsp);
  Serial.println("[pcweb] no encuentro el PC");
}

static void pcTask(void* arg) {
  PcJob* j = (PcJob*)arg;
  while (true) {                                                      // el hilo anterior (abandonado) puede estar acabando
    bool mine = false; portENTER_CRITICAL(&pcMux); if (!pcBusy) pcBusy = mine = true; portEXIT_CRITICAL(&pcMux);
    if (mine) break;
    delay(10);
  }
  if (!j->abandoned) pcWork(j);
  bool gone; portENTER_CRITICAL(&pcMux); pcBusy = false; gone = j->abandoned; if (!gone) j->done = true; portEXIT_CRITICAL(&pcMux);
  if (gone) pcFree(j);
  vTaskDelete(NULL);
}

// ---- para TsxWeb.ino ----
bool pcWebIsQuery(const char* req) { char q[64]; pcw_query_t pq; pcw_reqquery(req, q, sizeof q); pcw_query(q, &pq); return pq.pc; }
PcJob* pcWebStart(const char* req) {
  PcJob* j = new PcJob(); if (!j) return NULL;
  j->done = j->abandoned = false; j->rsp = NULL; j->file = NULL; j->rsplen = j->filelen = 0;
  pcw_reqquery(req, j->q, sizeof j->q); j->type = pcw_reqtype(req); j->item = pcw_reqitem(req);
  if (xTaskCreatePinnedToCore(pcTask, "pcweb", 16384, j, 1, NULL, 1) != pdPASS) { pcFree(j); return NULL; }
  return j;
}
void pcWebStop(PcJob* j) { bool d; if (!j) return; portENTER_CRITICAL(&pcMux); d = j->done; j->abandoned = true; portEXIT_CRITICAL(&pcMux); if (d) pcFree(j); }
#endif   // HAVE_TSXWEB
