#!/bin/bash
# Host test of the download checker. Needs: brew install mbedtls@3, python3 cryptography + numpy + pillow, and ~/Documents/JoshProject/_msgpics/terrain-1.v2.bin (from tools/mkterrain.py).
set -e; cd "$(dirname "$0")"; M=/opt/homebrew/opt/mbedtls@3; V=/tmp/blobvec
python3 make_vectors.py $V
g++ -std=c++17 -O1 -Wall -Wno-unused-function -I$M/include blobtest.cpp -L$M/lib -lmbedcrypto -lmbedx509 -Wl,-rpath,$M/lib -o /tmp/blobtest
/tmp/blobtest $V
g++ -std=c++17 -O1 -Wall -Wno-unused-function -DFF_HOST -DFW_VERSION=\"test\" -Istubs -I../../src -I$M/include fetchtest.cpp ../../src/terrain_fetch.cpp -L$M/lib -lmbedcrypto -Wl,-rpath,$M/lib -o /tmp/fetchtest
/tmp/fetchtest $V
