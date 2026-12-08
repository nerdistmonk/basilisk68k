#!/bin/sh
# build.sh [out dir] [fs-uae dir]: assemble launcher.bin, b2dtest.bin and powtest.bin (MacBinary, default
# /tmp/cputest) with binutils-m68k-linux-gnu. If the fs-uae dir exists (default /tmp/fsuae, the
# user's fs-uae upload), also build "replay" there, which check.py runs.
set -e
M=$(cd "$(dirname "$0")" && pwd); OUT=${1:-/tmp/cputest}; FS=${2:-/tmp/fsuae}; CXX=${CXX:-/opt/gcc-16.2.0/bin/g++}
mkdir -p "$OUT"
# App names have _ for a space.
for p in "launcher Launch_MPW" "b2dtest B2DTest 2048" "powtest POWTest 2048"; do
	set -- $p
	m68k-linux-gnu-as -m68040 -o "$OUT/$1.o" "$M/$1.s"
	m68k-linux-gnu-objcopy -O binary "$OUT/$1.o" "$OUT/$1.code"
	python3 "$M/../../mkapp.py" "$OUT/$1.code" "$(echo $2 | tr _ ' ')" "$OUT/$1.bin" $3
	echo "$OUT/$1.bin"
done
if [ -d "$FS/softfloat" ]; then
	# fs-uae's own files are built with -w: they are the reference, not ours to change.
	"$CXX" -O2 -w -c -I"$FS" -I"$FS/softfloat" "$FS/softfloat/softfloat.cpp" -o "$OUT/replay-sf.o"
	"$CXX" -O2 -Wall -Wextra -I"$FS" -I"$FS/softfloat" "$M/replay.cpp" "$OUT/replay-sf.o" -o "$OUT/replay"
	echo "$OUT/replay"
fi
