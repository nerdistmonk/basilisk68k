#!/bin/sh
# build.sh [fs-uae dir] [out dir]: build the FPU oracles against fs-uae's SoftFloat
# (default /tmp/fsuae, a clone of nerdistmonk/fs-uae) into the out dir (default /tmp/fpu-oracle).
set -e
K=$(cd "$(dirname "$0")" && pwd); REPO=$(cd "$K/../../.." && pwd)
FS=${1:-/tmp/fsuae}; OUT=${2:-/tmp/fpu-oracle}; CXX=${CXX:-/opt/gcc-16.2.0/bin/g++}
SF="$FS/softfloat"
mkdir -p "$OUT/stub"
# softfloat_decimal.cpp includes fs-uae's sysconfig.h and sysdeps.h; it needs only these two lines.
: > "$OUT/stub/sysconfig.h"
printf '#include <stdint.h>\n#define _T(x) x\n' > "$OUT/stub/sysdeps.h"
# fs-uae's own files are built with -w: they are the reference, not ours to change.
"$CXX" -O2 -w -c -I"$FS" -I"$SF" "$SF/softfloat.cpp" -o "$OUT/sf.o"
"$CXX" -O2 -w -c -I"$FS" -I"$SF" "$SF/softfloat_fpsp.cpp" -o "$OUT/fpsp.o"
"$CXX" -O2 -w -c -I"$OUT/stub" -I"$FS" -I"$SF" "$SF/softfloat_decimal.cpp" -o "$OUT/dec.o"
for t in oracle oracle5 oracle6 oracle7 dh rtest fcmporacle; do
	X=; [ $t = rtest ] && X=-frounding-math
	"$CXX" -O2 -no-pie $X -Wall -Wextra -I"$FS" -I"$SF" -I"$REPO" "$K/$t.cpp" \
		"$OUT/sf.o" "$OUT/fpsp.o" "$OUT/dec.o" -o "$OUT/$t" -lm
	echo "$OUT/$t"
done
