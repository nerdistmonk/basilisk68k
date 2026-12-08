#!/bin/sh
# build-fakecd.sh [out dir]: build the fake CD drive (fakecd.so) and a test disc in the
# out dir (default /tmp/fakecd): fakecd-data.hfs (a 4 MB HFS volume "FakeCD" holding one
# text file) and fakecd-audio.raw (three 20 s tracks of tones, 441, 882 and 1323 Hz, left
# channel only on track 3, so a capture shows which track played and the channel order).
# Track lengths for FAKECD_TRACKS: 1500,1500,1500.
set -e
K=$(cd "$(dirname "$0")" && pwd); OUT=${1:-/tmp/fakecd}
mkdir -p "$OUT"
${CC:-/opt/gcc-16.2.0/bin/gcc} -O2 -Wall -Wextra -shared -fPIC -o "$OUT/fakecd.so" "$K/fakecd.c"
rm -f "$OUT/fakecd-data.hfs"
dd if=/dev/zero of="$OUT/fakecd-data.hfs" bs=1024 count=4096 status=none
hformat -l FakeCD "$OUT/fakecd-data.hfs" >/dev/null
printf 'fake CD data track\r' > "$OUT/readme.txt"
hmount "$OUT/fakecd-data.hfs" >/dev/null && hcopy -t "$OUT/readme.txt" ":Read Me" && humount >/dev/null
rm -f "$OUT/readme.txt"
python3 - "$OUT/fakecd-audio.raw" <<'P'
import math, struct, sys
out = open(sys.argv[1], 'wb')
for hz, right in ((441, 1), (882, 1), (1323, 0)):
    # one continuous tone for the whole track (20 s)
    w = 2 * math.pi * hz / 44100
    out.write(b''.join(struct.pack('<hh', v, v if right else 0)
                       for v in (int(12000 * math.sin(w * n)) for n in range(588 * 1500))))
P
chmod 644 "$OUT"/*
echo "$OUT/fakecd.so $OUT/fakecd-data.hfs $OUT/fakecd-audio.raw"
