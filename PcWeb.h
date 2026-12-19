// PcWeb.h - "Mi PC" en el File-Hunter: lo que TsxWeb.ino usa de PcWeb.cpp
#pragma once
#include <stdint.h>
struct PcJob {
  volatile bool done, abandoned;                 // con pcMux: el hilo acaba o el menu se va, lo que pase antes
  int type, item; char q[64];
  char* rsp; uint32_t rsplen;                    // cabecera HTTP + lista, o + linea meta
  uint8_t* file; uint32_t filelen;
};
bool pcWebIsQuery(const char* req);      // la peticion del menu es una busqueda "pc."?
PcJob* pcWebStart(const char* req);      // lanza el hilo que la contesta; NULL = sin memoria
void pcWebStop(PcJob* j);                // el menu ha cerrado: libera la respuesta (o la abandona para que la libere el hilo)
