# basilisk68k plan

This file lists open items only. Finished work is in `completed.md`.

Basilisk68k (68k) is the only emulator in this repo. It is Linux x86_64 only, built with GCC and CMake, and uses SDL3 and Dear ImGui (vendored in `src/imgui`).

## Status

- Version 2.4 is released: tag `v2.4` at `efd71093`, the Latest GitHub release (2026-12-05). Earlier releases: `v2.2` (`5f30c44e`, 2026-12-04) and `v2.0` (`7fcf9488`, 2026-12-03). The source is now version 2.6 (`src/core/version.h`, `src/Unix/CMakeLists.txt`), not yet tagged or released. The work since the tag (the TUN/TAP rework and the fixes from the first outside review) is not released yet.
- The last code change is the TAP MAC Address pref and Ports tab renames (2026-12-08, see `completed.md`), after `af906cda` (`jitblacklist` commas and the FLAGGEN init typo), the JIT flag fixes `9ab899d2` and `192b88ea` and the TUN/TAP rework `a63929f8`.
- Supported machines: the IIci ROM as `modelid 5` (68030 with FPU) and the Quadra 650 ROM as `modelid 14` (68040). The settings window calls them "Mac IICI (System 7.0+)" and "Quadra 650 (System 7.5+)". `modelid 14` is the Quadra 900's ID, so Mac OS identifies it as a Quadra 900 (Gestalt machine type 20).
- The Quadra 900 ROM is dropped by the user's choice (see `completed.md`, Closed by decision). Do not spend time on it.

## Resume

1. `cd /root/basilisk68k && git status && git log --oneline -15`.
2. Read Working rules, Open decisions and Open items.
3. Ask the open decisions one at a time, in the reply text, not with `ask_user` (the user cannot see text written before an `ask_user` prompt). Explain each one first. Do not start any behaviour change before an answer.
4. To build and run, follow Environment.

`plan.md` is the durable record. Session checkpoints are not in the repo and may not exist in a new session.

## Open decisions

None.

## Open items

