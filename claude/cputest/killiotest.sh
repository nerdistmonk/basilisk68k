#!/bin/bash
# killiotest.sh <emulator>: run killiotest.s. If the emulator freezes in KillIO, print
# where with gdb and release it, so the Mac can still be shut down (needs a build with
# symbols for that). Needs Xvfb :77, the AppleBridge host and the test user's disk.
K=$(cd "$(dirname "$0")" && pwd)
B=/home/macemutest
R=$B/killio
mkdir -p $R /tmp/rt-b68k
m68k-linux-gnu-as -m68030 -o $R/t.o "$K/killiotest.s" &&
	m68k-linux-gnu-objcopy -O binary -j .text $R/t.o $R/t.code &&
	python3 "$K/mkapp.py" $R/t.code KILLIO $R/t.bin || exit 1
cp --sparse=always $B/bii-hdd/system7-ab.img $R/boot.img
chmod u+w $R/boot.img
HOME=/tmp hmount $R/boot.img >/dev/null && HOME=/tmp hcopy -m $R/t.bin :KILLIO && HOME=/tmp humount || exit 1
{ grep -v '^disk ' $B/ab.prefs; echo "disk $R/boot.img"; echo "seriala |yes"; } > $R/t.prefs
cp "$1" $R/bin
chmod 755 $R/bin
chown -R macemutest $R /tmp/rt-b68k
n=$(grep -c 'Mac connected' /tmp/ab-host.log)
(cd $B && setsid runuser -u macemutest -- env DISPLAY=:77 HOME=$B/bii-home XDG_RUNTIME_DIR=/tmp/rt-b68k \
	ASAN_OPTIONS=detect_leaks=0 $R/bin --config $R/t.prefs >$R/emu.log 2>&1 &)
for i in $(seq 200); do [ "$(grep -c 'Mac connected' /tmp/ab-host.log)" -gt "$n" ] && break; sleep 2; done
sleep 10
cd /root/ref/AppleBridge-main/host
timeout 60 python3 send_command.py LAUNCH:untitled:KILLIO | grep -o 'STATUS:.\{1,2\}'
sleep 40
pid=$(pgrep -u macemutest -f "config $R/t.prefs" | tail -1)
results() {
	python3 - $pid <<'E'
import struct, sys
pid = int(sys.argv[1])
with open(f'/proc/{pid}/maps') as maps, open(f'/proc/{pid}/mem', 'rb', 0) as mem:
    for line in maps:
        a, b = (int(x, 16) for x in line.split()[0].split('-'))
        if 'rw' not in line.split()[1] or not 32 << 20 <= b - a < 1 << 30:
            continue
        mem.seek(a)
        data = mem.read(b - a)
        i = data.find(b'KILLTEST')
        if i >= 0:
            stage, *r = struct.unpack('>I6i', data[i + 8:i + 36])
            print(f'stage {stage}, read: cancelled {r[0]}, later {r[1]} count {r[2]};'
                  f' write: cancelled {r[3]}, later {r[4]} count {r[5]}')
            break
    else:
        print('no results')
E
}
out=$(results)
echo "$out"
case $out in
"stage 1,"*)
	echo "FROZEN in KillIO; backtrace of the CPU thread:"
	gdb -batch -p $pid -ex 'thread 1' -ex 'bt 6' -ex 'frame function XSERDPort::control' \
		-ex 'print read_pending' -ex 'print write_pending' \
		-ex 'set var read_pending = false' -ex 'set var write_pending = false' 2>&1 |
		grep -E '^#|^\$' | cut -c1-150
	sleep 20
	echo "after releasing: $(results)" ;;
esac
timeout 90 python3 send_command.py SHUTDOWN | grep -o 'STATUS:.\{1,2\}'
for i in $(seq 90); do pgrep -u macemutest -f "config $R/t.prefs" >/dev/null || break; sleep 2; done
pgrep -u macemutest -f "config $R/t.prefs" >/dev/null && { echo "emulator still running"; exit 1; }
rm -rf $R
