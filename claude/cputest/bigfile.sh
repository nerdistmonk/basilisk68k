#!/bin/bash
# bigfile.sh <emulator>: run bigfile.s against a shared folder holding sparse files of
# 100 bytes, 3 GiB and 4 GiB + 10 bytes. Needs Xvfb :77, the AppleBridge host and the
# test user's ab.prefs and system disk.
K=$(cd "$(dirname "$0")" && pwd)
B=/home/macemutest
R=$B/bigfile
mkdir -p $R/Big /tmp/rt-b68k
m68k-linux-gnu-as -m68030 -o $R/t.o "$K/bigfile.s" &&
	m68k-linux-gnu-objcopy -O binary -j .text $R/t.o $R/t.code &&
	python3 "$K/mkapp.py" $R/t.code BIGFILE $R/t.bin || exit 1
truncate -s 100 $R/Big/ok
truncate -s 3G $R/Big/three
truncate -s 4294967306 $R/Big/four
cp --sparse=always $B/bii-hdd/system7-ab.img $R/boot.img
chmod u+w $R/boot.img
HOME=/tmp hmount $R/boot.img >/dev/null && HOME=/tmp hcopy -m $R/t.bin :BIGFILE && HOME=/tmp humount || exit 1
{ grep -vE '^(disk|extfs) ' $B/ab.prefs; echo "disk $R/boot.img"; echo "extfs $R/Big"; } > $R/t.prefs
cp "$1" $R/bin
chmod 755 $R/bin
chown -R macemutest $R /tmp/rt-b68k
n=$(grep -c 'Mac connected' /tmp/ab-host.log)
(cd $B && setsid runuser -u macemutest -- env DISPLAY=:77 HOME=$B/bii-home XDG_RUNTIME_DIR=/tmp/rt-b68k \
	ASAN_OPTIONS=detect_leaks=0 $R/bin --config $R/t.prefs >$R/emu.log 2>&1 &)
for i in $(seq 200); do [ "$(grep -c 'Mac connected' /tmp/ab-host.log)" -gt "$n" ] && break; sleep 2; done
sleep 10
cd /root/ref/AppleBridge-main/host
timeout 60 python3 send_command.py LAUNCH:untitled:BIGFILE | grep -o 'STATUS:.\{1,2\}'
sleep 20
python3 - "$(pgrep -u macemutest -f "config $R/t.prefs" | tail -1)" <<'E'
import struct, sys
pid = int(sys.argv[1])
with open(f'/proc/{pid}/maps') as maps, open(f'/proc/{pid}/mem', 'rb', 0) as mem:
    for line in maps:
        a, b = (int(x, 16) for x in line.split()[0].split('-'))
        if 'rw' not in line.split()[1] or not 32 << 20 <= b - a < 1 << 30:
            continue
        mem.seek(a)
        data = mem.read(b - a)
        i = data.find(b'BIGFTEST')
        if i >= 0:
            print('done' if data[i + 11] else 'NOT FINISHED')
            for n, name in enumerate(('ok (100 bytes)', 'three (3 GiB)', 'four (4 GiB+10)')):
                r = struct.unpack('>iIIIiIi', data[i + 16 + 32 * n:i + 44 + 32 * n])
                print(f'{name:16s} info {r[0]}, length {r[1]}, physical {r[2]:#x}, catalog length {r[3]};'
                      f' open {r[4]}, EOF {r[5]}; open resource fork {r[6]}')
            break
    else:
        print('no results')
E
timeout 60 python3 send_command.py SHUTDOWN | grep -o 'STATUS:.\{1,2\}'
for i in $(seq 90); do pgrep -u macemutest -f "config $R/t.prefs" >/dev/null || break; sleep 2; done
pgrep -u macemutest -f "config $R/t.prefs" >/dev/null && { echo "emulator still running"; exit 1; }
rm -rf $R