- **Extra monitors (revived 2026-12-08).** Dropped on 2026-12-04 (`completed.md`, Closed by decision) because it meant reworking the SDL3 video code. Revived as a bolt-on that leaves the main window code alone.
  - User's design: a "Monitors: 1, 2 or 3" dropdown in the video tab (replaces the earlier "Second Monitor" toggle, user 2026-12-08), with two extra resolution dropdowns below the main display's. Screen 2's is greyed out at 1; screen 3's is greyed out unless the setting is 3. Auto-detect the desktop resolution if that is not a big mess. Each extra window first shows a test pattern so the user can move it where they want; the Mac draws over it once it uses the screen. Simpler than the main window: one resolution, no fullscreen, whole-frame redraw. Not offered in banks builds.
  - Phase 1 proof done (2026-12-08): a test-only second `monitor_desc` with its own frame buffer and no window (patch kept outside the repo, not committed). On System 7.6.1, IIci and Quadra 650, the Mac opens a second driver, the Monitors control panel shows two screens (2 to the right of 1), and Identify draws "2" in the second buffer (checked by reading emulator memory). Three-screen proof done the same day: two hidden extra screens (slots 0x81, 0x82; refs -50, -51); Monitors shows three screens and Identify draws "1", "2" and "3" on their own screens, on the IIci (JIT off) and the Quadra 650 (JIT on).
  - Bug found and fixed in `src/core/video.cpp` (`switch_mode`): the pre-Display-Manager patch wrote the switching screen's base into `ScrnBase`, `CrsrBase` and `MainDevice`'s PixMap, so the second screen's mode switch at boot sent the main desktop into the second buffer. `is_main_screen` now limits it to the main screen's driver (`MainDevice`'s `gdRefNum` equals the DCE's `dCtlRefNum`), or the first monitor before the device list exists. One screen: unchanged (IIci boot checked).
  - Fullscreen (user, 2026-12-08): users expect the main window fullscreen on one host monitor and each extra window fullscreen on another. Ctrl-Return also makes each extra window fill the monitor it is on, borderless like the main window (SDL3 desktop fullscreen; the main window never sets an exclusive mode), and its resolution is detected from that monitor. One fullscreen setting and the Ctrl+Return hotkey (pressed in either window) apply to all windows together. If windows are on the same monitor they simply stack; the user moves them (user's choice, 2026-12-08).
  - Mouse (user's choice, 2026-12-08): free movement. The pointer is never trapped; over any window, the Mac pointer is on that screen, so it follows the real monitor layout. Setting Monitors to 2 or 3 ticks and greys out "Never grab the mouse" (`hardcursor`); setting it back to 1 puts it back the way it was before (user, 2026-12-08). Screen offsets (from each screen's `gdRect`, which changes if the menu bar is moved to another screen) are added in the shared mouse code, so the main window's mouse code is not touched.
  - Depth (user, 2026-12-08): each screen keeps its own depth and palette, set in the Monitors control panel as on a real Mac with several video cards. Each extra screen offers the same depths as the main window (black and white up to Millions).
  - Test pattern (user, 2026-12-08): plain grey with a large "2" or "3" in the middle and a thin border around the edge.
  - Resolution (user, 2026-12-08): the extra dropdowns use the main dropdown's list and show "0 x 0" in the box the same way. The test-pattern windows open in the settings window as soon as Monitors is 2 or 3, so the user places them before the Mac starts. A screen set to 0 x 0 takes the full size of the host monitor its window is on when Start is clicked. The Mac fixes each screen's size at startup.
  - Placement (user, 2026-12-08): remember each extra window's monitor and position in the prefs file and reopen it there. On Wayland a program cannot place its own windows (SDL README-wayland: `SDL_SetWindowPosition` doesn't work on toplevel windows), so there only the monitor can be honoured, for fullscreen; windowed placement is up to the compositor (accepted by the user, 2026-12-08).
  - Implemented 2026-12-08/09, not yet committed. Code in `src/SDL/extra_screens_sdl3.cpp`/`.h`; prefs `monitors`, `screen2`, `screen3`, `screen2pos`, `screen3pos`. VBL needed no change: slot 0 covers every screen. Closing any window sends the power key, as the main window does. Untested: Systems without the Display Manager (only 7.6.1 is here).
  - Tested on X11 (Xvfb): IIci JIT off and Q650 JIT on, 3 screens; placement, per-screen depth, Identify, drags of the Trash between every pair of windows, fullscreen in and out, position saving, and the settings-window pattern windows. Two bugs found and fixed: a drag stayed in the window it started in (SDL keeps sending motion there; `extra_screens_handle_event` now passes it to the window under the pointer), and leaving fullscreen left the extra windows at 0,0 (size and position are now restored). "Never grab" was only ticked when the combo changed; `load_screen_settings` now ticks it for a saved `monitors` above 1.
  - Tested on Wayland (headless sway, two outputs): fullscreen puts each screen on its remembered output, and drags work both ways. SDL 3.4 sends `set_fullscreen(nil)` (the compositor picks the focused output) unless a position is pending, and `SDL_GetDisplayForWindow` gives the primary display before a window is shown; so the extra windows set a centred-display position before going fullscreen, with the display from the saved position at open. Windowed, positions are unknown, so a drag carries the pointer on across the Mac desktop past the window edge; it works when the windows sit as the Monitors panel arranges them (the Mac pins the pointer otherwise). Test harness note: SDL crashes in `Wayland_ShowCursor` if the seat has no pointer, so start the virtual pointer before the emulator.

## Observed, not investigated

None.

## Inherited TODO items

None left. Each item from the old Basilisk II `TODO` file is done (`completed.md`) or left as is (`unimplemented.md`).

## Planned work

None approved. The CPU core work is finished. The three fs-uae comparisons are finished and every difference they found is fixed (see `completed.md`, up to `42ea3ff9`). The FPU bug hunt is finished: see `completed.md`, from "FPU wrong-answer fixes from the bug hunt" on, and `unimplemented.md` for the limits left. The original steps 1–8 are finished, moot or dropped (see `completed.md`). The MMU port and A/UX support are dropped by the user's choice (see `completed.md`, Closed by decision). Known limits left by the user's choice are in `unimplemented.md`.

Any later CPU or FPU fix is made in the vendored UAE core, in place, in small verified pieces (as with the FPU, `ROL.L`, JIT checksum and fs-uae CPU fixes). Replacing the core with fs-uae's is off the table, by the user's choice (2026-12-03). The FPU keeps host long double arithmetic and its bugs are fixed one at a time; SoftFloat is declined (2026-12-03).

