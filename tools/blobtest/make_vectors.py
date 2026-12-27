#!/usr/bin/env python3
"""Makes good, damaged and forged skyline downloads for tools/blobtest. Usage: make_vectors.py <outdir>
Writes <outdir>/manifest.txt with one line per file: <file> <expected blobDecrypt code> <1 if the frame should install it, else 0> <announced length: actual|orig>
Codes: 0 ok, 1 short, 2 magic, 3 size, 6 tag, 7 signature."""
import sys, os, json, random
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
import mkterrain
from cryptography.hazmat.primitives.ciphers.aead import AESGCM
from cryptography.hazmat.primitives import hashes, serialization
from cryptography.hazmat.primitives.asymmetric import ec
K = mkterrain.K; out = sys.argv[1]; os.makedirs(out, exist_ok=True)
aes = bytes.fromhex(json.load(open(K + "/msg_config.json"))["aes"]); priv = serialization.load_pem_private_key(open(K + "/msg_signing_key.pem", "rb").read(), None)
other_priv = ec.generate_private_key(ec.SECP256R1()); other_aes = os.urandom(32)
v2 = open(os.path.expanduser("~/Documents/JoshProject/_msgpics/terrain-1.v2.bin"), "rb").read()
def make(plain, key=aes, aad=b"terrain-1", sk=priv, ctl=None):
    nonce = os.urandom(12); ct_tag = AESGCM(key).encrypt(nonce, plain, aad); ct, tag = ct_tag[:-16], ct_tag[-16:]
    raw = b"FFMT" + nonce + (len(ct) if ctl is None else ctl).to_bytes(4, "little") + ct + tag
    return raw + sk.sign(raw, ec.ECDSA(hashes.SHA256()))
def flip(b, i): b = bytearray(b); b[i] ^= 0x01; return bytes(b)
good = make(v2); n = len(good); ctl = len(v2); sig0 = 20 + ctl + 16
M = []
def add(name, data, rc, final, announce="actual"): open(os.path.join(out, name), "wb").write(data); M.append("%s %d %d %s" % (name, rc, final, announce))
add("good.bin", good, 0, 1)
add("flip_magic.bin", flip(good, 0), 2, 0)
add("flip_nonce.bin", flip(good, 6), 6, 0)
add("flip_length.bin", flip(good, 17), 3, 0)                       # length field changed: the sizes no longer add up
add("flip_ct_first.bin", flip(good, 20), 6, 0)
add("flip_ct_middle.bin", flip(good, 20 + ctl // 2), 6, 0)
add("flip_ct_last.bin", flip(good, 20 + ctl - 1), 6, 0)
add("flip_tag.bin", flip(good, 20 + ctl + 3), 6, 0)
add("flip_sig.bin", flip(good, sig0 + 10), 7, 0)
add("flip_sig_der.bin", flip(good, sig0), 7, 0)
add("trunc_1.bin", good[:-1], 7, 0)                                 # 1 byte short: the signature is cut, so it fails the signature check
add("trunc_sig.bin", good[:sig0 + 4], 3, 0)
add("trunc_mid.bin", good[:20 + ctl // 2], 3, 0)
add("trunc_mid_announced_full.bin", good[:20 + ctl // 2], 1, 0, "orig")     # connection dropped half way
add("trunc_tag_announced_full.bin", good[:20 + ctl + 5], 1, 0, "orig")
add("empty.bin", b"", 1, 0)
add("extra_tail.bin", good + b"\0" * 40, 3, 0)                      # 40 extra bytes: the signature would be longer than any real one
add("forged_other_signer.bin", make(v2, sk=other_priv), 7, 0)       # right AES key (it is inside the public firmware), but not signed by us
add("forged_other_key.bin", make(v2, key=other_aes), 6, 0)
add("wrong_name.bin", make(v2, aad=b"terrain-2"), 6, 0)             # file made for a different name
add("bad_plain_size.bin", make(v2[:-1000]), 0, 0)                   # authentic, but the skyline inside is the wrong size
add("bad_plain_magic.bin", make(b"XXXX" + v2[4:]), 0, 0)
add("bad_plain_version.bin", make(v2[:4] + bytes([7]) + v2[5:]), 0, 0)
add("huge_length.bin", good[:16] + (10**9).to_bytes(4, "little") + good[20:], 3, 0)
add("tiny_length.bin", good[:16] + (5).to_bytes(4, "little") + good[20:], 3, 0)
v1 = open(os.path.expanduser("~/Documents/JoshProject/preview/sd/window/terrain.bin"), "rb").read()
add("good_v1.bin", make(v1), 0, 1)                                  # an old 1-bit skyline is also accepted
open(os.path.join(out, "manifest.txt"), "w").write("\n".join(M) + "\n"); open(os.path.join(out, "plain.bin"), "wb").write(v2); open(os.path.join(out, "plain_v1.bin"), "wb").write(v1)
print(len(M), "test files in", out)
