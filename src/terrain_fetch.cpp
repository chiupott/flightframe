#include "terrain.h"
#include "config.h"
#include "draw.h"
#include "msg_keys.h"
#include "blobcrypt.h"
#include <Arduino.h>
#include <HTTPClient.h>
#include <WiFiClient.h>
#include <WiFiClientSecure.h>
#include <SD.h>
#ifdef FF_HOST                                   // tools/blobtest builds this file on a computer with stand-ins for the network and the SD card
#define SET_CA(c) ((void)0)
#else
extern const uint8_t rootca_crt_bundle_start[] asm("_binary_src_x509_crt_bundle_bin_start");
#if defined(ESP_ARDUINO_VERSION_MAJOR) && ESP_ARDUINO_VERSION_MAJOR >= 3
extern const uint8_t rootca_crt_bundle_end[] asm("_binary_src_x509_crt_bundle_bin_end");
#define SET_CA(c) ((c).setCACertBundle(rootca_crt_bundle_start, rootca_crt_bundle_end - rootca_crt_bundle_start), (c).setTimeout(10), (c).setHandshakeTimeout(10))   /* a stuck TLS connection must not freeze the frame: the library default is 120 s */
#else
#define SET_CA(c) ((c).setCACertBundle(rootca_crt_bundle_start), (c).setTimeout(10), (c).setHandshakeTimeout(10))
#endif
#endif
extern char g_terrainWhyG[44];
static char whyF[40]; static const char* TERRAIN = "/window/terrain.bin"; static const char* GEN = "/window/gen.txt";
const char* terrainWhy() { static char b[96]; const char* g = g_terrainWhyG; if (!whyF[0] && !g[0]) return ""; snprintf(b, sizeof b, "%s%s%s%s", whyF[0] ? "Download: " : "", whyF, g[0] ? (whyF[0] ? ". Build: " : "Build: ") : "", g); return b; }

// ---- ready-made skyline: signed + scrambled file on the public 'sdpack' release (tools/mkterrain.py), tried before building one on the frame ----
#define TERRAIN_AAD "terrain-1"
#define TERRAIN_URL "https://github.com/" GH_OWNER "/" GH_REPO "/releases/download/sdpack/" TERRAIN_AAD ".bin"
struct FetchCtx { HTTPClient* h; WiFiClient* st; File f; uint8_t hdr[224]; size_t n; };
static size_t fetchRead(void* c, uint8_t* p, size_t want) {
  FetchCtx* x = (FetchCtx*)c; uint32_t t0 = millis();
  while (millis() - t0 < 20000) { int n = x->st->readBytes(p, want); if (n > 0) return n; if (!x->h->connected() && !x->st->available()) return 0; delay(5); }
  return 0;
}
static bool fetchSink(void* c, const uint8_t* p, size_t n) {
  FetchCtx* x = (FetchCtx*)c; if (x->n < sizeof x->hdr) { size_t k = min(n, sizeof x->hdr - x->n); memcpy(x->hdr + x->n, p, k); }
  x->n += n; return x->f.write(p, n) == n;
}
bool terrainFetch() {
  whyF[0] = 0;
  if (SD.cardType() == CARD_NONE) { snprintf(whyF, sizeof whyF, "no SD card found"); return false; }
  WiFiClientSecure c; SET_CA(c); HTTPClient h; h.setTimeout(20000); h.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS); h.setUserAgent("FlightFrame/" FW_VERSION);
  if (!h.begin(c, TERRAIN_URL)) { snprintf(whyF, sizeof whyF, "could not connect"); return false; }
  int code = h.GET(), len = h.getSize(); Serial.printf("terrain: ready-made skyline http %d len %d\n", code, len);
  if (code != 200 || len < 100 || len > 120000) { h.end(); snprintf(whyF, sizeof whyF, "not available (http %d)", code); return false; }
  drawProgress("Getting your window view", "Downloading the skyline", 20);
  SD.mkdir("/window"); const char* tmp = "/window/fetch.tmp"; SD.remove(tmp);
  FetchCtx x; x.h = &h; x.st = h.getStreamPtr(); x.n = 0; x.f = SD.open(tmp, FILE_WRITE);
  if (!x.f) { h.end(); snprintf(whyF, sizeof whyF, "cannot write to the SD card"); return false; }
  int rc = blobDecrypt(fetchRead, &x, len, MSG_AESKEY, (const uint8_t*)MSG_PUBKEY_PEM, sizeof MSG_PUBKEY_PEM, TERRAIN_AAD, fetchSink, &x, 100000);
  x.f.close(); h.end();
  bool ok = rc == BLOB_OK && ffwtCheck(x.hdr, min(x.n, sizeof x.hdr), x.n);
  if (ok) { SD.remove(TERRAIN); SD.remove(GEN); ok = SD.rename(tmp, TERRAIN); if (!ok) snprintf(whyF, sizeof whyF, "cannot write to the SD card"); }
  else snprintf(whyF, sizeof whyF, "file rejected (code %d)", rc == BLOB_OK ? 9 : rc);
  if (!ok) SD.remove(tmp);
  Serial.printf("terrain: ready-made skyline %s (%d)\n", ok ? "saved" : "rejected", rc); return ok;
}