## Working rules

These come from the user's instructions. Follow them in every session.

- Ask before any behaviour change, one question at a time, in the reply text. Do not use `ask_user`: the user cannot see text written before its prompt.
- Answer discussion questions in plain prose. Explain things in plain terms; the user is not a programmer.
- Before blaming a cause for a user-reported bug, confirm the settings the user actually uses. Do not assume defaults.
- Stop promptly when told, and do not keep working on topics the user has dropped.
- Do not delegate work to sub-agents. Do the work directly.
- Toolchain: GCC and CMake only. No Clang tooling (clang-format, clang-tidy).
- Platform: Linux only. Do not add macOS or Windows code paths.
- Do not add features the user did not request. State assumptions. If a design detail is unclear, ask. Avoid hardcoded control assignments in remapping features.
- Confirm each bug at runtime (ASan/UBSan or gdb) before changing code.
- Commit and push only on explicit instruction. Use `git -c user.name=nerdistmonk -c user.email=5949983+nerdistmonk@users.noreply.github.com`. Add the trailer `Co-authored-by: copilot-swe-agent[bot] <198982749+Copilot@users.noreply.github.com>`.
- Close background processes cleanly. Stop emulators by literal PID. Do not use `pkill`, `killall` or `kill $VAR`.
- Shut a running Mac down with Special > Shut Down before quitting the emulator. Killing it is like pulling the power cord and can corrupt the disk image.
- fs-uae is the only reference for CPU and FPU behaviour. Don't use other emulators' code (ARAnyM is ruled out, see `completed.md`, Closed by decision) or manuals over it.
- The decisions recorded in `completed.md` are the user's. Do not reverse them without asking.
- Debug aids that are off but deliberate (FLIGHT_RECORDER, COUNT_INSTRS, PROFILE_COMPILE_TIME, PROFILE_UNTRANSLATED_INSNS, the MONITOR packet dumps in ether/serial) are not removal candidates unless the user asks.

## Environment

