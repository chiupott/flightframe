#pragma once
#include "Arduino.h"
#include <string>
#include <sys/stat.h>
#include <unistd.h>
enum { FILE_WRITE = 1, FILE_READ = 0, CARD_NONE = 0, CARD_SD = 2 };
extern std::string g_sdRoot; extern bool g_sdPresent; extern bool g_sdFailWrites;
class File {
 public:
  File() {} explicit File(FILE* f) : f(f) {}
  explicit operator bool() const { return f != nullptr; }
  size_t write(const uint8_t* p, size_t n) { return f && !g_sdFailWrites ? fwrite(p, 1, n, f) : 0; }
  void close() { if (f) { fclose(f); f = nullptr; } }
 private: FILE* f = nullptr;
};
struct SDStub {
  int cardType() { return g_sdPresent ? CARD_SD : CARD_NONE; }
  bool mkdir(const char* p) { return ::mkdir((g_sdRoot + p).c_str(), 0755) == 0 || true; }
  bool remove(const char* p) { return ::unlink((g_sdRoot + p).c_str()) == 0; }
  bool exists(const char* p) { struct stat s; return ::stat((g_sdRoot + p).c_str(), &s) == 0; }
  bool rename(const char* a, const char* b) { return ::rename((g_sdRoot + a).c_str(), (g_sdRoot + b).c_str()) == 0; }
  File open(const char* p, int mode = FILE_READ) { return File(fopen((g_sdRoot + p).c_str(), mode == FILE_WRITE ? "wb" : "rb")); }
};
extern SDStub SD;
