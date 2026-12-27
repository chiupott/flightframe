#pragma once
#include "WiFiClientSecure.h"
enum { HTTPC_STRICT_FOLLOW_REDIRECTS = 1 };
class HTTPClient {
 public:
  void setTimeout(int) {} void setFollowRedirects(int) {} void setUserAgent(const char*) {}
  bool begin(WiFiClientSecure&, const char* url) { printf("  GET %s\n", url); g_serve.pos = 0; return true; }
  int GET() { return g_serve.code; } int getSize() { return (int)g_serve.announced; }
  WiFiClient* getStreamPtr() { return &c; } bool connected() { size_t lim = g_serve.dropAt < g_serve.len ? g_serve.dropAt : g_serve.len; return g_serve.pos < lim; } void end() {}
 private: WiFiClient c;
};
