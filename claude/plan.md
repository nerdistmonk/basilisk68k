# basilisk68k plan

This file lists open items only. Finished work is in `completed.md`.

Basilisk68k (68k) is the only emulator in this repo. It is Linux x86_64 only, built with GCC and CMake, and uses SDL3 and Dear ImGui (vendored in `src/imgui`).

## Status

- The last code change is `b0da99f4` (CPU speed limit presets calibrated against MacBench, see `completed.md`).
- Supported machines: the IIci ROM as `modelid 5` (68030 with FPU) and the Quadra 650 ROM as `modelid 14` (68040). The settings window calls them "Mac IICI (System 7.0+)" and "Quadra 650 (System 7.1+)". `modelid 14` is the Quadra 900's ID, so Mac OS identifies it as a Quadra 900 (Gestalt machine type 20).
- The Quadra 900 ROM is dropped by the user's choice (see `completed.md`, Closed by decision). Do not spend time on it.

## Resume

1. `cd /root/basilisk68k && git status && git log --oneline -15`.
2. Read Working rules and Open decisions.
3. Ask the open decisions one at a time, in the reply text, not with `ask_user` (the user cannot see text written before an `ask_user` prompt). Explain each one first. Do not start any behaviour change before an answer.
4. To build and run, follow Environment.

`plan.md` is the durable record. Session checkpoints are not in the repo and may not exist in a new session.

## Open decisions

- **FPU accuracy.** The FPU uses host x87 long doubles, not SoftFloat. Options given to the user: keep it and fix individual bugs; a hybrid that keeps Basilisk's FPU decoder and does the arithmetic with SoftFloat `floatx80` (from WinUAE/fs-uae, several sessions of work, slower per FPU instruction, JIT FPU compilation turned off); or the full fs-uae core (`fs-uae_plan.md`). I recommended the hybrid. Not decided. Known FPU bugs, not fixed, are listed in `completed.md` (FPU unnormal entry): `fp_do_isnan`, packed decimal, and the `wrd1 && 0x7fff0000` typo.
- **Quadra 650 identity.** Making the second model report as a Quadra 650 needs `modelid 30` (Gestalt 36): a `case 30` in `ModelCPUType` (`src/include/mac_model.h`), the model menu and strings, and handling of saved `modelid 14` prefs. Left as `modelid 14` for now; the user leaned towards leaving it unless something depends on it (for example the alert sound item below).

## Open verification

- Gamepad support was tested only with SDL's virtual gamepad under Xvfb. Test it with a real controller.
- The controller database lookup order is verified only for the custom path (`gamecontrollerdb` prefs). The config directory, executable directory and `DATADIR` fallbacks were read in code but not run.
- **Quadra 650: no alert sounds (user report, 2026-12-02).** With the Quadra 650 ROM and `modelid 14`, the user hears no alert sounds. The IIci is fine. In the sandbox (SDL dummy audio driver), both ROMs open Basilisk's sound component and reach `PlaySourceBuffer` when Quack is clicked in the Sound control panel. The Quadra 650 ROM brings its own `thng` (80 bytes, against 72) and `sift` -16563 (5024 bytes, against 5020) resources, and the Sound panel's Add… button is enabled because the ROM sees a sound input. Not yet known: whether the blocks reaching SDL are silent, muted, or in a format `src/SDL/audio_sdl3.cpp` drops (it plays only `twos` and `raw `). The user paused this. The `modelid 14`/Quadra 650 ROM mismatch may matter; untested.
- **Video timing check (suggested by the user, 2026-12-02).** The Mac's 60 Hz interrupt (VBL) and the window copy run on separate host clocks that are not synchronised. The tick thread (`tick_func`, `src/Unix/main_unix.cpp`) fires every 16625 µs (60.15 Hz). The redraw thread (`redraw_func`, `src/SDL/video_sdl3.cpp`, `VIDEO_REFRESH_HZ 60`) copies the frame buffer every 16667 µs, times `frameskip`. So the copy drifts against the Mac's frames (one frame shown twice or skipped about every 6.7 s at `frameskip 1`), and it can catch a frame that is half drawn. With the speed limit on, the Mac takes realistic time to draw each frame, which makes a half-drawn copy more likely. The limit itself does not change VBL timing; its 2 ms sleep slices can delay the guest's VBL handling by up to about 2 ms. Not measured: whether any of this is visible in games. A possible direction is copying the screen right after the guest's VBL. Ask before changing anything.
- CPU speed limit presets: calibrated in `b0da99f4` from the user's MacBench 2.0 Processor runs with the JIT off. Only 68040 33 MHz was rerun after the change (10.17, target 10.14). Not measured with the JIT on. 68030 16 MHz is the IIci scaled down, since MacBench ships no 16 MHz result. The 68000 and 68020 rates are uncalibrated estimates.
- The standalone `basilisk68kGUI` ignores `--config`. Only `main_unix` sets `UserPrefsPath` (`src/Unix/main_unix.cpp:322-323`), and `LoadPrefs` reads it at `src/Unix/prefs_unix.cpp:184`. The standalone uses the default prefs location.
- Re-run `--enable-vosf` (`-DENABLE_VOSF=ON`). It was last booted before the VHD and x86 FPU removals and the rebrand.
- Check the guest-side "V2.0" slot ROM board revision. Only the banner and `--help` are checked.

## Open audit items (2.0)

