// Runs the frame's real download routine (src/terrain_fetch.cpp, terrainFetch()) against a pretend server and a pretend SD card:
// good file, damaged files, errors, a cut-off connection, a full card. Build + run: tools/blobtest/run.sh
#include "Arduino.h"
#include "WiFiClient.h"
#include "SD.h"
#include "../../src/terrain.h"
#include <string>
#include <vector>
#include <fstream>
#include <iterator>
#include <stdlib.h>
HostServe g_serve; std::string g_sdRoot; bool g_sdPresent = true, g_sdFailWrites = false; SDStub SD; SerialStub Serial; char g_terrainWhyG[44];
static uint32_t g_ms = 0; uint32_t millis() { return g_ms; } void delay(uint32_t d) { g_ms += d; }
static int g_progress = 0; void drawProgress(const char*, const char*, int, int) { g_progress++; }
typedef std::vector<uint8_t> Bytes;
static Bytes load(const std::string& f) { std::ifstream i(f, std::ios::binary); return Bytes((std::istreambuf_iterator<char>(i)), std::istreambuf_iterator<char>()); }
static void put(const std::string& p, const Bytes& b) { std::ofstream o(g_sdRoot + p, std::ios::binary); o.write((const char*)b.data(), b.size()); }
static bool has(const std::string& p) { return SD.exists(p.c_str()); }
static int fails = 0;
#define CHECK(c, what) do { if (!(c)) { printf("    FAIL: %s\n", what); fails++; } } while (0)
static void serve(const Bytes& b, int code = 200) { g_serve = HostServe(); g_serve.code = code; g_serve.data = b.data(); g_serve.len = b.size(); g_serve.announced = b.size(); }
static void freshCard() { system(("rm -rf " + g_sdRoot + " && mkdir -p " + g_sdRoot + "/window").c_str()); g_sdPresent = true; g_sdFailWrites = false; g_progress = 0; g_terrainWhyG[0] = 0; }
int main(int argc, char** argv) {
  std::string dir = argv[1]; g_sdRoot = "/tmp/fakesd";
  Bytes good = load(dir + "/good.bin"), plain = load(dir + "/plain.bin"), bad = load(dir + "/flip_ct_middle.bin"), forged = load(dir + "/forged_other_signer.bin"), old = {'o', 'l', 'd'};
  printf("good file, empty card\n"); freshCard(); serve(good);
  CHECK(terrainFetch(), "should succeed"); CHECK(load(g_sdRoot + "/window/terrain.bin") == plain, "terrain.bin should equal the skyline"); CHECK(!has("/window/fetch.tmp"), "temp file left behind"); CHECK(std::string(terrainWhy()).empty(), "no failure text expected"); CHECK(g_progress == 1, "one progress screen");
  printf("good file replaces an older one and clears its build stamp\n"); freshCard(); put("/window/terrain.bin", old); put("/window/gen.txt", old); serve(good);
  CHECK(terrainFetch(), "should succeed"); CHECK(load(g_sdRoot + "/window/terrain.bin") == plain, "terrain.bin should be replaced"); CHECK(!has("/window/gen.txt"), "gen.txt should be removed so the file is kept");
  printf("damaged file leaves the existing skyline alone\n"); freshCard(); put("/window/terrain.bin", old); put("/window/gen.txt", old); serve(bad);
  CHECK(!terrainFetch(), "should fail"); CHECK(load(g_sdRoot + "/window/terrain.bin") == old, "existing terrain.bin must be untouched"); CHECK(has("/window/gen.txt"), "gen.txt must be untouched"); CHECK(!has("/window/fetch.tmp"), "temp file left behind"); CHECK(std::string(terrainWhy()).find("rejected") != std::string::npos, "why should say rejected"); printf("    screen text: %s\n", terrainWhy());
  printf("damaged file, empty card: nothing installed\n"); freshCard(); serve(bad); CHECK(!terrainFetch(), "should fail"); CHECK(!has("/window/terrain.bin"), "must not install"); CHECK(!has("/window/fetch.tmp"), "temp file left behind");
  printf("genuine AES key but someone else's signature\n"); freshCard(); serve(forged); CHECK(!terrainFetch(), "should fail"); CHECK(!has("/window/terrain.bin"), "must not install"); printf("    screen text: %s\n", terrainWhy());
  printf("server says 404 (file not published)\n"); freshCard(); serve(Bytes(), 404); CHECK(!terrainFetch(), "should fail"); CHECK(std::string(terrainWhy()) == "Download: not available (http 404)", "why text"); CHECK(g_progress == 0, "no progress screen for a 404"); printf("    screen text: %s\n", terrainWhy());
  printf("server announces an absurd size\n"); freshCard(); serve(good); g_serve.announced = 5000000; CHECK(!terrainFetch(), "should fail"); CHECK(!has("/window/terrain.bin"), "must not install");
  printf("no SD card\n"); freshCard(); g_sdPresent = false; serve(good); CHECK(!terrainFetch(), "should fail"); CHECK(std::string(terrainWhy()) == "Download: no SD card found", "why text"); printf("    screen text: %s\n", terrainWhy());
  printf("connection drops half way\n"); freshCard(); put("/window/terrain.bin", old); serve(good); g_serve.dropAt = good.size() / 2; CHECK(!terrainFetch(), "should fail"); CHECK(load(g_sdRoot + "/window/terrain.bin") == old, "existing file untouched"); CHECK(!has("/window/fetch.tmp"), "temp file left behind");
  printf("connection drops just before the signature\n"); freshCard(); serve(good); g_serve.dropAt = good.size() - 60; CHECK(!terrainFetch(), "should fail"); CHECK(!has("/window/terrain.bin"), "must not install");
  printf("card full / write errors\n"); freshCard(); g_sdFailWrites = true; serve(good); CHECK(!terrainFetch(), "should fail"); CHECK(!has("/window/terrain.bin"), "must not install"); printf("    screen text: %s\n", terrainWhy());
  printf("slow server, 1 byte at a time\n"); freshCard(); serve(good); g_serve.maxChunk = 1; CHECK(terrainFetch(), "should succeed"); CHECK(load(g_sdRoot + "/window/terrain.bin") == plain, "terrain.bin should equal the skyline");
  printf("download fails, then build fails: both reasons on screen\n"); freshCard(); serve(Bytes(), 404); snprintf(g_terrainWhyG, sizeof g_terrainWhyG, "too many map tiles (52)"); terrainFetch(); snprintf(g_terrainWhyG, sizeof g_terrainWhyG, "too many map tiles (52)"); printf("    screen text: %s\n", terrainWhy()); CHECK(strlen(terrainWhy()) < 80, "text fits the screen line");
  printf("\n%s\n", fails ? "SOME CHECKS FAILED" : "all fetch checks passed"); return fails != 0;
}
