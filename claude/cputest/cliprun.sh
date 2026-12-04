#!/bin/sh
# cliprun.sh <emulator> <label> <x11|wayland>
#   env: ROM (IICI.ROM), MODEL (5), CPU (3), JIT (false), OUT (/tmp/cputest), APP (/tmp/cputest/cliptest.bin)
# Puts known text on the Linux clipboard, boots a copy of system7-fresh.img with
# cliptest in Startup Items on Xvfb :99 or headless sway, checks what GetScrap
# returned, lets the app PutScrap, checks the Linux clipboard, then shuts the
# Mac down from the menu.
[ $# -eq 3 ] || { echo "usage: cliprun.sh <emulator> <label> <x11|wayland>"; exit 2; }
BIN=$1; LABEL=$2; MODE=$3
K=$(cd "$(dirname "$0")" && pwd); OUT=${OUT:-/tmp/cputest}; mkdir -p "$OUT"
ROM=${ROM:-IICI.ROM}; MODEL=${MODEL:-5}; CPU=${CPU:-3}; JIT=${JIT:-false}; APP=${APP:-$OUT/cliptest.bin}
READ="$K/cliptest.py"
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
jit $JIT
jitfpu $JIT
P
chmod 644 /tmp/cputest.prefs

# Mouse and screen helpers for a 640x480 Mac window centred on 1280x1024.
if [ "$MODE" = wayland ]; then
	W=/tmp/cliprun-xdg; rm -rf $W; mkdir -m 700 $W
	printf 'output HEADLESS-1 resolution 1280x1024\ndefault_border none\ndefault_floating_border none\nfor_window [title=".*"] floating enable, border none\n' > $W/sway.conf
	XDG_RUNTIME_DIR=$W WLR_BACKENDS=headless WLR_LIBINPUT_NO_DEVICES=1 WLR_RENDERER=pixman sway -c $W/sway.conf >$OUT/sway-$LABEL.log 2>&1 &
	SPID=$!; for i in $(seq 1 20); do [ -S $W/wayland-1 ] && break; sleep 0.5; done
	chmod 711 $W; chmod 666 $W/wayland-1
	export XDG_RUNTIME_DIR=$W WAYLAND_DISPLAY=wayland-1
	EMUENV="XDG_RUNTIME_DIR=/tmp/runtime-macemutest WAYLAND_DISPLAY=$W/wayland-1 SDL_VIDEO_DRIVER=wayland"
	V=$OUT/vptr-build; mkdir -p $V
	wayland-scanner client-header "$K/wlr-virtual-pointer-unstable-v1.xml" $V/wlr-virtual-pointer-unstable-v1.h
	wayland-scanner private-code "$K/wlr-virtual-pointer-unstable-v1.xml" $V/vp.c
	gcc -O2 -I$V -o $V/vptr "$K/vptr.c" $V/vp.c $(pkg-config --cflags --libs wayland-client) || exit 1
	mkfifo $W/ptr; $V/vptr < $W/ptr > /dev/null 2>&1 &
	VPID=$!; exec 3> $W/ptr
	mmove() { echo "abs $1 $2" >&3; }
	mdown() { echo down >&3; }
	mup() { echo up >&3; }
	shot() { grim "$1"; }
	clip_in() { python3 "$READ" input | wl-copy --foreground > /dev/null 2>&1 & CPID=$!; }
	clip_out() { timeout 5 wl-paste -n > "$1"; }
else
	Xvfb :99 -screen 0 1280x1024x24 >/dev/null 2>&1 &
	XPID=$!; sleep 2
	export DISPLAY=:99
	EMUENV="DISPLAY=:99 XDG_RUNTIME_DIR=/tmp/runtime-macemutest"
	mmove() { xdotool mousemove $1 $2; }
	mdown() { xdotool mousedown 1; }
	mup() { xdotool mouseup 1; }
	shot() { import -window root "$1"; }
	clip_in() { python3 "$READ" input | xclip -quiet -selection clipboard -i > /dev/null 2>&1 & CPID=$!; }
	clip_out() { timeout 5 xclip -selection clipboard -o > "$1"; }
fi
shutdown_mac() {
	for try in 1 2 3 4 5; do
		mmove 550 283; sleep 0.3; mmove 552 281; sleep 0.3
		mdown; sleep 0.3; mmove 553 282; sleep 1
		shot $OUT/menu.png
		m=$(convert $OUT/menu.png -crop 120x110+530+300 -channel R -separate -format '%[fx:mean]' info:)
		if [ "$(echo "$m > 0.8" | bc)" = 1 ]; then
			for y in 300 340 380 400 411; do mmove 568 $y; sleep 0.2; done
			sleep 0.5; mup; echo "Shut Down chosen (try $try)"; return 0
		fi
		mup; sleep 1
	done
	echo "menu did not open"; return 1
}

clip_in
runuser -u macemutest -- env $EMUENV /home/macemutest/b68k/cputest-bin --config /tmp/cputest.prefs > "$OUT/emu-$LABEL.log" 2>&1 &
sleep 3; EPID=$(pgrep -f '^/home/macemutest/b68k/cputest-bin' | head -1); echo "emu pid $EPID"
st=""; for i in $(seq 1 90); do sleep 2; [ -d /proc/$EPID ] || break; st=$(python3 "$READ" $EPID status 2>/dev/null); [ "$st" = DON1 ] && break; done
echo "phase1 status: $st"
rm -f "$OUT/clip-$LABEL.txt"
if [ "$st" = DON1 ]; then
	python3 "$READ" $EPID > "$OUT/res-$LABEL.txt"
	# Wayland only gives the clipboard to a client after input: click the desktop.
	mmove 900 700; sleep 0.3; mdown; sleep 0.3; mup; sleep 0.5
	python3 "$READ" $EPID go
	for i in $(seq 1 15); do sleep 1; [ -d /proc/$EPID ] || break; st=$(python3 "$READ" $EPID status 2>/dev/null); [ "$st" = DON2 ] && break; done
	echo "phase2 status: $st"
	if [ "$st" = DON2 ]; then
		sleep 1; python3 "$READ" $EPID > "$OUT/res-$LABEL.txt"
		clip_out "$OUT/clip-$LABEL.txt"; python3 "$READ" $EPID go
	fi
fi
if [ -d /proc/$EPID ]; then
	sleep 8; shot "$OUT/shot-$LABEL.png"
	for t in 1 2 3 4; do [ -d /proc/$EPID ] || break; shutdown_mac; for i in $(seq 1 60); do [ -d /proc/$EPID ] || break; sleep 1; done; done
	[ -d /proc/$EPID ] && echo "EMULATOR STILL RUNNING pid $EPID" || echo "guest shut down cleanly"
else
	echo "emulator exited during test"; tail -5 "$OUT/emu-$LABEL.log"
fi
kill $CPID 2>/dev/null
if [ -d /proc/$EPID ]; then echo "leaving the display up: guest still running"
elif [ "$MODE" = wayland ]; then exec 3>&-; wait $VPID 2>/dev/null; kill $SPID; wait $SPID 2>/dev/null
else kill $XPID; wait $XPID 2>/dev/null; fi
cat "$OUT/res-$LABEL.txt" 2>/dev/null
[ -f "$OUT/clip-$LABEL.txt" ] && python3 "$READ" host "$OUT/clip-$LABEL.txt"
