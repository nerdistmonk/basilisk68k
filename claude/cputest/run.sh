#!/bin/sh
# run.sh <emulator> <label> <app.bin> <reader.py>
#   env: ROM (IICI.ROM), MODEL (5), CPU (3), JIT (false), OUT (/tmp/cputest),
#        WAIT (90: checks, 2 s apart, before giving up), ABORT (set: if the app is not done by then,
#        ask it to stop with the reader's "abort" mode, so the Mac can still be shut down),
#        JITBL (jitblacklist pref: opcode ranges kept out of the JIT, e.g. "d000-dfff,e000-efff"),
#        SERIALA (seriala pref: the Modem port), STRACE (file the emulator's user can write,
#        e.g. /tmp/strace.txt: run it under strace, logging its ioctl and process calls,
#        for the serial port's terminal settings and child processes),
#        CDROM (set, even empty: CD driver on, with a "cdrom" pref for each comma-separated
#        item; unset: nocdrom), FAKECD (path of fakecd.so: preload the fake CD drive, passing
#        on every FAKECD_* variable; see fakecd.c), STRACE_TRACE (strace -e list, default
#        the one above), SOUND (set: sound on), EMUENV (extra VAR=value words for the
#        emulator's environment, e.g. SDL_AUDIO_DRIVER=disk SDL_AUDIO_DISK_OUTPUT_FILE=/tmp/x.raw),
#        EMUPRE (command words put before the emulator, e.g. a sanitizer's library settings),
#        EXTRAPREFS (more prefs lines, separated by ";")
# Boots a copy of system7-fresh.img with the app in Startup Items on Xvfb :99,
# reads the results from emulator memory, then shuts the Mac down from the menu.
[ $# -eq 4 ] || { echo "usage: run.sh <emulator> <label> <app.bin> <reader.py>"; exit 2; }
BIN=$1; LABEL=$2; APP=$3; READ=$4
K=$(cd "$(dirname "$0")" && pwd); OUT=${OUT:-/tmp/cputest}; mkdir -p "$OUT"
ROM=${ROM:-IICI.ROM}; MODEL=${MODEL:-5}; CPU=${CPU:-3}; JIT=${JIT:-false}
IMG=/home/macemutest/bii-hdd/cputest-run.img
cp /home/macemutest/bii-hdd/system7-fresh.img $IMG && chown macemutest: $IMG
hmount $IMG >/dev/null && (hmkdir ":System Folder:Startup Items" 2>/dev/null; hcopy -m "$APP" ":System Folder:Startup Items:") ; humount >/dev/null
cp "$BIN" /home/macemutest/b68k/cputest-bin && chown macemutest: /home/macemutest/b68k/cputest-bin
if [ -n "${CDROM+x}" ]; then CDLINES="nocdrom false"; for c in $(echo "$CDROM" | tr , ' '); do CDLINES="$CDLINES
cdrom $c"; done; else CDLINES="nocdrom true"; fi
NOSOUND=true; [ -n "$SOUND" ] && NOSOUND=false
cat > /tmp/cputest.prefs <<P
rom /home/macemutest/roms/$ROM
disk $IMG
ramsize 67108864
modelid $MODEL
cpu $CPU
fpu true
screen win/640/480
nogui true
$CDLINES
nosound $NOSOUND
ignoresegv true
jit $JIT
jitfpu $JIT
${JITBL:+jitblacklist $JITBL}
${SERIALA:+seriala $SERIALA}
$(printf '%s' "$EXTRAPREFS" | tr ';' '\n')
P
chmod 644 /tmp/cputest.prefs
Xvfb :99 -screen 0 1280x1024x24 >/dev/null 2>&1 &
XPID=$!; sleep 2
TRACE=; [ -n "$STRACE" ] && TRACE="strace -f -v -tt -T -e trace=${STRACE_TRACE:-ioctl,clone,clone3,fork,vfork,execve,wait4,kill} -o $STRACE"
PRE=; [ -n "$FAKECD" ] && PRE="LD_PRELOAD=$FAKECD $(env | grep '^FAKECD_' | tr '\n' ' ')"
runuser -u macemutest -- env DISPLAY=:99 HOME=/home/macemutest/bii-home XDG_RUNTIME_DIR=/tmp/runtime-macemutest $EMUENV $PRE $TRACE $EMUPRE /home/macemutest/b68k/cputest-bin --config /tmp/cputest.prefs > "$OUT/emu-$LABEL.log" 2>&1 &
sleep 3; EPID=$(pgrep -f '^/home/macemutest/b68k/cputest-bin' | head -1); echo "emu pid $EPID"
st=""; for i in $(seq 1 ${WAIT:-90}); do sleep 2; [ -d /proc/$EPID ] || break; st=$(python3 "$READ" $EPID status 2>/dev/null); [ "$st" = DON1 ] && break; done
if [ "$st" != DON1 ] && [ -n "$ABORT" ] && [ -d /proc/$EPID ]; then
  echo "not done after the wait, status: $st; asking the app to stop"; python3 "$READ" $EPID abort
  for i in $(seq 1 30); do sleep 1; [ -d /proc/$EPID ] || break; st=$(python3 "$READ" $EPID status 2>/dev/null); [ "$st" = DON1 ] && break; done
fi
echo "phase1 status: $st"
if [ "$st" = DON1 ]; then
  python3 "$READ" $EPID > "$OUT/res-$LABEL.txt"; python3 "$READ" $EPID go
  # cputest has a second phase (the DIVS checks) that ends with DON2.
  for i in $(seq 1 15); do sleep 1; [ -d /proc/$EPID ] || break; st=$(python3 "$READ" $EPID status 2>/dev/null); [ "$st" = DON2 ] && break; done
  if [ "$st" = DON2 ]; then echo "phase2 status: $st"; python3 "$READ" $EPID > "$OUT/res-$LABEL.txt"; python3 "$READ" $EPID go; fi
fi
if [ -d /proc/$EPID ]; then
  sleep 8; DISPLAY=:99 import -window root "$OUT/shot-$LABEL.png"
  for t in 1 2 3 4; do [ -d /proc/$EPID ] || break; sh "$K/mac_shutdown.sh"; for i in $(seq 1 60); do [ -d /proc/$EPID ] || break; sleep 1; done; done
  [ -d /proc/$EPID ] && echo "EMULATOR STILL RUNNING pid $EPID" || echo "guest shut down cleanly"
else
  echo "emulator exited during test"; tail -5 "$OUT/emu-$LABEL.log"
fi
[ -d /proc/$EPID ] && echo "leaving Xvfb up: guest still running" || { kill $XPID; wait $XPID 2>/dev/null; }
cat "$OUT/res-$LABEL.txt" 2>/dev/null
