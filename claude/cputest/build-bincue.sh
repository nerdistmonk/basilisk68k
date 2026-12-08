#!/bin/sh
# build-bincue.sh [out dir]: bin/cue test images (default /tmp/fakecd), from the fake drive's
# disc (run build-fakecd.sh first): mixed.bin, a MODE1/2352 data track (the HFS volume
# "FakeCD") then, after a 2 s gap (INDEX 00), the three tone tracks of fakecd-audio.raw.
# Same layout as the fake drive: track 2 at file frame 2198, 3 at 3698, 4 at 5198, end 6698.
#   mixed.cue        as rippers write them: REM, PERFORMER and TITLE first, FLAGS DCP, CRLF
#   mixed-plain.cue  FILE first, no FLAGS, LF only
#   noTrack.cue      a FILE line and no TRACK
#   pregap.cue       audio only, fakecd-audio.raw as is (tracks 1-3 at file frames 0, 1500, 3000),
#                    with PREGAP 00:02:00 on track 2: silence that is not in the file. Correct
#                    TOC: 1 at 00:02:00, 2 at 00:24:00, 3 at 00:44:00, lead-out 01:04:00.
set -e
OUT=${1:-/tmp/fakecd}
[ -f "$OUT/fakecd-data.hfs" ] && [ -f "$OUT/fakecd-audio.raw" ] || { echo "run build-fakecd.sh first"; exit 1; }
python3 - "$OUT" <<'P'
import os, sys
out = sys.argv[1]
data = open(os.path.join(out, 'fakecd-data.hfs'), 'rb').read()
audio = open(os.path.join(out, 'fakecd-audio.raw'), 'rb').read()
bcd = lambda v: (v // 10) << 4 | v % 10
with open(os.path.join(out, 'mixed.bin'), 'wb') as f:
    for lba in range(len(data) // 2048):
        a = lba + 150
        hdr = b'\0' + b'\xff' * 10 + b'\0' + bytes((bcd(a // 4500), bcd(a // 75 % 60), bcd(a % 75), 1))
        f.write(hdr + data[lba * 2048:(lba + 1) * 2048] + b'\0' * 288)
    f.write(b'\0' * 2352 * 150)
    f.write(audio)
def cue(name, text, crlf):
    open(os.path.join(out, name), 'wb').write(text.replace('\n', '\r\n' if crlf else '\n').encode())
tracks = '''  TRACK 01 MODE1/2352
    INDEX 01 00:00:00
  TRACK 02 AUDIO
%s    INDEX 00 00:27:23
    INDEX 01 00:29:23
  TRACK 03 AUDIO
%s    INDEX 01 00:49:23
  TRACK 04 AUDIO
%s    INDEX 01 01:09:23
'''
cue('mixed.cue', 'REM GENRE Test\nREM COMMENT "build-bincue.sh"\nPERFORMER "Basilisk68k"\nTITLE "FakeCD"\nFILE "mixed.bin" BINARY\n'
    + tracks % (('    FLAGS DCP\n',) * 3) + '\n', True)
cue('mixed-plain.cue', 'FILE "mixed.bin" BINARY\n' + tracks % ('', '', ''), False)
cue('noTrack.cue', 'FILE "mixed.bin" BINARY\n', False)
cue('pregap.cue', 'FILE "fakecd-audio.raw" BINARY\n  TRACK 01 AUDIO\n    INDEX 01 00:00:00\n'
    '  TRACK 02 AUDIO\n    PREGAP 00:02:00\n    INDEX 01 00:20:00\n  TRACK 03 AUDIO\n    INDEX 01 00:40:00\n', False)
P
chmod 644 "$OUT"/mixed.bin "$OUT"/*.cue
ls -l "$OUT"/mixed.bin "$OUT"/*.cue
