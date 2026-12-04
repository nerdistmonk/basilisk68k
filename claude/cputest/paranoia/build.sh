#!/bin/sh
# build.sh [out dir]: build paranoia.bin and paranoiadouble.bin (MacBinary) with Retro68's Docker image
# (default /tmp/cputest). Needs Docker and ghcr.io/autc04/retro68.
set -e
K=$(cd "$(dirname "$0")" && pwd); OUT=${1:-/tmp/cputest}
mkdir -p "$OUT/paranoia-build"
docker run --rm -v "$K":/src:ro -v "$OUT/paranoia-build":/build -w /build ghcr.io/autc04/retro68:latest \
	sh -c 'cmake /src -DCMAKE_TOOLCHAIN_FILE=/Retro68-build/toolchain/m68k-apple-macos/cmake/retro68.toolchain.cmake >/dev/null && make'
cp "$OUT/paranoia-build/Paranoia.bin" "$OUT/paranoia.bin"
cp "$OUT/paranoia-build/ParanoiaDouble.bin" "$OUT/paranoiadouble.bin"
echo "$OUT/paranoia.bin $OUT/paranoiadouble.bin"
