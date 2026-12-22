/* pcweb_core.h - "Mi PC" en el File-Hunter del menu (19/12/2026): lo que no depende de la red.
 *
 * El menu busca "pc." (todo) o "pc.texto" y las cuatro consultas (rom, dsk, cas, tsx) van al host magico "tsx.msximus", como el
 * catalogo de cintas. Quien contesta (la ESP32-S3, PcWeb.ino; con cable, el companion, esp_pc.c) pide la lista al programa Net
 * Transfer del PC (https://github.com/antxiko/msx-net-transfer: servidor HTTP/1.0 en el 8088, GET /_list = "nombre TAB tamano LF",
 * anuncio por UDP 8089 cada segundo: "NT!" + puerto LE + longitud + nombre) y la sirve con el formato del File-Hunter.
 * Es una implementacion propia de ese protocolo: no lleva codigo de Net Transfer.
 *
 * El MISMO fichero en los dos repos: ESP32-for-FPGA y MSXimus_zynq (fpga/zynq/arm/companion). C99 y C++; quien lo incluye pone
 * PCW_POOL (bytes para los nombres) y una variable pcw_list_t. */
#ifndef PCWEB_CORE_H
#define PCWEB_CORE_H
#include <stdint.h>
#include <stddef.h>

#define PCW_PORT_HTTP   8088
#define PCW_PORT_UDP    8089
#define PCW_MAXTYPE     112                     /* por tipo: FH_MAXENT del menu */
#define PCW_MAXENT      (4 * PCW_MAXTYPE)
#define PCW_LINE        400                     /* linea de /_list: nombre UTF-8 (255 B en Windows/Linux) + TAB + tamano */
#define PCW_NAMELIST    73                      /* nombre en la lista, como el API de File-Hunter */
#define PCW_NAMEMETA    190                     /* nombre en la meta (FH_MAXNAME del menu = 195) */
#define PCW_FHBASE      0x1BA0u
#define PCW_RSPMAX      (200 + PCW_MAXTYPE * (7 + PCW_NAMELIST + 1) + 4)
#define PCW_MAXFILE     (16u * 1024u * 1024u)
#ifndef PCW_POOL
#define PCW_POOL        65536
#endif

enum { PCW_ROM = 0, PCW_DSK, PCW_CAS, PCW_TSX, PCW_OTRO = 255 };

typedef struct {
    uint32_t off, size;                         /* nombre (UTF-8, tal cual) en pool */
    uint8_t  type, addext;                      /* addext: .mx1/.mx2 -> al guardarlo, ".rom" detras; .di1/.di2 -> ".dsk" */
} pcw_ent_t;

typedef struct {
    uint32_t  n, cnt[4], poolused, linelen;
    uint8_t   lineover;
    char      filter[40];                       /* minusculas, sin acentos */
    pcw_ent_t e[PCW_MAXENT];
    char      line[PCW_LINE + 1];
    char      pool[PCW_POOL];
} pcw_list_t;

typedef struct { uint8_t pc, iplast; char filter[40]; } pcw_query_t;

/* ---- texto ---- */
static uint32_t pcw_len(const char *s) { uint32_t n = 0; while (s[n]) n++; return n; }
static char pcw_low(char c) { return (c >= 'A' && c <= 'Z') ? (char)(c + 32) : c; }

static uint32_t pcw_fold(const char *in, char *out, uint32_t cap)  /* UTF-8 -> ASCII del MSX y sin caracteres que el menu no puede guardar */
{
    static const char tbl[] = "AAAAAAACEEEEIIIIDNOOOOOxOUUUUYTsaaaaaaaceeeeiiiidnooooo/ouuuuyty";
    const uint8_t *p = (const uint8_t *)in;
    uint32_t o = 0;
    while (*p && o + 1u < cap) {
        uint32_t cp, n, i;
        char c;
        if (*p < 0x80u) { cp = *p; n = 1; }
        else if ((*p & 0xE0u) == 0xC0u) { cp = *p & 0x1Fu; n = 2; }
        else if ((*p & 0xF0u) == 0xE0u) { cp = *p & 0x0Fu; n = 3; }
        else { cp = *p & 0x07u; n = 4; }
        for (i = 1; i < n; i++) { if ((p[i] & 0xC0u) != 0x80u) { n = i; break; } cp = (cp << 6) | (p[i] & 0x3Fu); }
        p += n;
        if (cp >= 0x300u && cp <= 0x36Fu) continue;                /* acento suelto (nombres descompuestos del Mac) */
        c = cp < 0x80u ? (char)cp : (cp >= 0xC0u && cp <= 0xFFu) ? tbl[cp - 0xC0u] : '_';
        if (c < ' ' || c == '/' || c == '\\' || c == ':' || c == '*' || c == '?' || c == '"' || c == '<' || c == '>' || c == '|' || c == 127) c = '_';
        out[o++] = c;
    }
    out[o] = 0;
    return o;
}

