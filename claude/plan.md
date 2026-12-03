# basilisk68k plan

This file lists open items only. Finished work is in `completed.md`.

Basilisk68k (68k) is the only emulator in this repo. It is Linux x86_64 only, built with GCC and CMake, and uses SDL3 and Dear ImGui (vendored in `src/imgui`).

## Status

- Version 2.0 is released: tag `v2.0` at `7fcf9488`, the Latest GitHub release (2026-12-03).
- The last code change is `c0f9dcc4` (old UAE FPU core removal, see `completed.md`).
- Supported machines: the IIci ROM as `modelid 5` (68030 with FPU) and the Quadra 650 ROM as `modelid 14` (68040). The settings window calls them "Mac IICI (System 7.0+)" and "Quadra 650 (System 7.1+)". `modelid 14` is the Quadra 900's ID, so Mac OS identifies it as a Quadra 900 (Gestalt machine type 20).
- The Quadra 900 ROM is dropped by the user's choice (see `completed.md`, Closed by decision). Do not spend time on it.

## Resume

1. `cd /root/basilisk68k && git status && git log --oneline -15`.
2. Read Working rules and Open decisions.
3. Ask the open decisions one at a time, in the reply text, not with `ask_user` (the user cannot see text written before an `ask_user` prompt). Explain each one first. Do not start any behaviour change before an answer.
4. To build and run, follow Environment.

`plan.md` is the durable record. Session checkpoints are not in the repo and may not exist in a new session.

## Open decisions

None.

## Observed, not investigated

Seen during the frame buffer fix (2026-12-03).

- **Rare crash at start-up.** The emulator sometimes dies with a segmentation fault within about 15 seconds of launch, before the Mac screen appears. Seen with the IIci ROM, `displaycolordepth 0`, JIT on, both with and without disks: the build before the frame buffer fix crashed 1 time in 30 diskless start-ups, the build with it 2 in 50. The log stops after "Using prefs file", but stdout to a file is buffered, so the crash point is unknown. Not caught under gdb (one boot), and no core dump was captured (`fs.suid_dumpable` is 0 and `runuser` drops the core limit). Not yet tried with the JIT off. Seen again on 2026-12-03 during the FPU bug-hunt runs: Quadra 650 ROM, JIT on, with a disk, 1 crash in about 25 test runs, again right after "Using prefs file"; the retry passed. Once more during the status-flags runs (`fputest2`, same setup): the log ends "Using prefs file" then "Segmentation fault"; the retry passed. And again on the next run (`fputest4`, JIT on, `jitfpu false`); the retry passed.
- The guest crashed once after quitting Full Tilt! Space Cadet pinball mid-play, on the binary before `a05f11f9`. Not reproduced.

## Inherited TODO items

Moved from the old `TODO` file, inherited from Basilisk II.

Features:
- Sound in. Not implemented; only constants exist in `src/include/audio_defs.h`.
- Serial driver: XOn/XOff handshaking. Not implemented; host `IXON` is cleared (`src/Unix/serial_unix.cpp:66`).

## Planned work

None of these is started. The original steps 1–8 are finished, moot or dropped (see `completed.md`). Known limits left by the user's choice are in `unimplemented.md`.

- Improve the vendored UAE CPU core in place, in small verified pieces (as with the FPU, `ROL.L`, JIT checksum and fs-uae CPU fixes). `readme.md` lists this as in progress under "Yet to be implemented features". Replacing the core with fs-uae's is off the table, by the user's choice (2026-12-03). The FPU keeps host long double arithmetic and its bugs are fixed one at a time; SoftFloat is declined (2026-12-03). fs-uae's MMU may still be ported into our core; see the "Cheaper alternative" in `fs-uae_plan.md`.
- FPU bug hunt. `claude/cputest/fputest4.s`/`.py`: 97 checks, expected values per Motorola and cross-checked against fs-uae's 68k SoftFloat (an oracle built from `fs-uae/softfloat/`). The first run (79 checks) failed 51 with the JIT off and 54 with it on. Wrong answers are fixed (`31d71e63`, `da7b41e0`, `e9a2ad1d`), and the interpreter's FPSR exception flags too (`c33e9687`; see "FPU status flags" in `completed.md`). Now 0 failures with the JIT off, and with the JIT on but FPU compilation off; 30 with the JIT FPU compiler on, all flags, which is accepted (see "JIT FPU flags" in `completed.md`). Still open:
  - Rounding gaps, confirmed in the guest with `claude/cputest/fputest5.s`/`.py` (56 checks, expected values from fs-uae's 68k SoftFloat; the last 18 run only on a 68040). Before any fix: 32 failures on the IIci, 46 on the Quadra 650 with the JIT off, and 50 wrong values with the JIT on. The gaps:
    - FPCR precision and mode are ignored by the transcendentals (also the ones the JIT compiles: FSIN, FCOS, FETOX, FTWOTOX, FLOG2), and the precision by FMOD, FREM and FSCALE.
    - FSGLMUL and FSGLDIV round to nearest whatever the mode.
    - FMOVE.S and FMOVE.D to memory round to nearest whatever the mode, so an overflow in RZ gives infinity, not the largest number.
    - At FPCR single or double precision the exponent is not limited to that format's range.
    - The interpreter's 68040 FSxxx/FDxxx ops ignore the mode and round twice; the JIT compiles them as the extended ops (as fs-uae's JIT does).
    - A single-precision tiny result: fs-uae leaves it unnormalized with the single minimum exponent (2^-140 as `3f810000 00020000`), a form the x87 rejects as an operand. Not yet known whether it can be matched safely.
    - Open choice: compile the JIT's 68040 FSxxx/FDxxx ops with rounding, or hand them to the interpreter.
  - N is never set for a negative NaN result; fs-uae sets it. Not confirmed in the guest.
  - Not implemented: FPU exception traps (the FPCR enable byte is dropped), INEX1, quieting an SNaN on FMOVE.X to memory, UNFL for exact tiny results of the 68040 FSxxx/FDxxx ops, and the 68k denormal's extra low bit (the x87 has none).