- No Docker; the user asked for that.
- Compiler: GCC 16.2.0 in `/opt/gcc-16.2.0` is the reference. If it is missing, build it (see Building GCC 16.2.0). The host's `g++-14` (GCC 14.2.0) also builds. The default `g++` is GCC 13.3.0. No `-std` flag is set, so the compiler default applies.
- SDL3 3.4.20 is at `/opt/sdl3`, built from the GitHub release tarball (it needed `libxtst-dev` and the X11, Wayland, ALSA and PipeWire dev packages). Every CMake configure needs `PKG_CONFIG_PATH=/opt/sdl3/lib/pkgconfig`. Without it, configure fails with `Package 'sdl3', required by 'virtual:world', not found`. The binary's RUNPATH is `/opt/sdl3/lib`.
- Release build: `PKG_CONFIG_PATH=/opt/sdl3/lib/pkgconfig CC=/opt/gcc-16.2.0/bin/gcc CXX=/opt/gcc-16.2.0/bin/g++ ./build_release`. The output is `build/release/basilisk68k`. `build_release` and `build_debug` set neither `PKG_CONFIG_PATH` nor a compiler, so pass both. Expect 0 errors and 0 warnings.
- fs-uae reference: the user uploads `fs-uae-main.tar.bz2` (the `nerdistmonk/fs-uae` repo no longer exists); extract it with `mkdir /tmp/fsuae && tar -xjf <upload dir>/fs-uae-main.tar.bz2 -C /tmp/fsuae --strip-components=1` (about 120 MB). Uploads are in `~/.copilot/uploads/<date>-<id>/`. Its generated CPU handlers are committed (`cpuemu_0.cpp` and up, named `op_XXXX_N_ff`).
- Warning builds: besides the release, every code change must give 0 warnings in four builds, configured with the manual-build command below into `/tmp/wb-1` (`-DCMAKE_BUILD_TYPE=Release -DENABLE_JIT_COMPILER=OFF`), `/tmp/wb-2` (`-DCMAKE_BUILD_TYPE=Release -DENABLE_STANDALONE_GUI=ON -DWITH_BINCUE=ON`), `/tmp/wb-3` (no build type, `-DCMAKE_C_FLAGS="-g -O2" -DCMAKE_CXX_FLAGS="-g -O2"`, with the same options as wb-2) and `/tmp/wb-4` (`-DCMAKE_BUILD_TYPE=Release -DADDRESSING=banks`; configure prints a CMake warning that the JIT is disabled, which is expected and not counted). Count with `cmake --build /tmp/wb-N -j2 2>&1 | grep -ci warning`. The generated CPU code is in `/tmp/wb-1/cpuemu.cpp` and the JIT's in `/tmp/wb-2/compemu.cpp`.
- Manual build (for options such as `-DENABLE_STANDALONE_GUI=ON` or `-DWITH_BINCUE=ON`): `PKG_CONFIG_PATH=/opt/sdl3/lib/pkgconfig cmake -S src/Unix -B build/<name> -DCMAKE_C_COMPILER=/opt/gcc-16.2.0/bin/gcc -DCMAKE_CXX_COMPILER=/opt/gcc-16.2.0/bin/g++ && cmake --build build/<name> -j$(nproc)`.
- A normal build runs against the system libstdc++: it needs `GLIBCXX_3.4.31`, and the system library has up to 3.4.33. Sanitizer builds need GCC 16's `libasan` and `libubsan`, so run them with `LD_LIBRARY_PATH=/opt/gcc-16.2.0/lib64`. If `/opt/gcc-16.2.0/lib64` has no `libasan` (the GCC 16 build in some sandboxes has no libsanitizer; configure then fails with "cannot find -lasan"), build the sanitizer build with `gcc-14`/`g++-14`, whose libraries are in the system. ASan's leak check ends the process before buffered stdout is written, so run with `ASAN_OPTIONS=detect_leaks=0` when the emulator's printed messages matter.
- CMake writes `config.h` and the generated CPU sources (`cpudefs.cpp`, `cpuemu.cpp`, `cputbl.h`, `cpustbl.cpp`, `compemu.cpp`, `compstbl.cpp`, `comptbl.h`) into the build directory. A `config.h` left in `src/Unix` by an old autotools build stops configure with an error. Delete it.
- Option probes (`src/Unix/cmake/tests/`) are run during configure and cached. Delete the build directory to rerun them.
- Run as `macemutest`. Root runs work since the real-time scheduling removal (see `completed.md`, 2.0 bug sweep), but `macemutest` cannot read `/root` and a non-root run is the normal case.
- Start Xvfb on `:99` before any run. A killed emulator makes the next boot print "may not have been shut down properly". That is expected.
- Boot with audio off:
  `runuser -u macemutest -- env DISPLAY=:99 HOME=/home/macemutest/bii-home XDG_RUNTIME_DIR=/tmp/runtime-macemutest /home/macemutest/b68k/basilisk68k --config <prefs>`. Copy `build/release/` into `/home/macemutest/b68k` first. `macemutest` cannot read `/root`.