- Suspected in the bug sweep, not confirmed at runtime, not fixed:
  - `SysCDReadTOC` (`src/Unix/sys_unix.cpp`): the track loop may not bound the TOC buffer.
  - `try_buffer` (`src/Unix/Linux/scsi_linux.cpp`): size arithmetic may wrap.
  - The standalone GUI copies `argv[0]` into `g_app_path` with unbounded `strcpy` (`src/Unix/prefs_editor_imgui.cpp`).
  - `ix86_skip_instruction` (`src/CrossPlatform/sigsegv.cpp`, the `x86_reg_map` bound check): it uses `sizeof(x86_reg_map)/sizeof(x86_reg_map[0]) - 1`, so register R15 is rejected. Seen during the warning cleanup, which only added a cast and kept the check as it was. It errs on the safe side: a fault on R15 is not skipped and the emulator crashes as it would without the handler.
- Policy items from the sweep, left as they are until the user decides:
  - Guest pointers passed to drivers are not range-checked against Mac RAM.
  - extfs does not stop `..` from leaving the shared folder root.
  - `add_path_component` (`src/Unix/extfs_unix.cpp`) silently truncates long paths.
  - `Sys_write` can grow an image file past its end.
  - `SysGetFileSize(NULL)` returns true.
  - The `TM_QUEUE` code in `src/timer.cpp` is dead.
- Live-guest checks for the sparse-bundle fix are not done; it was checked with a harness only. The user reports Ethernet (internet) and the shared folder (extfs) working on `b25649f4`. The SCSI scatter/gather fix is compile-only (no SCSI device).
- Audio output is not verified with sound. This includes the warn-and-drop of oversized and out-of-RAM blocks (`723472d6`). No run has produced an audio block yet: the PipeWire null sink hangs SDL's audio open without a session manager (WirePlumber fails here, no logind), and the dummy driver's test Mac never played a sound. MpegDec (on the user's uploaded disk) did not open a window.
- Parallel printing (`lp`) is untested. It needs hardware.

## Observed, not investigated

Seen during the pinball work (Full Tilt! Space Cadet).

- The JIT runs little of the game: `execute_normal` ran about 73k times per second, and about 7% of CPU time was in JIT code. Likely cause: the run used IIci + 68040, where the JIT never turns on. Since `65c31791` the IIci always gets a 68030. Not re-measured.
- Quitting the game prints `WARNING: RmvTime(...): Descriptor not found`. A plain System 7 boot prints it at Special > Shut Down too, on builds from before and after the 2.0 bug sweep.
- The user found the game smoother in millions of colours than in 256 colours, before the speed calibration (`b0da99f4`). Unexplained, and not rechecked since.
- The guest crashed once after quitting the game mid-play, on the binary before `a05f11f9`. Not reproduced.

## Inherited TODO items

Moved from the old `TODO` file, inherited from Basilisk II. Items marked "verify" need a runtime test before any change.

Bugs:
- Apple Personal Diagnostics fails above 1023 MB. RAM is capped at 1023 MB as a workaround (`src/Unix/main_unix.cpp:440`), so the bug is not fixed.

Features:
- Add support for 2MB ROMs (Quadra 840AV). `src/Unix/main_unix.cpp:523` accepts only up to 1MB.
- Add support for System 6.0.x. Declined: `readme.md` lists it under "Never to be implemented". The `system6` branch (`origin/system6`) has the earlier attempt.
- Sound in. Not implemented; only constants exist in `src/include/audio_defs.h`.
- More accurate Time Manager. Verify what is inaccurate. The signal handshake on every `PrimeTime`/`RmvTime` was replaced in `a05f11f9`; nothing else is known to be wrong.
- Serial driver: XOn/XOff handshaking. Not implemented; host `IXON` is cleared (`src/Unix/serial_unix.cpp:66`).
- Classic ROM: mouse button and movement are broken with the ROM mouse handler. Verify. No Classic ROM is in the test set. Classic ROMs load only in an `ADDRESSING=banks` build: `CheckROM()` accepts only 32-bit-clean ROMs with direct or real addressing (`src/rom_patches.cpp:832-837`). The settings window offers only the IIci and Quadra 650 models.
- Classic ROM: sound output. Verify. No Classic ROM is in the test set.
- Fix the video mode switch to cope with a different `mac_frame_base`. The `CrsrBase` override is no longer in the code, but direct-addressing builds still use the host buffer base (`src/SDL/video_sdl3.cpp:369`). Verify.

Driver codes:
- Sony: rdVerify and Tag Buffer. Not implemented; the Tag Buffer is only zeroed on read (`src/sony.cpp:355`).
- Disk: rdVerify. The `rdVerify` constant (64, `src/include/macos_util.h:138`) is unused. If it is a command flag, a read-verify falls into the write branch (`src/disk.cpp:334`). Unconfirmed; verify before changing.
- CD-ROM: track lists, positioning type 3, TOC type 5, ReadHeader, ReadMCN, ReadISRC, ReadAudio and ReadAllSubcodes. These return FATAL in `src/cdrom.cpp`.

## Planned work

None of these is started. The original steps 1–8 are finished, moot or dropped (see `completed.md`). Known limits left by the user's choice are in `unimplemented.md`.

- Replace the vendored UAE CPU core with fs-uae's. Planning only: `fs-uae_plan.md`. `readme.md` calls it a stretch goal.
- A/UX MMU support. It depends on the fs-uae core, which has a working MMU (`readme.md`, "Yet to be implemented features").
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
