#pragma once
// Stand-ins for the frame's Arduino/ESP32 libraries, just enough to build src/terrain_fetch.cpp on a computer (tools/blobtest/fetchtest.cpp).
#include <stdint.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include <algorithm>
using std::min; using std::max;
uint32_t millis(); void delay(uint32_t);
struct SerialStub { template <class... A> void printf(const char* f, A... a) { ::printf(f, a...); } void println(const char* s) { puts(s); } };
extern SerialStub Serial;
