#!/bin/sh
# build-sane.sh [out dir]: build paranoiasane.bin (MacBinary, default /tmp/cputest), Paranoia with every
# floating-point operation done by SANE (FP68K and Elems68K) instead of the FPU; see sane/sanert.c.
# Needs gcc-m68k-linux-gnu and binutils-m68k-linux-gnu (apt). No C library is used.
set -e
K=$(cd "$(dirname "$0")" && pwd); OUT=${1:-/tmp/cputest}; B="$OUT/paranoiasane-build"
mkdir -p "$B"
CC=m68k-linux-gnu-gcc
CFLAGS="-m68020 -msoft-float -fno-pie -fno-pic -ffreestanding -fno-builtin -nostdinc -isystem $($CC -print-file-name=include) -I$K/sane/include"
$CC $CFLAGS -O0 -std=gnu89 -w -DNOPAUSE -DNOSIGNAL -Dmain=paranoia_main -c "$K/paranoia.c" -o "$B/paranoia.o"
$CC $CFLAGS -O1 -Wall -Wextra -c "$K/sane/sanert.c" -o "$B/sanert.o"
m68k-linux-gnu-as -m68020 "$K/sane/crt0.s" -o "$B/crt0.o"
m68k-linux-gnu-ld -T "$K/sane/link.ld" -q -o "$B/paranoiasane.elf" "$B/crt0.o" "$B/sanert.o" "$B/paranoia.o"
m68k-linux-gnu-objcopy -O binary "$B/paranoiasane.elf" "$B/paranoiasane.img"
END=$(m68k-linux-gnu-nm "$B/paranoiasane.elf" | awk '$3 == "_end" { print $1 }')
m68k-linux-gnu-readelf -rW "$B/paranoiasane.elf" > "$B/relocs.txt"
# Append the absolute-address table that crt0.s applies at startup: a count, then the offsets
python3 - "$B/paranoiasane.img" "$B/relocs.txt" "$END" "$B/paranoiasane.code" <<'EOF'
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
print(f'{len(img)} bytes, {len(offs)} absolute addresses')
EOF
python3 "$K/../mkapp.py" "$B/paranoiasane.code" ParanoiaSANE "$OUT/paranoiasane.bin"
echo "$OUT/paranoiasane.bin"