- A/UX MMU support. It would need an MMU ported into our core, for example fs-uae's `cpummu30.cpp` (`readme.md`, "Yet to be implemented features").
- Multiple monitors: a second window with its own resolution. Planning only: `multimon_plan.md`. Its open questions are not answered yet.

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
- The decisions recorded in `completed.md` are the user's. Do not reverse them without asking.

## Environment

- No Docker; the user asked for that.
- Compiler: GCC 16.2.0 in `/opt/gcc-16.2.0` is the reference. If it is missing, build it (see Building GCC 16.2.0). The host's `g++-14` (GCC 14.2.0) also builds. The default `g++` is GCC 13.3.0. No `-std` flag is set, so the compiler default applies.
- SDL3 3.4.20 is at `/opt/sdl3`, built from the GitHub release tarball (it needed `libxtst-dev` and the X11, Wayland, ALSA and PipeWire dev packages). Every CMake configure needs `PKG_CONFIG_PATH=/opt/sdl3/lib/pkgconfig`. Without it, configure fails with `Package 'sdl3', required by 'virtual:world', not found`. The binary's RUNPATH is `/opt/sdl3/lib`.
- Release build: `PKG_CONFIG_PATH=/opt/sdl3/lib/pkgconfig CC=/opt/gcc-16.2.0/bin/gcc CXX=/opt/gcc-16.2.0/bin/g++ ./build_release`. The output is `build/release/basilisk68k`. `build_release` and `build_debug` set neither `PKG_CONFIG_PATH` nor a compiler, so pass both. Expect 0 errors and 0 warnings.
- Manual build (for options such as `-DENABLE_STANDALONE_GUI=ON` or `-DENABLE_VOSF=ON`): `PKG_CONFIG_PATH=/opt/sdl3/lib/pkgconfig cmake -S src/Unix -B build/<name> -DCMAKE_C_COMPILER=/opt/gcc-16.2.0/bin/gcc -DCMAKE_CXX_COMPILER=/opt/gcc-16.2.0/bin/g++ && cmake --build build/<name> -j$(nproc)`.
- A normal build runs against the system libstdc++: it needs `GLIBCXX_3.4.31`, and the system library has up to 3.4.33. Sanitizer builds need GCC 16's `libasan` and `libubsan`, so run them with `LD_LIBRARY_PATH=/opt/gcc-16.2.0/lib64`.
- CMake writes `config.h` and the generated CPU sources (`cpudefs.cpp`, `cpuemu.cpp`, `cputbl.h`, `cpustbl.cpp`, `compemu.cpp`, `compstbl.cpp`, `comptbl.h`) into the build directory. A `config.h` left in `src/Unix` by an old autotools build stops configure with an error. Delete it.
- Option probes (`src/Unix/cmake/tests/`) are run during configure and cached. Delete the build directory to rerun them.
- Run as `macemutest`. Root runs work since the real-time scheduling removal (see `completed.md`, 2.0 bug sweep), but `macemutest` cannot read `/root` and a non-root run is the normal case.
- Start Xvfb on `:99` before any run. A killed emulator makes the next boot print "may not have been shut down properly". That is expected.
- Boot with audio off:
  `runuser -u macemutest -- env DISPLAY=:99 HOME=/home/macemutest/bii-home XDG_RUNTIME_DIR=/tmp/runtime-macemutest /home/macemutest/b68k/basilisk68k --config <prefs>`. Copy `build/release/` into `/home/macemutest/b68k` first. `macemutest` cannot read `/root`.
