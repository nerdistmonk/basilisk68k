#!/bin/bash
# movestest.sh <emulator> [jit: false|true]: run movestest.s in the Mac and check the results.
# Needs Xvfb :77, the AppleBridge host, and the test user's ab.prefs and system disk.
K=$(cd "$(dirname "$0")" && pwd)
B=/home/macemutest
R=$B/moves
mkdir -p $R /tmp/rt-b68k
m68k-linux-gnu-as -m68030 -o $R/moves.o "$K/movestest.s" &&
	m68k-linux-gnu-objcopy -O binary -j .text $R/moves.o $R/moves.code &&
	python3 "$K/mkapp.py" $R/moves.code MOVES $R/moves.bin || exit 1
cp --sparse=always $B/bii-hdd/system7-ab.img $R/boot.img
chmod u+w $R/boot.img
HOME=/tmp hmount $R/boot.img >/dev/null && HOME=/tmp hcopy -m $R/moves.bin :MOVES && HOME=/tmp humount || exit 1
{ grep -v '^disk ' $B/ab.prefs; echo "disk $R/boot.img"; echo "jit ${2:-false}"; echo "jitfpu ${2:-false}"; } > $R/moves.prefs
cp "$1" $R/bin
chmod 755 $R/bin
chown -R macemutest $R /tmp/rt-b68k
n=$(grep -c 'Mac connected' /tmp/ab-host.log)
(cd $B && setsid runuser -u macemutest -- env DISPLAY=:77 HOME=$B/bii-home XDG_RUNTIME_DIR=/tmp/rt-b68k \
	$R/bin --config $R/moves.prefs >$R/emu.log 2>&1 &)
for i in $(seq 90); do [ "$(grep -c 'Mac connected' /tmp/ab-host.log)" -gt "$n" ] && break; sleep 2; done
sleep 8
cd /root/ref/AppleBridge-main/host
timeout 60 python3 send_command.py LAUNCH:untitled:MOVES | grep -o 'STATUS:.\{1,2\}'
sleep 10
python3 - "$(pgrep -u macemutest -f "config $R/moves.prefs" | tail -1)" <<'E'
import struct, sys
pid = int(sys.argv[1])
with open(f'/proc/{pid}/maps') as maps, open(f'/proc/{pid}/mem', 'rb', 0) as mem:
    for line in maps:
        a, b = (int(x, 16) for x in line.split()[0].split('-'))
        if 'rw' not in line.split()[1] or b - a < 32 << 20:
            continue
        mem.seek(a)
        data = mem.read(b - a)
        i = data.find(b'MOVSTEST')
        if i >= 0:
            r = struct.unpack('>6I', data[i + 8:i + 32])
            for n, (name, want) in enumerate((('(d16,An) read', 0x1234), ('(d8,An,Xn) read', 0xbeef),
                                              ('(d16,An) write', 0x5a5a))):
                got, after = r[2 * n], r[2 * n + 1]
                print('ok ' if (got, after) == (want, 1) else 'BAD', f'{name:18s} got {got:#06x} want {want:#06x},',
                      'next instruction', 'ran' if after else 'SKIPPED')
            break
    else:
        print('no results: the test did not finish')
E
timeout 60 python3 send_command.py SHUTDOWN | grep -o 'STATUS:.\{1,2\}'
for i in $(seq 60); do pgrep -u macemutest -f "config $R/moves.prefs" >/dev/null || break; sleep 2; done
pgrep -u macemutest -f "config $R/moves.prefs" >/dev/null && { echo "emulator still running"; exit 1; }
rm -rf $R