- The prefs file must be readable by `macemutest`, so put it in `/tmp`. The System 7 test prefs: `rom /home/macemutest/roms/IICI.ROM`, `disk /home/macemutest/bii-hdd/system7-test.img`, `ramsize 67108864`, `ignoresegv true`, `nogui true`, `nocdrom true`, `nosound true`. The default `modelid 5` gives a 68030 with FPU, and any `cpu`/`fpu` lines are ignored. With an older binary, `cpu 3` and `fpu false`, the IIci ROM hangs on a black screen.
- `--nogui` is headless on its own. An optional `true` or `false` after it is consumed (`src/Unix/main_unix.cpp:241-253`). Without `--nogui`, the settings window blocks a headless run.
- `ether tapN` needs no capability once the tap exists and is owned by the user: as root, `ip tuntap add dev tap0 mode tap user macemutest; ip link set tap0 up`, then run the emulator unprivileged in the host network namespace (an `unshare -Urn` namespace gives the process `CAP_NET_ADMIN` and so does not test this). Check the data path with `strace -f -e trace=read,write -p <pid>` (guest AARP probes appear as writes to the tun fd) and by injecting a frame with an AF_PACKET socket on `tap0` (appears as a read). Legacy `ether tun` needs `CAP_NET_ADMIN`; create `/dev/net/tun` (char 10:200, mode 666), then run with `setpriv --reuid=1001 --regid=1001 --clear-groups --inh-caps +net_admin --ambient-caps +net_admin -- <command>`. Without the capability, a blocking "Cannot attach to Ethernet card" dialog appears.
- Xvfb, PipeWire and WirePlumber are installed. sway, grim, wlrctl and ImageMagick are not: `apt-get install sway grim wlrctl imagemagick` before GUI or screenshot work.
- Screenshot: Xvfb `import -window root -display :99 <file>`. Headless sway: `grim -o HEADLESS-1 <file>`. `swaymsg seat seat0 cursor` does not give the seat a pointer (`swaymsg -t get_seats` shows `capabilities: 0`), so clicks need a `zwlr_virtual_pointer_v1` client. `wlrctl pointer` moves are relative, and its virtual pointer lasts only as long as its process.
- Xvfb input: use `xdotool` with separate `mousedown`/`mouseup` and a short sleep. `xdotool click` and the first press after boot are often lost. With a 640x480 Mac screen centred on a 1280x1024 Xvfb, Special is at (552,281) and Shut Down at (568,411). Press on Special, move a pixel, check that the menu is open (the area under it turns white), drag down to Shut Down and release. Retry if the menu did not open.
- gdb on a running emulator: attach as root with `gdb -p <pid>`, then `p/x ReadMacInt32(<mac addr>)`. In gdb scripts, don't name a convenience variable `$pc`, `$sp` or `$fp`: they are host registers, and setting `$pc` crashes the emulator. Handle the emulator's signals with `handle SIGSEGV SIGUSR1 SIGUSR2 SIGALRM SIGPIPE SIGBUS nostop noprint pass`.
- ROMs are in `/home/macemutest/roms/`: `IICI.ROM`, `Q650.ROM` (run as `modelid 14`), `Q900.ROM` (dropped), `mac_oldworld_rom4mb.rom`, `newworld86.rom`. HDD images are in `/home/macemutest/bii-hdd/`. Boot from a copy of `system7-fresh.img`. A boot writes to the disk, and a booted image may stop booting.
- Benchmark: MacBench 2.0, uploaded by the user as `MacBench_2_0.sit` (extract with `unar`). Its `Results` folder holds real-machine scores (Processor: IIci 2.05, PowerBook 150 2.99, IIfx 4.60, Quadra 700 7.61, Quadra 950 10.14, Quadra 840AV 12.13). Copy the app onto an HFS image with `hcopy -m` (hfsutils) from MacBinary. The Processor test takes a few minutes with the speed limit on.
- Guest test apps for CPU and FPU fixes are in `claude/cputest/`. Each is a small 68k app that runs from Startup Items, stores its results in its A5 world, and waits; the host reads them from `/proc/<pid>/mem` and tells it to continue. `cputest` checks the fs-uae CPU fixes (50 checks), `cputest2` the second comparison's fixes (16 on the 68030, 17 on the 68040), `cputest3` the third's, including odd jump targets (64 and 67), `cputest4` odd exception vectors (18 and 16), `cputest5` JIT flag reloads before compiled Scc (15), `cputest6` V kept through the JIT's Z fix-up in ADDX/SUBX/NEGX and the bit ops (65), `fputest2` packed decimal (78) and `fputest3` signed zero, infinity and .X padding (38, looped so the JIT compiles them), `fputest4` FPU flags and conversions (97), `fputest5` FPU rounding precision and mode (62) and `fputest6` FPU condition codes and exception flags (29). Needs `binutils-m68k-linux-gnu`, `hfsutils`, `xdotool`, ImageMagick and `bc`, plus `system7-fresh.img` and the ROMs above.
  - `claude/cputest/build.sh [out]` assembles the apps into MacBinary files (default `/tmp/cputest`), using `mkapp.py`.
  - `[ROM=Q650.ROM MODEL=14 CPU=4 JIT=true] claude/cputest/run.sh <emulator> <label> /tmp/cputest/fputest3.bin claude/cputest/fputest3.py` copies the emulator to `/home/macemutest/b68k/cputest-bin`, boots a copy of the image on its own Xvfb `:99` (do not start one first), prints the results (`bad 0` is a pass), and shuts the Mac down with `mac_shutdown.sh` (Special > Shut Down by mouse). The default is the IIci with the JIT off. Logs, results and a screenshot go to `$OUT` (default `/tmp/cputest`).
  - Baseline (`cputest5` added 2026-12-07, `cputest6` 2026-12-08): every app gives `bad 0` on the IIci and the Quadra 650 with the JIT off and on, except: `fputest5` with the JIT off, 1 bad on the IIci and 2 on the Quadra 650 (check 37, and 61 on the 68040: the 2^-140 storage form, kept by the user's choice); and with the JIT on, `fputest4`, `5` and `6` give 30, 26 and 3 bad on the IIci and 30, 27 and 3 on the Quadra 650, all known (see `unimplemented.md`). `fputest5` and `fputest6` skip their 68040 checks on the IIci. The banks build (no JIT) gives the same results as the direct build with the JIT off (2026-12-04). Run the apps one at a time, never two at once: they share Xvfb `:99` and the disk image copy; the sandbox has 2 cores.
  - Clipboard: `[ROM=… MODEL=… CPU=… JIT=…] claude/cputest/cliprun.sh <emulator> <label> x11|wayland` puts known text on the Linux clipboard (`xclip` or `wl-copy`, from apt `xclip wl-clipboard`), boots `cliptest` and checks that the Mac reads it (GetScrap) and that the Mac's PutScrap reaches Linux. Expected: two `bad 0` lines. `wayland` starts its own headless sway and clicks with `vptr.c`, a small `zwlr_virtual_pointer_v1` client built from `wlr-virtual-pointer-unstable-v1.xml` (needs `libwayland-dev` and `wayland-scanner`). On Wayland, SDL3 sets the clipboard only after an input event, so the runner clicks the Mac desktop first.
  - Paranoia (Kahan's floating-point test, `claude/cputest/paranoia/`, `paranoia.c` unchanged): `sh claude/cputest/paranoia/build.sh` builds `paranoia.bin` and `paranoiadouble.bin` in `/tmp/cputest` with Retro68's Docker image (`docker pull ghcr.io/autc04/retro68`, 5.6 GB; start `dockerd` first). Docker is off-limits now (first line of this section), so these two can't be rebuilt without the user's approval. The SANE and MPW builds below need no Docker. They are console apps; `main.c` keeps a copy of the report in memory, and the wrapper's `sqrt` uses FSQRT, since Newlib's is software. Run with `run.sh <emulator> <label> /tmp/cputest/paranoia.bin claude/cputest/paranoia/paranoia.py`. Expected (2026-12-04, IIci and Quadra 650, JIT off and on, all the same): `paranoia` (FPCR extended, the default) "flaws 1", the known result of double rounding with 11 extra bits; `paranoiadouble` (FPCR double) "flaws 0", "Rounding appears to conform to the proposed IEEE standard P754" and "Excellent". QEMU's 68030 says "except for possibly Double Rounding during Gradual Underflow" for `paranoiadouble`; fs-uae's SoftFloat agrees with us (one rounding into the double denormal range). kanjitalk755's Basilisk II (`21d64dd`, built with its defaults: IEEE FPU core, JIT, SDL3) gives "serious defects 1, flaws 2" for both apps on both machines, JIT off and on: it ignores the FPCR double precision, its FCMP subtracts, so equal infinities compare unordered (the serious defect and a flaw), and 0/0 gives the x86's negative NaN.
  - SANE paranoia (no Docker): `sh claude/cputest/paranoia/build-sane.sh` builds `/tmp/cputest/paranoiasane.bin` with Ubuntu's `gcc-m68k-linux-gnu` and `binutils-m68k-linux-gnu` (apt) and a small runtime in `paranoia/sane/` (headers, `crt0.s`, `link.ld`, `sanert.c`). Every floating-point operation, compare and conversion goes through `_FP68K`, and `log`/`pow` through `_Elems68K`; the app has no FPU instructions. The code is linked at 0 and `crt0.s` relocates it at start-up from a table appended to the image. `printf` formats numbers with SANE's binary-to-decimal. The report starts with a self-check of the SANE calls. Run with `WAIT=150 ABORT=1 run.sh <emulator> <label> /tmp/cputest/paranoiasane.bin claude/cputest/paranoia/paranoia.py`: `WAIT` is the number of 2 s polls, and `ABORT=1` asks a stalled app to stop (the next SANE call or `printf` returns to `main`) so the Mac can still be shut down from the menu. Expected, IIci `modelid 5`, JIT off and on (2026-12-07, after the flag reload fix): "failures 0, serious defects 0, defects 0, flaws 1", "Satisfactory though flawed", the same report either way. `mac_shutdown.sh` needs `bc`. `JITBL=<ranges>` passes a `jitblacklist` (separate ranges with `,` or `;`) for narrowing JIT faults.
  - MPW paranoia (the review's build, `claude/cputest/paranoia/mpw/`, no Docker; 2026-12-08):
    - One-time setup:
      - `python3 ndif.py <user's mpw-gm.img_0.bin> /tmp/mpw/mpw.img` expands the user's MPW 3.5 image (78 MB). It is not in the repo.
      - `sh build.sh` assembles `launcher.bin`, `b2dtest.bin` and `powtest.bin` into `/tmp/cputest`. It also builds `replay` there when the fs-uae upload is extracted at `/tmp/fsuae`.
    - `mpwrun.sh <emulator> <label>` boots System 7 with the launcher in Startup Items. The launcher starts the MPW Shell, which runs `build.mpw` from its own Startup Items: MPW SC `-mc68881 -elems881`, link, run, quit. The output lands in `/tmp/cputest/paranoia.out-<label>.txt`. `VARIANT` picks the source:
      - unset: `../paranoia.c` with `shim.c`, the reviewer's build;
      - `64`: `paranoia64.c` with `shim64.c`, extended storage;
      - `pow00`: `pow00.c`, which prints what the shim and pow get for 0^0.
    - A run takes seconds. Expected on the IIci (`modelid 5`) and the Quadra 650, JIT off and on:
      - unset: the review's defects and the pow hang (build artifacts, see `completed.md`). The hang needs the Force Quit alert and a hand shutdown.
      - `64`: "No failures, defects nor flaws", "Excellent!".
    - `romtrace.sh <emulator> <label> /tmp/cputest/b2dtest.bin b2dread.py` (or `powtest.bin` with `powread.py`) runs the IIci ROM's SANE B2D (or XPWRY) on chosen values, with gdb logging every FPU op from that ROM range.
      - `check.py <trace> /tmp/cputest/replay` replays the ops through fs-uae's SoftFloat. Expected: B2D 1,260 ops, 0 mismatches; pow 4, 0.
      - `dec.py` prints one call's register history.
    - `unicorn-b2d.py <IICI.ROM>` runs the same B2D in Unicorn (pip, in a venv).
    - `guest.py <pid> <command>` reads a running guest: markers, PC histogram, stack, dump. It uses `nm`, so the emulator must not be stripped.
  - To add checks, copy an app and its reader: the app fills result slots, and the reader's `chk` lines compare them with the expected values. Keep the tag unique, since the reader finds the results by searching guest memory for it.
- Host tools are in `claude/tools/`:
  - `fpu-oracle/build.sh [fs-uae dir] [out]` builds host programs that print expected FPU results from fs-uae's SoftFloat and FPSR rules. The defaults are `/tmp/fsuae` (the extracted fs-uae upload) and `/tmp/fpu-oracle`; `CXX` overrides `/opt/gcc-16.2.0/bin/g++`. `oracle` covers `fputest4`, `oracle5` `fputest5`, and `oracle6` and `oracle7` the two halves of `fputest6`. `dh <seed> <count>` checks our packed decimal (`decimal.cpp`) against fs-uae on random values: `bad_in 0` is a pass, and about 0.35% `bad_out` is the approved ILOG departure. `rtest` checks the interpreter's rounding helper design (`0 differ` is a pass).
  - `tree2hfs.py <dir> <img> <MB> <volume>` copies a tree extracted by `unar` (data files plus AppleDouble `.rsrc` files) onto a new HFS image, keeping type, creator and resource forks. Needs hfsutils.
- The sandbox has no ALSA device. With `nosound false`, the emulator fails with "No audio device found".
- Full GUI testing needs Xorg and Wayland (sway). PipeWire is the preferred sound system. Xvfb is used for boot tests. Headless sway works for Wayland runs: `WLR_BACKENDS=headless WLR_LIBINPUT_NO_DEVICES=1 WLR_RENDERER=pixman sway -c /dev/null`, with `XDG_RUNTIME_DIR` set. The socket is created root-only, so `chmod` it for `macemutest`. Xwayland is not installed here. Synthetic pointer input does not exercise pointer confinement reliably (see `completed.md`, Video, audio, network and input).
- Sandbox results are not the user's results. The user tests on another machine with their own build.

## Building GCC 16.2.0

First check whether it is already there: `/opt/gcc-16.2.0/bin/g++ --version` should print `g++ (GCC) 16.2.0`. If it does, skip this section.

The user uploads the source as `gcc-16.2.0.tar.7z`. It is a cut-down tree, not the upstream release. Missing: `gcc/testsuite` (including `selftests`), `libstdc++-v3/testsuite`, `gcc/ada`, the bundled gmp, mpfr, mpc and isl, and `gcc/version.cc`. A plain `configure && make && make install` fails in three places. The recipe below works around each one. No compiler source is changed.

1. Host packages: `apt-get install g++-14 cmake p7zip-full bison libgmp-dev libmpfr-dev libmpc-dev libisl-dev`. The system GMP, MPFR, MPC and ISL replace the missing bundled copies.
2. Extract to `/root/gcc16`: `7z x gcc-16.2.0.tar.7z -so | tar -x -C /root/gcc16`. The tree is `/root/gcc16/gcc-16.2.0`.
3. Add two stubs for the missing test suites, before configuring:
   - `mkdir -p /root/gcc16/gcc-16.2.0/gcc/testsuite/selftests`. Without it, the build stops with `No rule to make target '.../gcc/testsuite/selftests', needed by 's-selftest-c'`.
   - Create `/root/gcc16/gcc-16.2.0/libstdc++-v3/testsuite/Makefile.in` with a tab before `@true`:
     ```
     # Stub: the libstdc++ testsuite is missing from this source tree.
     .DEFAULT:
     	@true
     ```
     Without it, libstdc++'s configure aborts, `libtool` is never generated, and the build fails later. If that already happened, delete `build/x86_64-pc-linux-gnu/libstdc++-v3` and rerun make.
4. Configure out of tree, with the host GCC 14:
   ```
   mkdir /root/gcc16/build && cd /root/gcc16/build
   CC=gcc-14 CXX=g++-14 ../gcc-16.2.0/configure --prefix=/opt/gcc-16.2.0 \
     --enable-languages=c,c++ --enable-libsanitizer --disable-multilib \
     --disable-bootstrap --disable-nls --disable-libgomp --disable-libitm \
     --disable-libvtv --disable-libssp --disable-libquadmath
   ```
   The user asked for C, C++ and the sanitizers only. `--disable-bootstrap` skips the three-stage build.
5. Build only the needed targets. A plain `make` also builds `libada`, which fails because `gcc/ada` is missing:
   ```
   make -j$(nproc) all-gcc all-target-libgcc all-target-libbacktrace \
     all-target-libatomic all-target-libstdc++-v3 all-target-libsanitizer
   ```
6. Install the same subset:
   ```
   make install-gcc install-target-libgcc install-target-libbacktrace \
     install-target-libatomic install-target-libstdc++-v3 install-target-libsanitizer
   ```
7. Check: `/opt/gcc-16.2.0/bin/gcc -v` prints the configure line above. Compile a small heap overflow with `-fsanitize=address` and confirm ASan reports it.
8. Delete `/root/gcc16/build` afterwards. It is about 4.3 GB, and the disk has filled up before. The install is about 1.9 GB.

## Repo notes

- `origin` is `nerdistmonk/basilisk68k`. The `upstream` remote is `kanjitalk755/macemu`. basilisk68k is a separate project, and nothing is synced from upstream.
- Use `git log --all` without a path filter. Path-filtered logs miss the history from before the flatten (`f53a9e6a`).
- `src/imgui/` is vendored Dear ImGui v1.93.1, unmodified apart from the added `imconfig.h` and `LICENSE`. Do not edit it. Replace it by re-vendoring a release.
- The standalone GUI sources are compiled with `STANDALONE_GUI` for `basilisk68kGUI` (`BII_GUI_SOURCES` in `src/Unix/CMakeLists.txt`).
