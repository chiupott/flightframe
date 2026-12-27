#pragma once
// Reading side of the signed + scrambled files the frame fetches from the public 'sdpack' release (here: the window-view skyline).
// File layout ("FFMT"): "FFMT" | nonce 12 | ctLen u32 LE | ciphertext | GCM tag 16 | ECDSA-P256/SHA-256 signature (DER) over everything before it.
// AES-256-GCM, the file's name is the associated data. Made by tools/mkterrain.py. Same keys as the message cards (src/msg_keys.h).
// The file is handled as a stream (about 5 KB of memory), so a 100 KB skyline never needs a 100 KB buffer. Plain text goes to the sink
// before it is checked, so the caller must keep it in a temporary file and use it only when blobDecrypt() returns BLOB_OK.
// No Arduino code in here: tools/blobtest builds this same file on a computer and tries good, damaged and forged files.
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <mbedtls/md.h>
#include <mbedtls/pk.h>
#include <mbedtls/gcm.h>

enum { BLOB_OK = 0, BLOB_SHORT = 1, BLOB_MAGIC = 2, BLOB_SIZE = 3, BLOB_CRYPTO = 4, BLOB_SINK = 5, BLOB_TAG = 6, BLOB_SIG = 7 };
typedef size_t (*BlobRead)(void* ctx, uint8_t* p, size_t n);          // returns how many bytes it delivered (0 = the stream ended)
typedef bool (*BlobSink)(void* ctx, const uint8_t* p, size_t n);      // false = could not store it

static size_t blobFull(BlobRead rd, void* rc, uint8_t* p, size_t n) { size_t got = 0; while (got < n) { size_t k = rd(rc, p + got, n - got); if (!k) break; got += k; } return got; }

// totalLen = length of the whole file as announced by the server. pubPemLen must include the closing NUL (sizeof of the PEM array).
static int blobDecrypt(BlobRead rd, void* rc, size_t totalLen, const uint8_t key[32], const uint8_t* pubPem, size_t pubPemLen, const char* aad, BlobSink sink, void* sc, size_t maxPlain) {
  uint8_t hd[20], tag[16], calc[16], sig[96], buf[2048], out[2048 + 16]; int rcode = BLOB_CRYPTO;
  if (totalLen < 20 + 12 + 16 + 8) return BLOB_SHORT;
  if (blobFull(rd, rc, hd, sizeof hd) != sizeof hd) return BLOB_SHORT;
  if (memcmp(hd, "FFMT", 4)) return BLOB_MAGIC;
  size_t ctl = (size_t)hd[16] | ((size_t)hd[17] << 8) | ((size_t)hd[18] << 16) | ((size_t)hd[19] << 24);
  if (ctl < 12 || ctl > maxPlain || totalLen < 20 + ctl + 16 + 8) return BLOB_SIZE;
  size_t sigLen = totalLen - 20 - ctl - 16; if (sigLen < 8 || sigLen > sizeof sig) return BLOB_SIZE;
  mbedtls_md_context_t md; mbedtls_md_init(&md); mbedtls_gcm_context g; mbedtls_gcm_init(&g); mbedtls_pk_context pk; mbedtls_pk_init(&pk);
  uint8_t hash[32];
  do {
    if (mbedtls_md_setup(&md, mbedtls_md_info_from_type(MBEDTLS_MD_SHA256), 0) || mbedtls_md_starts(&md) || mbedtls_md_update(&md, hd, sizeof hd)) break;
    if (mbedtls_gcm_setkey(&g, MBEDTLS_CIPHER_ID_AES, key, 256) || mbedtls_gcm_starts(&g, MBEDTLS_GCM_DECRYPT, hd + 4, 12) || mbedtls_gcm_update_ad(&g, (const uint8_t*)aad, strlen(aad))) break;
    size_t left = ctl; bool bad = false;
    while (left) {
      size_t n = left < 2048 ? left : 2048;                                // every piece but the last is a multiple of 16
      if (blobFull(rd, rc, buf, n) != n) { rcode = BLOB_SHORT; bad = true; break; }
      size_t ol = 0;
      if (mbedtls_md_update(&md, buf, n) || mbedtls_gcm_update(&g, buf, n, out, sizeof out, &ol)) { bad = true; break; }
      if (ol && !sink(sc, out, ol)) { rcode = BLOB_SINK; bad = true; break; }
      left -= n;
    }
    if (bad) break;
    if (blobFull(rd, rc, tag, 16) != 16 || blobFull(rd, rc, sig, sigLen) != sigLen) { rcode = BLOB_SHORT; break; }
    if (mbedtls_md_update(&md, tag, 16) || mbedtls_md_finish(&md, hash)) break;
    size_t ol = 0; if (mbedtls_gcm_finish(&g, out, sizeof out, &ol, calc, 16)) break;
    if (ol && !sink(sc, out, ol)) { rcode = BLOB_SINK; break; }
    uint8_t d = 0; for (int i = 0; i < 16; i++) d |= calc[i] ^ tag[i];
    if (d) { rcode = BLOB_TAG; break; }
    if (mbedtls_pk_parse_public_key(&pk, pubPem, pubPemLen)) break;
    if (mbedtls_pk_verify(&pk, MBEDTLS_MD_SHA256, hash, 32, sig, sigLen)) { rcode = BLOB_SIG; break; }
    rcode = BLOB_OK;
  } while (0);
  mbedtls_md_free(&md); mbedtls_gcm_free(&g); mbedtls_pk_free(&pk);
  return rcode;
}

// A skyline file as winLoad() reads it: "FFWT" | version 1 or 2 | fov*10 u16 | facing u16 | eye height u16 | peaks n | n x (x i16, y i16, height u16, name length, name) | picture.
// Picture = 800x480 at 1 bit (version 1, 48,000 bytes) or 2 bits (version 2, 96,000 bytes). h = the first bytes of the file, n = how many there are, total = the full length.
static bool ffwtCheck(const uint8_t* h, size_t n, size_t total) {
  if (n < 12 || memcmp(h, "FFWT", 4) || (h[4] != 1 && h[4] != 2) || h[11] > 6) return false;
  size_t o = 12;
  for (int i = 0; i < h[11]; i++) { if (o + 7 > n) return false; size_t nl = h[o + 6]; if (nl > 24 || o + 7 + nl > n) return false; o += 7 + nl; }
  return total == o + (h[4] == 2 ? 96000u : 48000u);
}
