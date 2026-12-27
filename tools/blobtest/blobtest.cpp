// Tries the frame's real download checker (src/blobcrypt.h) on the files made by make_vectors.py. Build + run: tools/blobtest/run.sh
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string>
#include <vector>
#include <fstream>
#include <sstream>
#include <iterator>
#include "../../src/msg_keys.h"
#include "../../src/blobcrypt.h"
typedef std::vector<uint8_t> Bytes;
struct Src { const Bytes* d; size_t pos; int mode; unsigned seed; };
static size_t rd(void* c, uint8_t* b, size_t want) {
  Src* s = (Src*)c; size_t avail = s->d->size() - s->pos, k;
  switch (s->mode) { case 0: k = want; break; case 1: k = 1; break; case 2: k = 7; break; case 3: k = 1000; break; default: s->seed = s->seed * 1103515245u + 12345u; k = 1 + (s->seed >> 8) % 3000; }
  if (k > want) k = want; if (k > avail) k = avail; memcpy(b, s->d->data() + s->pos, k); s->pos += k; return k;
}
static bool sk(void* c, const uint8_t* p, size_t n) { Bytes* o = (Bytes*)c; o->insert(o->end(), p, p + n); return true; }
static Bytes load(const std::string& f) { std::ifstream i(f, std::ios::binary); return Bytes((std::istreambuf_iterator<char>(i)), std::istreambuf_iterator<char>()); }
int main(int argc, char** argv) {
  std::string dir = argv[1]; std::ifstream mf(dir + "/manifest.txt"); std::string name, ann; int rcWant, finalWant; int fails = 0, runs = 0;
  Bytes plainV2 = load(dir + "/plain.bin"), plainV1 = load(dir + "/plain_v1.bin");
  while (mf >> name >> rcWant >> finalWant >> ann) {
    Bytes blob = load(dir + "/" + name);
    for (int mode = 0; mode < 5; mode++) {
      Src s{&blob, 0, mode, 12345u + mode}; Bytes out; size_t announced = ann == "orig" ? (size_t)0 : blob.size();
      if (ann == "orig") announced = load(dir + "/good.bin").size();
      int rc = blobDecrypt(rd, &s, announced, MSG_AESKEY, (const uint8_t*)MSG_PUBKEY_PEM, sizeof MSG_PUBKEY_PEM, "terrain-1", sk, &out, 100000);
      bool fin = rc == BLOB_OK && ffwtCheck(out.data(), out.size() < 224 ? out.size() : 224, out.size());
      bool same = true; if (finalWant) { const Bytes& want = name == "good_v1.bin" ? plainV1 : plainV2; same = out == want; }
      bool ok = rc == rcWant && fin == (bool)finalWant && same; runs++;
      if (!ok) { fails++; printf("FAIL %-32s read mode %d: code %d (want %d), install %d (want %d), plaintext match %d\n", name.c_str(), mode, rc, rcWant, (int)fin, finalWant, (int)same); }
    }
    printf("%-32s code %d install %d  ok\n", name.c_str(), rcWant, finalWant);
  }
  printf("\n%d checks, %d failed\n", runs, fails); return fails != 0;
}