static int pcw_has(const char *hay, const char *needle)            /* needle ya en minusculas */
{
    uint32_t n = pcw_len(needle), i;
    if (!n) return 1;
    for (; *hay; hay++) { for (i = 0; i < n && pcw_low(hay[i]) == needle[i]; i++) { } if (i == n) return 1; }
    return 0;
}

static int pcw_hex(char c) { c = pcw_low(c); return (c >= '0' && c <= '9') ? c - '0' : (c >= 'a' && c <= 'f') ? c - 'a' + 10 : -1; }

/* busqueda del menu, ya descodificada: "pc.", "pc.texto", "pc.ip15" y "pc.ip15 texto" (ip15 = el PC es la x.x.x.15 de esta red) */
static void pcw_query(const char *q, pcw_query_t *r)
{
    uint32_t v = 0, d = 0, i, o = 0;
    r->pc = 0; r->iplast = 0; r->filter[0] = 0;
    if (pcw_low(q[0]) != 'p' || pcw_low(q[1]) != 'c' || q[2] != '.') return;
    r->pc = 1; q += 3;
    if (pcw_low(q[0]) == 'i' && pcw_low(q[1]) == 'p' && q[2] >= '0' && q[2] <= '9') {
        for (i = 2; q[i] >= '0' && q[i] <= '9' && d < 4u; i++, d++) v = v * 10u + (uint32_t)(q[i] - '0');
        if (v >= 1u && v <= 254u && (q[i] == 0 || q[i] == ' ')) { r->iplast = (uint8_t)v; q += i; }
    }
    while (*q == ' ') q++;
    while (*q && o < sizeof r->filter - 1u) r->filter[o++] = pcw_low(*q++);
    while (o && r->filter[o - 1u] == ' ') o--;
    r->filter[o] = 0;
}

/* "...char=<q>&..." de la peticion del menu */
static void pcw_reqquery(const char *req, char *out, uint32_t cap)
{
    const char *p = req;
    uint32_t o = 0;
    for (; *p; p++) if (p[0] == 'c' && p[1] == 'h' && p[2] == 'a' && p[3] == 'r' && p[4] == '=') break;
    if (*p) for (p += 5; *p && *p != '&' && *p != ' ' && *p != '\r' && *p != '\n' && o + 1u < cap; ) {
        char c = *p++;
        if (c == '+') c = ' ';
        else if (c == '%' && pcw_hex(p[0]) >= 0 && pcw_hex(p[1]) >= 0) { c = (char)(pcw_hex(p[0]) * 16 + pcw_hex(p[1])); p += 2; }
        out[o++] = c;
    }
    out[o] = 0;
}
static int pcw_reqtype(const char *req)
{
    const char *p = req;
    for (; *p; p++) if (p[0] == 't' && p[1] == 'y' && p[2] == 'p' && p[3] == 'e' && p[4] == '=') {
        switch (p[5]) { case 'r': return PCW_ROM; case 'd': return PCW_DSK; case 'c': return PCW_CAS; case 't': return PCW_TSX; default: return -1; }
    }
    return -1;
}
static int pcw_reqitem(const char *req)                            /* download=N, o -1 = lista */
{
    static const char k[] = "&download=";
    uint32_t i;
    for (; *req; req++) {
        for (i = 0; k[i] && req[i] == k[i]; i++) { }
        if (!k[i]) { int v = 0, d = 0; for (req += i; *req >= '0' && *req <= '9' && d < 4; req++, d++) v = v * 10 + (*req - '0'); return d ? v : -1; }
    }
    return -1;
}

