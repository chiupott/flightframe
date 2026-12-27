#!/usr/bin/env python3
"""Make the window-view skyline that a frame fetches by itself when it has none on its SD card.
Usage: mkterrain.py <terrain.bin> [--name terrain-1] [--upload]
<terrain.bin> is a skyline file from tools/window_view.py --export (1-bit) or one the frame made itself (4-grey). A 1-bit file is first turned into the
soft 4-grey format the frame draws (same softening as the frame's own builder in src/terrain.cpp). The result is scrambled with the key built into the
firmware (the file's name is part of the check), signed with your private key and written to ~/Documents/JoshProject/_msgpics/<name>.bin.
With --upload it is added to the public 'sdpack' release (only scrambled bytes are visible there). The firmware asks for 'terrain-1' (TERRAIN_AAD in src/terrain.cpp);
to change the skyline later, make it under a new name and ship firmware that asks for that name.
Also writes <name>.png (what the frame will show) so you can look at it."""
import sys, os, re, json, subprocess
import numpy as np
from PIL import Image
from cryptography.hazmat.primitives.ciphers.aead import AESGCM
from cryptography.hazmat.primitives import hashes, serialization
from cryptography.hazmat.primitives.asymmetric import ec
K = os.path.expanduser("~/Documents/JoshProject/_keys"); OUT = os.path.expanduser("~/Documents/JoshProject/_msgpics")
W, H = 800, 480

def header_len(d):
    """Length of the header incl. peaks (where the picture starts); checks the file is one we know."""
    if d[:4] != b"FFWT" or d[4] not in (1, 2) or d[11] > 6: raise SystemExit("not a skyline file")
    o = 12
    for _ in range(d[11]):
        nl = d[o + 6]
        if nl > 24: raise SystemExit("bad peak name")
        o += 7 + nl
    return o

def to_v2(d):
    """Return a version-2 file (4 grey levels). Version 1 (1 bit, 1 = ink) is softened exactly like terrain.cpp does when it writes the file."""
    o = header_len(d)
    if d[4] == 2:
        if len(d) != o + 96000: raise SystemExit("skyline file has the wrong size")
        return bytes(d)
    if len(d) != o + 48000: raise SystemExit("skyline file has the wrong size")
    ink = np.unpackbits(np.frombuffer(d[o:], np.uint8).reshape(H, 100), axis=1)          # 1 = ink, most significant bit first
    p = np.pad(ink.astype(np.int32), 1)
    n4 = p[1:-1, :-2] + p[1:-1, 2:] + p[:-2, 1:-1] + p[2:, 1:-1]
    n8 = p[:-2, :-2] + p[:-2, 2:] + p[2:, :-2] + p[2:, 2:]
    s = 2 * n4 + n8
    t = np.where(ink == 1, 3, np.where(s >= 7, 2, np.where(s >= 3, 1, 0))).astype(np.uint8)
    q = t.reshape(H, W // 4, 4); packed = (q[:, :, 0] << 6) | (q[:, :, 1] << 4) | (q[:, :, 2] << 2) | q[:, :, 3]
    hd = bytearray(d[:o]); hd[4] = 2
    return bytes(hd) + packed.astype(np.uint8).tobytes()

def preview(v2, path):
    o = header_len(v2); a = np.frombuffer(v2[o:], np.uint8).reshape(H, W // 4)
    t = np.stack([(a >> 6) & 3, (a >> 4) & 3, (a >> 2) & 3, a & 3], axis=2).reshape(H, W)
    Image.fromarray(np.array([255, 190, 110, 0], np.uint8)[t]).save(path)

def pack(name, plain):
    cfg = json.load(open(K + "/msg_config.json")); key = bytes.fromhex(cfg["aes"])
    nonce = os.urandom(12); ct_tag = AESGCM(key).encrypt(nonce, plain, name.encode()); ct, tag = ct_tag[:-16], ct_tag[-16:]
    raw = b"FFMT" + nonce + len(ct).to_bytes(4, "little") + ct + tag
    priv = serialization.load_pem_private_key(open(K + "/msg_signing_key.pem", "rb").read(), None)
    return raw + priv.sign(raw, ec.ECDSA(hashes.SHA256()))

if __name__ == "__main__":
    a = [x for i, x in enumerate(sys.argv[1:]) if not x.startswith("--") and not (i and sys.argv[i] == "--name")]; up = "--upload" in sys.argv
    name = sys.argv[sys.argv.index("--name") + 1] if "--name" in sys.argv else "terrain-1"
    if len(a) != 1 or not re.fullmatch(r"[A-Za-z0-9_-]{1,24}", name): raise SystemExit(__doc__)
    os.makedirs(OUT, exist_ok=True); v2 = to_v2(open(a[0], "rb").read())
    open(os.path.join(OUT, name + ".v2.bin"), "wb").write(v2); preview(v2, os.path.join(OUT, name + ".png"))
    blob = pack(name, v2); dst = os.path.join(OUT, name + ".bin"); open(dst, "wb").write(blob)
    print("skyline %d bytes -> %s (%d bytes); picture: %s" % (len(v2), dst, len(blob), os.path.join(OUT, name + ".png")))
    if up:
        subprocess.check_call(["gh", "release", "upload", "sdpack", dst, "--repo", "chiupott/flightframe", "--clobber"]); print("uploaded")
