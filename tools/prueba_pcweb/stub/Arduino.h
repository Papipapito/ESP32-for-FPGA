#pragma once
#define NOMINMAX
#include <winsock2.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <string>
#include <thread>
#include <mutex>
#include <chrono>
#define strlcpy(d, s, n) (strncpy(d, s, (n) - 1), (d)[(n) - 1] = 0)
struct String : std::string { using std::string::string; String() {} String(const std::string& s) : std::string(s) {} };
extern int g_live;                                   // memoria viva (ps_malloc/ps_calloc/free del hilo): fugas
inline unsigned long millis() { return GetTickCount(); } inline void delay(int ms) { Sleep(ms); }
inline void* ps_malloc(size_t n) { return malloc(n); } inline void* ps_calloc(size_t a, size_t b) { return calloc(a, b); }
struct SerialT { void printf(const char* f, ...) {} void println(const char* s) {} }; extern SerialT Serial;
typedef std::mutex portMUX_TYPE;
#define portMUX_INITIALIZER_UNLOCKED {}
#define portENTER_CRITICAL(m) (m)->lock()
#define portEXIT_CRITICAL(m) (m)->unlock()
#define pdPASS 1
extern volatile long g_hilos;
inline int xTaskCreatePinnedToCore(void (*f)(void*), const char*, int, void* a, int, void*, int) { InterlockedIncrement(&g_hilos); std::thread([=] { f(a); InterlockedDecrement(&g_hilos); }).detach(); return pdPASS; }
#define vTaskDelete(x) ((void)0)
