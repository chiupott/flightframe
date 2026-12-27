#pragma once
#include "Arduino.h"
struct HostServe { int code = 200; const uint8_t* data = nullptr; size_t len = 0, announced = 0, dropAt = (size_t)-1, pos = 0, maxChunk = 1460; bool begun = false; };   // what the pretend server does
extern HostServe g_serve;
class WiFiClient {
 public:
  int readBytes(uint8_t* p, size_t n) { size_t lim = g_serve.dropAt < g_serve.len ? g_serve.dropAt : g_serve.len; if (g_serve.pos >= lim) return 0; size_t k = std::min(std::min(n, g_serve.maxChunk), lim - g_serve.pos); memcpy(p, g_serve.data + g_serve.pos, k); g_serve.pos += k; return (int)k; }
  int available() { size_t lim = g_serve.dropAt < g_serve.len ? g_serve.dropAt : g_serve.len; return g_serve.pos < lim ? 1 : 0; }
  void setTimeout(int) {}
};