- The prefs file must be readable by `macemutest`, so put it in `/tmp`. The System 7 test prefs: `rom /home/macemutest/roms/IICI.ROM`, `disk /home/macemutest/bii-hdd/system7-test.img`, `ramsize 67108864`, `ignoresegv true`, `nogui true`, `nocdrom true`, `nosound true`. The default `modelid 5` gives a 68030 with FPU, and any `cpu`/`fpu` lines are ignored. With an older binary, `cpu 3` and `fpu false`, the IIci ROM hangs on a black screen.
- `--nogui` is headless on its own. An optional `true` or `false` after it is consumed (`src/Unix/main_unix.cpp:329-341`). Without `--nogui`, the settings window blocks a headless run.
- TUN/TAP needs `CAP_NET_ADMIN`. Create `/dev/net/tun` (char 10:200, mode 666), then run with `setpriv --reuid=1001 --regid=1001 --clear-groups --inh-caps +net_admin --ambient-caps +net_admin -- <command>`. Without the capability, a blocking "Cannot attach to Ethernet card" dialog appears.
- Xvfb, PipeWire and WirePlumber are installed. sway, grim, wlrctl and ImageMagick are not: `apt-get install sway grim wlrctl imagemagick` before GUI or screenshot work.
- Screenshot: Xvfb `import -window root -display :99 <file>`. Headless sway: `grim -o HEADLESS-1 <file>`. `swaymsg seat seat0 cursor` does not give the seat a pointer (`swaymsg -t get_seats` shows `capabilities: 0`), so clicks need a `zwlr_virtual_pointer_v1` client. `wlrctl pointer` moves are relative, and its virtual pointer lasts only as long as its process.
- Xvfb input: use `xdotool` with separate `mousedown`/`mouseup` and a short sleep. `xdotool click` and the first press after boot are often lost. With a 640x480 Mac screen centred on a 1280x1024 Xvfb, Special is at (552,281) and Shut Down at (568,411). Press on Special, move a pixel, check that the menu is open (the area under it turns white), drag down to Shut Down and release. Retry if the menu did not open.
- gdb on a running emulator: attach as root with `gdb -p <pid>`, then `p/x ReadMacInt32(<mac addr>)`. In gdb scripts, don't name a convenience variable `$pc`, `$sp` or `$fp`: they are host registers, and setting `$pc` crashes the emulator. Handle the emulator's signals with `handle SIGSEGV SIGUSR1 SIGUSR2 SIGALRM SIGPIPE SIGBUS nostop noprint pass`.
- ROMs are in `/home/macemutest/roms/`: `IICI.ROM`, `Q650.ROM` (run as `modelid 14`), `Q900.ROM` (dropped), `mac_oldworld_rom4mb.rom`, `newworld86.rom`. HDD images are in `/home/macemutest/bii-hdd/`. Boot from a copy of `system7-fresh.img`. A boot writes to the disk, and a booted image may stop booting.
- Benchmark: MacBench 2.0, uploaded by the user as `MacBench_2_0.sit` (extract with `unar`). Its `Results` folder holds real-machine scores (Processor: IIci 2.05, PowerBook 150 2.99, IIfx 4.60, Quadra 700 7.61, Quadra 950 10.14, Quadra 840AV 12.13). Copy the app onto an HFS image with `hcopy -m` (hfsutils) from MacBinary. The Processor test takes a few minutes with the speed limit on.
- Guest test apps for CPU and FPU fixes are in `claude/cputest/`. Each is a small 68k app that runs from Startup Items, stores its results in its A5 world, and waits; the host reads them from `/proc/<pid>/mem` and tells it to continue. `cputest` checks the fs-uae CPU fixes (50 checks), `fputest2` packed decimal (72) and `fputest3` signed zero, infinity and .X padding (38, looped so the JIT compiles them), `fputest4` FPU flags and conversions (97) and `fputest5` FPU rounding precision and mode (56). Needs `binutils-m68k-linux-gnu`, `hfsutils`, `xdotool`, ImageMagick and `bc`, plus `system7-fresh.img` and the ROMs above.
  - `claude/cputest/build.sh [out]` assembles the apps into MacBinary files (default `/tmp/cputest`), using `mkapp.py`.
  - `[ROM=Q650.ROM MODEL=14 CPU=4 JIT=true] claude/cputest/run.sh <emulator> <label> /tmp/cputest/fputest3.bin claude/cputest/fputest3.py` copies the emulator to `/home/macemutest/b68k/cputest-bin`, boots a copy of the image on its own Xvfb `:99` (do not start one first), prints the results (`bad 0` is a pass), and shuts the Mac down with `mac_shutdown.sh` (Special > Shut Down by mouse). The default is the IIci with the JIT off. Logs, results and a screenshot go to `$OUT` (default `/tmp/cputest`).
  - To add checks, copy an app and its reader: the app fills result slots, and the reader's `chk` lines compare them with the expected values. Keep the tag unique, since the reader finds the results by searching guest memory for it.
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
- Line endings: `src/Unix/tinyxml2.cpp` is CRLF. `src/Unix/tinyxml2.h` is ASCII.
