#!/bin/sh
# build.sh [out dir]: build sanediff.bin (MacBinary, default /tmp/cputest), the SANE differential
# test (see sanediff.c), with gcc-m68k-linux-gnu and the startup code of ../paranoia/sane.
set -e
K=$(cd "$(dirname "$0")" && pwd); OUT=${1:-/tmp/cputest}; B="$OUT/sanediff-build"; S="$K/../paranoia/sane"
mkdir -p "$B"
(cd "$K" && python3 gen.py >/dev/null)
CC=m68k-linux-gnu-gcc
CFLAGS="-m68020 -msoft-float -fno-pie -fno-pic -ffreestanding -fno-builtin -nostdinc -isystem $($CC -print-file-name=include)"
$CC $CFLAGS -O1 -Wall -Wextra -c "$K/sanediff.c" -o "$B/sanediff.o"
m68k-linux-gnu-as -m68020 "$S/crt0.s" -o "$B/crt0.o"
m68k-linux-gnu-ld -T "$S/link.ld" -q -o "$B/sanediff.elf" "$B/crt0.o" "$B/sanediff.o"
m68k-linux-gnu-objcopy -O binary "$B/sanediff.elf" "$B/sanediff.img"
END=$(m68k-linux-gnu-nm "$B/sanediff.elf" | awk '$3 == "_end" { print $1 }')
m68k-linux-gnu-readelf -rW "$B/sanediff.elf" > "$B/relocs.txt"
# Append the absolute-address table that crt0.s applies at startup: a count, then the offsets
python3 - "$B/sanediff.img" "$B/relocs.txt" "$END" "$B/sanediff.code" <<'EOF'
import struct, sys
img = open(sys.argv[1], 'rb').read(); end = int(sys.argv[3], 16)
assert len(img) == end, f'image is {len(img)} bytes, _end is {end}'
offs, section = [], None
for line in open(sys.argv[2]):
    if line.startswith('Relocation section'):
        section = line.split("'")[1]
        continue
    f = line.split()
    if section == '.rela.text' and len(f) > 2 and f[2] == 'R_68K_32':
        offs.append(int(f[0], 16))
    elif section == '.rela.text' and len(f) > 2 and f[2].startswith('R_68K_') and f[2] not in ('R_68K_PC8', 'R_68K_PC16', 'R_68K_PC32', 'R_68K_NONE'):
        sys.exit(f'unexpected relocation {f[2]} at {f[0]}')
open(sys.argv[4], 'wb').write(img + struct.pack('>I', len(offs)) + b''.join(struct.pack('>I', o) for o in offs))
EOF
python3 "$K/../mkapp.py" "$B/sanediff.code" SANEDiff "$OUT/sanediff.bin"
echo "$OUT/sanediff.bin"
