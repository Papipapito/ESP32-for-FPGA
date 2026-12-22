// PcWeb.h - "Mi PC" en el File-Hunter: lo que TsxWeb.ino usa de PcWeb.cpp
#pragma once
#include <stdint.h>
#include <WiFi.h>
struct PcJob {
  volatile bool done, abandoned;                 // con pcMux: el hilo acaba o el menu se va, lo que pase antes
  int type, item; char q[64];
  char* rsp; uint32_t rsplen;                    // cabecera HTTP + lista, o + linea meta
  uint8_t* file; uint32_t filelen;               // file NULL con filelen: va por net (PCWEB_STREAM)
  WiFiClient* net;
};
bool pcWebIsQuery(const char* req);      // la peticion del menu es una busqueda "pc."?
PcJob* pcWebStart(const char* req);      // lanza el hilo que la contesta; NULL = sin memoria
void pcWebStop(PcJob* j);                // el menu ha cerrado: libera la respuesta (o la abandona para que la libere el hilo)
uint32_t pcWebAvail(PcJob* j, uint32_t pos);                        // bytes listos a partir de pos
uint32_t pcWebRead(PcJob* j, uint32_t* pos, uint8_t* b, uint32_t n);
bool pcWebOpen(PcJob* j, uint32_t pos);                             // false = entregado entero, o el PC ha cortado
