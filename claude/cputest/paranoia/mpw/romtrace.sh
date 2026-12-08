#!/bin/sh
# romtrace.sh <emulator> <label> <app.bin> <reader.py>: trace the FPU operations of ROM code called by
# b2dtest.bin (with b2dread.py) or powtest.bin (with powread.py), then shut the Mac down from the menu.
#   env: ROM, MODEL, CPU as run.sh (JIT is off: the trace breaks in the interpreter); OUT (/tmp/cputest);
#        LO, HI: guest PC range to trace (default 0x4070000-0x4080000, the IIci's Pack4 and Pack5).
# The app sets status WAIT and waits; gdb attaches, the reader writes GO!!, and gdb logs every
# fpuop_arithmetic call from the range (opcode, extension word, PC, then the fpu struct) to
# $OUT/trace-<label>.txt until the app's end marker, fmove.l #0x12345678,fpiar. Read the trace with
# dec.py and check.py. The emulator must not be stripped.
[ $# -eq 4 ] || { echo "usage: romtrace.sh <emulator> <label> <app.bin> <reader.py>"; exit 2; }
BIN=$1; LABEL=$2; APP=$3; READ=$4; K=$(cd "$(dirname "$0")/../.." && pwd); OUT=${OUT:-/tmp/cputest}; mkdir -p "$OUT"
ROM=${ROM:-IICI.ROM}; MODEL=${MODEL:-5}; CPU=${CPU:-3}; LO=${LO:-0x4070000}; HI=${HI:-0x4080000}
IMG=/home/macemutest/bii-hdd/cputest-run.img
cp /home/macemutest/bii-hdd/system7-fresh.img $IMG && chown macemutest: $IMG
hmount $IMG >/dev/null && (hmkdir ":System Folder:Startup Items" 2>/dev/null; hcopy -m "$APP" ":System Folder:Startup Items:") ; humount >/dev/null
cp "$BIN" /home/macemutest/b68k/cputest-bin && chown macemutest: /home/macemutest/b68k/cputest-bin
cat > /tmp/cputest.prefs <<P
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
ignoresegv true
jit false
jitfpu false
P
chmod 644 /tmp/cputest.prefs
# guest PC = regs.pc_p (offset 72) - MEMBaseDiff; the PC printed is the opcode's address
cat > "$OUT/trace-$LABEL.gdb" <<G
set pagination off
set confirm off
set height 0
set \$pcp = (unsigned long *)((char *)&regs + 72)
set \$mbd = (unsigned long *)&MEMBaseDiff
break fpuop_arithmetic if (*\$pcp - *\$mbd) >= $LO && (*\$pcp - *\$mbd) < $HI
commands
silent
printf "OP %04x %04x pc %08lx\n", \$rdi & 0xffff, \$rsi & 0xffff, *\$pcp - *\$mbd - 4
x/24gx &fpu
continue
end
break fpuop_arithmetic if (\$rsi & 0xffff) == 0x8400 && (\$rdi & 0xffff) == 0xf23c
commands
silent
printf "END MARKER\n"
detach
quit
end
continue
G
Xvfb :99 -screen 0 1280x1024x24 >/dev/null 2>&1 &
XPID=$!; sleep 2
runuser -u macemutest -- env DISPLAY=:99 HOME=/home/macemutest/bii-home XDG_RUNTIME_DIR=/tmp/runtime-macemutest /home/macemutest/b68k/cputest-bin --config /tmp/cputest.prefs > "$OUT/emu-$LABEL.log" 2>&1 &
sleep 3; EPID=$(pgrep -f '^/home/macemutest/b68k/cputest-bin' | head -1); echo "emu pid $EPID"
st=""; for i in $(seq 1 60); do sleep 2; st=$(python3 "$READ" $EPID status 2>/dev/null); [ "$st" = WAIT ] && break; done
echo "status: $st"
if [ "$st" = WAIT ]; then
	gdb -q -batch -p $EPID -x "$OUT/trace-$LABEL.gdb" > "$OUT/trace-$LABEL.txt" 2>&1 &
	GPID=$!; sleep 5; python3 "$READ" $EPID go
	for i in $(seq 1 120); do sleep 1; [ -d /proc/$GPID ] || break; done
	[ -d /proc/$GPID ] && echo "GDB STILL ATTACHED pid $GPID" || echo "gdb detached"
	for i in $(seq 1 30); do sleep 1; st=$(python3 "$READ" $EPID status 2>/dev/null); [ "$st" = DON1 ] && break; done
	echo "status: $st"; python3 "$READ" $EPID > "$OUT/res-$LABEL.txt"; python3 "$READ" $EPID go
fi
sleep 8
for t in 1 2 3 4; do [ -d /proc/$EPID ] || break; sh "$K/mac_shutdown.sh"; for i in $(seq 1 60); do [ -d /proc/$EPID ] || break; sleep 1; done; done
[ -d /proc/$EPID ] && echo "EMULATOR STILL RUNNING pid $EPID (Xvfb left up)" || { echo "guest shut down cleanly"; kill $XPID; wait $XPID 2>/dev/null; }
cat "$OUT/res-$LABEL.txt" 2>/dev/null