/* ---- la lista del PC ---- */
static uint8_t pcw_type(const char *nm, uint8_t *addext)
{
    static const struct { char x[4]; uint8_t t, add; } T[] = {
        {"rom", PCW_ROM, 0}, {"mx1", PCW_ROM, 1}, {"mx2", PCW_ROM, 1}, {"dsk", PCW_DSK, 0}, {"di1", PCW_DSK, 1}, {"di2", PCW_DSK, 1},
        {"cas", PCW_CAS, 0}, {"tsx", PCW_TSX, 0} };
    uint32_t n = pcw_len(nm), i;
    *addext = 0;
    if (n < 5u || nm[n - 4u] != '.') return PCW_OTRO;
    for (i = 0; i < sizeof T / sizeof T[0]; i++)
        if (pcw_low(nm[n - 3u]) == T[i].x[0] && pcw_low(nm[n - 2u]) == T[i].x[1] && pcw_low(nm[n - 1u]) == T[i].x[2]) { *addext = T[i].add; return T[i].t; }
    return PCW_OTRO;
}

static void pcw_begin(pcw_list_t *l, const char *filter)
{
    uint32_t i;
    l->n = 0; l->poolused = 0; l->linelen = 0; l->lineover = 0;
    for (i = 0; i < 4u; i++) l->cnt[i] = 0;
    for (i = 0; filter[i] && i < sizeof l->filter - 1u; i++) l->filter[i] = filter[i];
    l->filter[i] = 0;
}

static void pcw_endline(pcw_list_t *l)
{
    char fold[PCW_LINE + 1];
    uint32_t i, sz = 0, nl, d = 0;
    uint8_t t, add;
    l->line[l->linelen] = 0;
    i = l->linelen; l->linelen = 0;
    if (l->lineover) { l->lineover = 0; return; }
    while (i && l->line[i - 1u] != '\t') i--;                      /* el ultimo TAB */
    if (i < 2u) return;
    nl = i - 1u; l->line[nl] = 0;
    for (; l->line[i] >= '0' && l->line[i] <= '9' && d < 10u; i++, d++) { if (sz > PCW_MAXFILE) break; sz = sz * 10u + (uint32_t)(l->line[i] - '0'); }
    if (!d || sz == 0u || sz > PCW_MAXFILE) return;
    t = pcw_type(l->line, &add);
    if (t == PCW_OTRO || l->cnt[t] >= PCW_MAXTYPE || l->n >= PCW_MAXENT || l->poolused + nl + 1u > PCW_POOL) return;
    pcw_fold(l->line, fold, sizeof fold);
    if (!pcw_has(fold, l->filter)) return;
    l->e[l->n].off = l->poolused; l->e[l->n].size = sz; l->e[l->n].type = t; l->e[l->n].addext = add;
    for (i = 0; i <= nl; i++) l->pool[l->poolused++] = l->line[i];
    l->cnt[t]++; l->n++;
}
static void pcw_feed(pcw_list_t *l, const uint8_t *p, uint32_t n)
{
    while (n--) {
        char c = (char)*p++;
        if (c == '\n') pcw_endline(l);
        else if (c == '\r') continue;
        else if (l->linelen < PCW_LINE) l->line[l->linelen++] = c;
        else l->lineover = 1;
    }
}
static void pcw_end(pcw_list_t *l) { if (l->linelen) pcw_endline(l); }

static const pcw_ent_t *pcw_item(const pcw_list_t *l, int type, int item)
{
    uint32_t i;
    for (i = 0; i < l->n; i++) if (l->e[i].type == type && item-- == 0) return &l->e[i];
    return 0;
}

/* ---- respuestas con el formato del File-Hunter ---- */
static uint32_t pcw_put(char *d, const char *s) { uint32_t n = 0; while (*s) d[n++] = *s++; return n; }
static uint32_t pcw_dec(char *d, uint32_t v) { char t[12]; uint32_t n = 0, i; do { t[n++] = (char)('0' + v % 10u); v /= 10u; } while (v); for (i = 0; i < n; i++) d[i] = t[n - 1u - i]; return n; }

