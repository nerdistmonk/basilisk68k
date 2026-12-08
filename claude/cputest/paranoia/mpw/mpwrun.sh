#!/bin/sh
# mpwrun.sh <emulator> <label>: build paranoia with MPW 3.5 in the guest, run it, and shut the Mac down.
#   env: ROM, MODEL, CPU, JIT as run.sh; OUT (/tmp/cputest); WAIT (minutes, 20);
#        MPWIMG (/tmp/mpw/mpw.img, the MPW volume made by ndif.py from the user's mpw-gm.img_0.bin);
#        VARIANT: empty for ../paranoia.c with doubles and shim.c (the reviewer's build),
#                 64 for paranoia64.c with shim64.c, pow00 for pow00.c with shim-pow00.c.
# Boots a copy of system7-fresh.img with the launcher (see build.sh) in Startup Items; it starts the
# MPW Shell, whose Startup Items holds build.mpw. Results are copied from the MPW volume to $OUT.
[ $# -eq 2 ] || { echo "usage: mpwrun.sh <emulator> <label>"; exit 2; }
BIN=$1; LABEL=$2; M=$(cd "$(dirname "$0")" && pwd); K=$(cd "$M/../.." && pwd); OUT=${OUT:-/tmp/cputest}; mkdir -p "$OUT"
ROM=${ROM:-IICI.ROM}; MODEL=${MODEL:-5}; CPU=${CPU:-3}; JIT=${JIT:-false}; MPWIMG=${MPWIMG:-/tmp/mpw/mpw.img}
case "$VARIANT" in
	"") SRC="$M/../paranoia.c"; SHIM="$M/shim.c"; DEFS= ;;
	64) SRC="$M/paranoia64.c"; SHIM="$M/shim64.c"; DEFS="-d Extended " ;;
	pow00) SRC="$M/pow00.c"; SHIM="$M/shim-pow00.c"; DEFS= ;;
	*) echo "unknown VARIANT $VARIANT"; exit 2 ;;
esac
[ -f "$OUT/launcher.bin" ] || { echo "no $OUT/launcher.bin: run build.sh first"; exit 2; }
[ -f "$MPWIMG" ] || { echo "no $MPWIMG: run ndif.py first"; exit 2; }
mac() { iconv -f UTF-8 -t MACINTOSH "$1" | tr '\n' '\r'; }
IMG=/home/macemutest/bii-hdd/cputest-run.img; MIMG=/home/macemutest/bii-hdd/mpw-run.img
cp /home/macemutest/bii-hdd/system7-fresh.img $IMG && cp "$MPWIMG" $MIMG && chown macemutest: $IMG $MIMG
hmount $IMG >/dev/null && (hmkdir ":System Folder:Startup Items" 2>/dev/null; hcopy -m "$OUT/launcher.bin" ":System Folder:Startup Items:"); humount >/dev/null
T=$(mktemp -d)
mac "$SRC" > "$T/paranoia.c"; mac "$SHIM" > "$T/shim.c"
sed "s/@DEFS@/$DEFS/" "$M/build.mpw" > "$T/build.utf8"; mac "$T/build.utf8" > "$T/build.mpw"
hmount $MIMG >/dev/null && hmkdir ":MPW-GM:Paranoia" && for f in paranoia.c shim.c; do
	hcopy -r "$T/$f" ":MPW-GM:Paranoia:$f" && hattrib -t TEXT -c 'MPS ' ":MPW-GM:Paranoia:$f"; done
hcopy -r "$T/build.mpw" ":MPW-GM:MPW:Startup Items:Build Paranoia" && hattrib -t TEXT -c 'MPS ' ":MPW-GM:MPW:Startup Items:Build Paranoia"
humount >/dev/null; rm -r "$T"
cp "$BIN" /home/macemutest/b68k/cputest-bin && chown macemutest: /home/macemutest/b68k/cputest-bin
cat > /tmp/cputest.prefs <<P
rom /home/macemutest/roms/$ROM
disk $IMG
disk $MIMG
ramsize 67108864
modelid $MODEL
cpu $CPU
fpu true
screen win/640/480
nogui true
nocdrom true
nosound true
ignoresegv true
jit $JIT
jitfpu $JIT
P
chmod 644 /tmp/cputest.prefs
Xvfb :99 -screen 0 1280x1024x24 >/dev/null 2>&1 &
XPID=$!; sleep 2
runuser -u macemutest -- env DISPLAY=:99 HOME=/home/macemutest/bii-home XDG_RUNTIME_DIR=/tmp/runtime-macemutest /home/macemutest/b68k/cputest-bin --config /tmp/cputest.prefs > "$OUT/emu-$LABEL.log" 2>&1 &
sleep 3; EPID=$(pgrep -f '^/home/macemutest/b68k/cputest-bin' | head -1); echo "emu pid $EPID"
# build.mpw echoes the marker built from two parts, so the script text itself does not match.
# A whole run can take only a few seconds; build.mpw keeps MPW up 5 s after the echo, then it quits.
st=running; n=0
while [ $n -lt $(( ${WAIT:-20} * 30 )) ]; do
	sleep 2; n=$((n+1)); [ -d /proc/$EPID ] || break
	st=$(python3 "$M/guest.py" $EPID has B68KMPWDONE); [ $n = 3 ] && python3 "$M/guest.py" $EPID launch; [ "$st" = done ] && break
	[ $((n % 30)) = 0 ] && DISPLAY=:99 import -window root "$OUT/shot-$LABEL.png"
done
echo "status after $((n*2)) s: $st"
if [ "$st" = done ] && [ -d /proc/$EPID ]; then
	sleep 15; DISPLAY=:99 import -window root "$OUT/shot-$LABEL.png"
	for t in 1 2 3 4; do [ -d /proc/$EPID ] || break; sh "$K/mac_shutdown.sh"; for i in $(seq 1 60); do [ -d /proc/$EPID ] || break; sleep 1; done; done
fi
# Never kill the guest: it would damage the disk images. Shut it down from the Special menu by hand.
if [ -d /proc/$EPID ]; then echo "EMULATOR STILL RUNNING pid $EPID (Xvfb $XPID left up)"; exit 1; fi
echo "guest shut down cleanly"; kill $XPID; wait $XPID 2>/dev/null
hmount $MIMG >/dev/null && for f in build.log paranoia.out; do
	hcopy -r ":MPW-GM:Paranoia:$f" - 2>/dev/null | tr '\r' '\n' | iconv -f MACINTOSH -t UTF-8 > "$OUT/$f-$LABEL.txt"; done
hcopy -r ":MPW-GM:MPW:Worksheet" - 2>/dev/null | tr '\r' '\n' | iconv -f MACINTOSH -t UTF-8 | tail -c 4000 > "$OUT/worksheet-$LABEL.txt"; humount >/dev/null
echo "== worksheet (tail)"; tail -40 "$OUT/worksheet-$LABEL.txt"; echo "== build.log"; cat "$OUT/build.log-$LABEL.txt"; echo "== paranoia.out (tail)"; tail -15 "$OUT/paranoia.out-$LABEL.txt"
