#!/bin/sh
# swrun.sh <emulator> <disk.img> <label>
#   env: ROM (Q650.ROM), MODEL (14), CPU (4), JIT (true), JITFPU (same as JIT),
#        LAZY (jitlazyflush, unset: the default), OUT (/tmp/cputest),
#        BOOT (60: seconds to wait for the Finder), PRINTY (525), SHUTY (391)
# Prints from the Finder to a fake StyleWriter (fakesw.py) on the Printer port.
# The disk must be a System 7 disk with a StyleWriter desktop printer chosen on
# the Printer Port and the Finder's desktop active at boot, such as the user's
# StyleWriter II test disk (their upload test.bz2, 2026-12-08; not in the repo).
# File > Print Desktop... is at PRINTY and Special > Shut Down at SHUTY (screen
# y, 640x480 Mac screen centred on a 1280x1024 Xvfb :99); other disks may need
# other values. Boots a copy of the disk; the original is never written.
# Result: PASS (the driver sent page data), FAIL (it stopped after sending "A",
# the 2026-12-08 JIT bug) or UNKNOWN. After a PASS the Mac is shut down from
# the menu. After a FAIL the Mac is usually frozen and the emulator is left
# running: stop it, Xvfb, socat and fakesw.py by the PIDs printed.
[ $# -eq 3 ] || { echo "usage: swrun.sh <emulator> <disk.img> <label>"; exit 2; }
BIN=$1; DISK=$2; LABEL=$3
K=$(cd "$(dirname "$0")" && pwd); OUT=${OUT:-/tmp/cputest}; mkdir -p "$OUT"
ROM=${ROM:-Q650.ROM}; MODEL=${MODEL:-14}; CPU=${CPU:-4}; JIT=${JIT:-true}; JITFPU=${JITFPU:-$JIT}
PRINTY=${PRINTY:-525}; SHUTY=${SHUTY:-391}
if pgrep -f '^/home/macemutest/b68k/swrun-bin' >/dev/null; then echo "an swrun emulator is still running"; exit 1; fi
IMG=/home/macemutest/bii-hdd/swrun.img
cp "$DISK" $IMG && chown macemutest: $IMG
cp "$BIN" /home/macemutest/b68k/swrun-bin && chown macemutest: /home/macemutest/b68k/swrun-bin
cat > /tmp/swrun.prefs <<P
rom /home/macemutest/roms/$ROM
disk $IMG
ramsize 67108864
modelid $MODEL
cpu $CPU
fpu true
screen win/640/480
nogui true
nocdrom true
nosound true
jit $JIT
jitfpu $JITFPU
${LAZY:+jitlazyflush $LAZY}
serialb /tmp/swA
P
chmod 644 /tmp/swrun.prefs
socat pty,raw,echo=0,link=/tmp/swA,user=macemutest,mode=600 pty,raw,echo=0,link=/tmp/swB 2>/dev/null &
SPID=$!; sleep 1
python3 "$K/fakesw.py" /tmp/swB "$OUT/fakesw-$LABEL.log" &
FPID=$!
Xvfb :99 -screen 0 1280x1024x24 >/dev/null 2>&1 &
XPID=$!; sleep 2
runuser -u macemutest -- env DISPLAY=:99 HOME=/home/macemutest/bii-home XDG_RUNTIME_DIR=/tmp/runtime-macemutest /home/macemutest/b68k/swrun-bin --config /tmp/swrun.prefs > "$OUT/emu-sw-$LABEL.log" 2>&1 &
sleep 3; EPID=$(pgrep -f '^/home/macemutest/b68k/swrun-bin' | head -1); echo "emu pid $EPID"
sleep ${BOOT:-60}
export DISPLAY=:99
# The first click after boot only focuses the window
xdotool mousemove 700 700; sleep 0.4; xdotool click 1; sleep 1.5
xdotool mousemove 371 281; sleep 0.3; xdotool mousemove 373 281; sleep 0.3; xdotool mousedown 1; sleep 0.3; xdotool mousemove 374 282; sleep 1.5
for y in 320 400 480 $((PRINTY - 7)) $PRINTY; do xdotool mousemove 410 $y; sleep 0.2; done; sleep 0.5; xdotool mouseup 1; sleep 6
xdotool key Return; sleep 35
import -window root -crop 640x480+320+272 +repage "$OUT/shot-sw-$LABEL.png"
if grep -q "recv b'R" "$OUT/fakesw-$LABEL.log"; then
	echo "RESULT PASS (page data sent)"
	xdotool key Return; sleep 2; xdotool key super+period; sleep 1; xdotool key alt+period; sleep 12
	xdotool mousemove 700 700; sleep 0.4; xdotool click 1; sleep 1.5
	for try in 1 2 3 4 5; do
		xdotool mousemove 550 283; sleep 0.3; xdotool mousemove 552 281; sleep 0.3
		xdotool mousedown 1; sleep 0.3; xdotool mousemove 553 282; sleep 1.5
		m=$(import -window root png:- | convert - -crop 120x90+525+295 +repage -format '%[fx:mean]' info:)
		if [ "$(echo "$m > 0.6" | bc)" = 1 ]; then
			for y in 300 340 $((SHUTY - 20)) $((SHUTY - 3)) $SHUTY; do xdotool mousemove 568 $y; sleep 0.2; done
			sleep 0.5; xdotool mouseup 1; break
		fi
		xdotool mouseup 1; sleep 1
	done
	for i in $(seq 1 60); do [ -d /proc/$EPID ] || break; sleep 1; done
elif grep -q "recv b'A'" "$OUT/fakesw-$LABEL.log"; then
	echo "RESULT FAIL (stopped after A)"
else
	echo "RESULT UNKNOWN (see $OUT/fakesw-$LABEL.log and $OUT/shot-sw-$LABEL.png)"
fi
if [ -d /proc/$EPID ]; then
	echo "emulator still running: stop pids $EPID (emulator) $XPID (Xvfb) $SPID (socat) $FPID (fakesw.py)"
else
	echo "guest shut down cleanly"
	kill $FPID $SPID $XPID; wait $XPID 2>/dev/null
fi