static uint32_t pcw_head(char *d, uint32_t code, uint32_t len)     /* el menu solo mira "2xx" y CRLFCRLF */
{
    uint32_t n = pcw_put(d, "HTTP/1.1 ");
    n += pcw_dec(d + n, code); n += pcw_put(d + n, code == 200u ? " OK" : " Error");
    n += pcw_put(d + n, "\r\nContent-Type: application/octet-stream\r\nContent-Length: "); n += pcw_dec(d + n, len);
    return n + pcw_put(d + n, "\r\nConnection: close\r\n\r\n");
}

static uint32_t pcw_rec(char *d, uint32_t ptr, uint32_t size)
{
    uint32_t kb = (size + 1023u) / 1024u;
    d[0] = (char)ptr; d[1] = (char)(ptr >> 8); d[2] = (char)(ptr >> 16); d[3] = (char)(ptr >> 24); d[4] = (char)kb; d[5] = (char)(kb >> 8); d[6] = 'R';
    return 7;
}

static uint32_t pcw_rsplist(const pcw_list_t *l, int type, char *d)      /* d: PCW_RSPMAX */
{
    char nm[PCW_NAMELIST + 1];
    uint32_t i, body = 4, n, ptr = PCW_FHBASE;
    for (i = 0; i < l->n; i++) if (l->e[i].type == type) body += 7u + pcw_fold(l->pool + l->e[i].off, nm, sizeof nm) + 1u;
    n = pcw_head(d, 200, body);
    for (i = 0; i < l->n; i++) if (l->e[i].type == type) { n += pcw_rec(d + n, ptr, l->e[i].size); ptr += pcw_fold(l->pool + l->e[i].off, nm, sizeof nm) + 1u; }
    for (i = 0; i < 4u; i++) d[n++] = 0;
    for (i = 0; i < l->n; i++) if (l->e[i].type == type) { pcw_fold(l->pool + l->e[i].off, nm, sizeof nm); n += pcw_put(d + n, nm); d[n++] = 0; }
    return n;
}

static uint32_t pcw_rspmsg(const char *msg, char *d)                     /* una sola linea, que no es un fichero: el aviso al usuario */
{
    uint32_t n = pcw_head(d, 200, 7u + 4u + pcw_len(msg) + 1u), i;
    n += pcw_rec(d + n, PCW_FHBASE, 1024);
    for (i = 0; i < 4u; i++) d[n++] = 0;
    n += pcw_put(d + n, msg); d[n++] = 0;
    return n;
}
#define PCW_NOPC "PC no encontrado: abre Net Transfer / PC not found"

static uint32_t pcw_rspmeta2(const pcw_list_t *l, const pcw_ent_t *e, int hascrc, uint32_t crc, char *d)   /* cabecera + linea meta; detras va el fichero */
{
    char nm[PCW_NAMEMETA + 1], meta[PCW_NAMEMETA + 80];
    uint32_t k, i, n = pcw_fold(l->pool + e->off, nm, sizeof nm), tot = pcw_len(l->pool + e->off);
    if (n >= PCW_NAMEMETA && tot > 4u) { for (i = 0; i < 4u; i++) nm[n - 4u + i] = l->pool[e->off + tot - 4u + i]; }   /* cortado: que no pierda la extension */
    if (e->addext) { if (n > PCW_NAMEMETA - 4u) n = PCW_NAMEMETA - 4u; n += pcw_put(nm + n, e->type == PCW_ROM ? ".rom" : ".dsk"); nm[n] = 0; }
    for (i = 0; i < n; i++) if (nm[i] == ',') nm[i] = '_';               /* la coma separa los campos de la meta */
    k = pcw_put(meta, "size:"); k += pcw_dec(meta + k, e->size);
    k += pcw_put(meta + k, hascrc ? ",load:R,crc:" : ",load:R");   /* sin CRC, el menu no compara (la C6 con un fichero enorme) */
    for (i = 0; hascrc && i < 8u; i++) { uint32_t h = (crc >> (28u - 4u * i)) & 15u; meta[k++] = (char)(h < 10u ? '0' + h : 'a' + h - 10u); }
    k += pcw_put(meta + k, ",name:"); k += pcw_put(meta + k, nm); meta[k++] = '\n'; meta[k] = 0;
    n = pcw_head(d, 200, k + e->size);
    return n + pcw_put(d + n, meta);
}

static uint32_t pcw_rspmeta(const pcw_list_t *l, const pcw_ent_t *e, uint32_t crc, char *d) { return pcw_rspmeta2(l, e, 1, crc, d); }

static uint32_t pcw_getlist(char *d) { return pcw_put(d, "GET /_list?from=0&limit=5000 HTTP/1.0\r\nConnection: close\r\n\r\n"); }
static uint32_t pcw_getfile(const pcw_list_t *l, const pcw_ent_t *e, char *d)   /* d: 3 * PCW_LINE + 80 */
{
    static const char hx[] = "0123456789ABCDEF";
    const uint8_t *p = (const uint8_t *)l->pool + e->off;
    uint32_t n = pcw_put(d, "GET /");
    for (; *p; p++) {
        uint8_t c = *p;
        if ((c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || c == '-' || c == '_' || c == '.' || c == '~') d[n++] = (char)c;
        else { d[n++] = '%'; d[n++] = hx[c >> 4]; d[n++] = hx[c & 15u]; }
    }
    return n + pcw_put(d + n, " HTTP/1.0\r\nConnection: close\r\n\r\n");
}

/* cabecera HTTP del PC, byte a byte: 0 = sigue, 200.. = codigo (fin de la cabecera), -1 = mal */
typedef struct { uint32_t n, len; int code; uint8_t eol, haslen; char ln[64]; uint32_t ll; } pcw_http_t;
static void pcw_httpinit(pcw_http_t *h) { h->n = h->len = h->ll = 0; h->code = 0; h->eol = h->haslen = 0; }
static int pcw_httpbyte(pcw_http_t *h, char c)
{
    static const char k[] = "content-length:";
    uint32_t i;
    if (++h->n > 2048u) return -1;
    if (c == '\r') return 0;
    if (c != '\n') { if (h->ll < sizeof h->ln - 1u) h->ln[h->ll++] = c; return 0; }
    h->ln[h->ll] = 0;
    if (h->ll == 0u) return h->code ? h->code : -1;
    if (!h->code) {
        if (h->ll < 12u || h->ln[0] != 'H' || h->ln[1] != 'T') return -1;
        for (i = 9; i < 12u; i++) { if (h->ln[i] < '0' || h->ln[i] > '9') return -1; h->code = h->code * 10 + (h->ln[i] - '0'); }
    } else {
        for (i = 0; k[i] && pcw_low(h->ln[i]) == k[i]; i++) { }
        if (!k[i]) { while (h->ln[i] == ' ') i++; h->len = 0; for (; h->ln[i] >= '0' && h->ln[i] <= '9'; i++) h->len = h->len * 10u + (uint32_t)(h->ln[i] - '0'); h->haslen = 1; }
    }
    h->ll = 0;
    return 0;
}

static int pcw_announce(const uint8_t *p, uint32_t n, uint16_t *port)     /* anuncio UDP: 1 = lo es, y su puerto TCP */
{
    if (n < 6u || p[0] != 'N' || p[1] != 'T' || p[2] != '!') return 0;
    *port = (uint16_t)(p[3] | (p[4] << 8));
    return *port != 0;
}

static uint32_t pcw_crc(uint32_t crc, const uint8_t *p, uint32_t n)       /* empieza en FFFFFFFF; al final, ~ */
{
    static const uint32_t t[16] = { 0x00000000u, 0x1DB71064u, 0x3B6E20C8u, 0x26D930ACu, 0x76DC4190u, 0x6B6B51F4u, 0x4DB26158u, 0x5005713Cu,
                                    0xEDB88320u, 0xF00F9344u, 0xD6D6A3E8u, 0xCB61B38Cu, 0x9B64C2B0u, 0x86D3D2D4u, 0xA00AE278u, 0xBDBDF21Cu };
    while (n--) { crc ^= *p++; crc = (crc >> 4) ^ t[crc & 15u]; crc = (crc >> 4) ^ t[crc & 15u]; }
    return crc;
}
#endif
