# basilisk68k plan

This file lists open items only. Finished work is in `completed.md`.

Basilisk68k (68k) is the only emulator in this repo. It is Linux x86_64 only, built with GCC and CMake, and uses SDL3 and Dear ImGui (vendored in `src/imgui`).

## Status

- `origin/master` is at `b25649f4` (the ROL.L fix). Doc edits from this session may be uncommitted (see `git status`). Nothing is in progress. Finished work is in `completed.md`.

## Resume

1. `cd /root/basilisk68k && git status && git log --oneline -15`.
2. Read Working rules and Open decisions.
3. Ask the open decisions one at a time with `ask_user`. Explain each one first. Do not start any behaviour change before an answer.
4. To build and run, follow Environment.

`plan.md` is the durable record. Session checkpoints are not in the repo and may not exist in a new session.

## Open decisions

- Keyboard and gamepad share one Mac key state. A release from either source can end a key that the other source still holds. Decided 2026-12-02: accepted as is, no code change. The design is in `completed.md` (Gamepad support).
- Decided: audio blocks over 1 MiB are dropped with a warning, and blocks whose address is outside Mac RAM are dropped with a warning (`src/SDL/audio_sdl3.cpp`). Not yet tested with sound.
- Ethernet TX frames longer than 1514 bytes are truncated, not rejected (`ether_wds_to_buffer()`, `src/include/ether.h`). Chosen during the 2.0 audit and not confirmed by the user. Confirm or change.

## Open verification

- Dynamic refresh (`frameskip 0`) is tested only in black-and-white (1-bit) mode, on a boot to the desktop and a Special menu redraw. Not yet tested in colour.
- Space Cadet pinball runs slow at 60 Hz and 30 Hz. The flippers and the table lights both lag, so the whole game runs slow. Not reproduced: the sandbox has no copy of the game. The refresh setting (frameskip) only gates the display update in `src/SDL/video_sdl3.cpp`, so the cause is not yet known.
- The Vsync checkbox (`sdl_vsync`) is not yet checked in the settings window. With vsync on, each screen update in `VideoInterrupt()` waits for the monitor, which can stall the emulated Mac. Vsync was off during the pinball reports.

- Gamepad support was tested only with SDL's virtual gamepad under Xvfb. Test it with a real controller.
- The controller database lookup order is verified only for the custom path (`gamecontrollerdb` prefs). The config directory, executable directory and `DATADIR` fallbacks were read in code but not run.

- The standalone `basilisk68kGUI` ignores `--config`. Only `main_unix` sets `UserPrefsPath` (`src/Unix/main_unix.cpp:333`), and `LoadPrefs` reads it at `src/Unix/prefs_unix.cpp:184`. The standalone uses the default prefs location.
- Re-run `--enable-vosf` (`-DENABLE_VOSF=ON`). It was last booted before the VHD and x86 FPU removals and the rebrand.
- Check the guest-side "V2.0" slot ROM board revision. Only the banner and `--help` are checked.

## Open audit items (2.0)

- The gdb-stub fuzz has not been rerun on HEAD. The 64 KiB packet cap was tested live earlier.
- Live-guest checks for the sparse-bundle fix are not done; it was checked with a harness only. The user reports Ethernet (internet) and the shared folder (extfs) working on `b25649f4`, the latest commit. The SCSI scatter/gather fix is compile-only (no SCSI device).
- Audio output is not verified with sound. No run has produced an audio block yet: the PipeWire null sink hangs SDL's audio open without a session manager (WirePlumber fails here, no logind), and the dummy driver's test Mac never played a sound. MpegDec (on the user's uploaded disk) did not open a window.
- Parallel printing (`lp`) is untested. It needs hardware.

## Inherited TODO items

Moved from the old `TODO` file, inherited from Basilisk II. Items marked "verify" need a runtime test before any change.

Bugs:
- System 7.1 with the Quadra 900 ModelID (1MB ROM): 0x108 gets a strange value. Verify.
- Apple Personal Diagnostics fails above 1023 MB. RAM is capped at 1023 MB as a workaround (`src/Unix/main_unix.cpp:450`), so the bug is not fixed.

Features:
- Add support for 2MB ROMs (Quadra 840AV). `src/Unix/main_unix.cpp:533` accepts only up to 1MB.
- Add support for System 6.0.x. Not implemented and untested.
- Sound in. Not implemented; only constants exist in `src/include/audio_defs.h`.
- Video: multiple monitor support. Not implemented.
- More accurate Time Manager. Verify what is inaccurate.
- Serial driver: XOn/XOff handshaking. Not implemented; host `IXON` is cleared (`src/Unix/serial_unix.cpp:66`).
- Classic ROM: mouse button and movement are broken with the ROM mouse handler. Verify. No Classic ROM is in the test set.
- Classic ROM: sound output. Verify. No Classic ROM is in the test set.
- Fix the video mode switch to cope with a different `mac_frame_base`. The `CrsrBase` override is no longer in the code, but direct-addressing builds still use the host buffer base (`src/SDL/video_sdl3.cpp:369`). Verify.

Driver codes:
- Sony: rdVerify and Tag Buffer. Not implemented; the Tag Buffer is only zeroed on read (`src/sony.cpp:353`).
- Disk: rdVerify. The `rdVerify` constant (64, `src/include/macos_util.h:138`) is unused. If it is a command flag, a read-verify falls into the write branch (`src/disk.cpp:334`). Unconfirmed; verify before changing.
- CD-ROM: track lists, positioning type 3, TOC type 5, ReadHeader, ReadMCN, ReadISRC, ReadAudio and ReadAllSubcodes. These return FATAL in `src/cdrom.cpp`.

Unix:
- `SysFormat()` is a stub that returns true without formatting (`src/Unix/sys_unix.cpp:665`).

## Next step

Known limits left by the user's choice are in `unimplemented.md`.

| # | Step | Status | Notes |
|---|---|---|---|
| 9 | AU/X MMU support | Not started. | Steps 1–8 are finished, moot or dropped. Details are in `completed.md`. |

## Working rules

These come from the user's instructions. Follow them in every session.

- Ask before any behaviour change. Use `ask_user`, one question per call, recommended option first.
- Do not delegate work to sub-agents. Do the work directly.
- Toolchain: GCC and CMake only. No Clang tooling (clang-format, clang-tidy).
- Platform: Linux only. Do not add macOS or Windows code paths.
- Do not add features the user did not request. State assumptions. If a design detail is unclear, ask. Avoid hardcoded control assignments in remapping features.
- Confirm each bug at runtime (ASan/UBSan or gdb) before changing code.
- Commit and push only on explicit instruction. Use `git -c user.name=nerdistmonk -c user.email=5949983+nerdistmonk@users.noreply.github.com`. Add the trailer `Co-authored-by: copilot-swe-agent[bot] <198982749+Copilot@users.noreply.github.com>`.
- Close background processes cleanly. Stop emulators by literal PID. Do not use `pkill`, `killall` or `kill $VAR`.
- Run basilisk68k as `macemutest`, not root.
- The decisions recorded in `completed.md` are the user's. Do not reverse them without asking.

## Environment

- Compiler: GCC 16.2.0 is the reference for verification, built from the user's tarball into `/opt/gcc-16.2.0`. Do not use Docker; the user asked for that. The host's `g++-14` (GCC 14.2.0, `/usr/bin/g++-14`) also builds (`-DCMAKE_CXX_COMPILER=g++-14`). No `-std` flag is set, so the compiler default applies. The default `g++` is GCC 13.3.0.
- SDL3 3.4.20 is at `/opt/sdl3`. Every CMake configure needs `PKG_CONFIG_PATH=/opt/sdl3/lib/pkgconfig`. `build_release` and `build_debug` set neither that nor a compiler, so run them as `PKG_CONFIG_PATH=/opt/sdl3/lib/pkgconfig CC=/opt/gcc-16.2.0/bin/gcc CXX=/opt/gcc-16.2.0/bin/g++ ./build_release`. Without `PKG_CONFIG_PATH`, configure fails with `Package 'sdl3', required by 'virtual:world', not found`.
- Build: `PKG_CONFIG_PATH=/opt/sdl3/lib/pkgconfig cmake -S src/Unix -B build -DCMAKE_CXX_COMPILER=g++-14 && cmake --build build -j2`. Add `-DENABLE_STANDALONE_GUI=ON` for the standalone GUI. Expect 0 errors and 0 warnings.
- CMake writes `config.h` and the generated CPU sources (`cpudefs.cpp`, `cpuemu.cpp`, `cputbl.h`, `cpustbl.cpp`, `compemu.cpp`, `compstbl.cpp`, `comptbl.h`) into the build directory. A `config.h` left in `src/Unix` by an old autotools build stops configure with an error. Delete it.
- Option probes (`src/Unix/cmake/tests/`) are run during configure and cached. Delete the build directory to rerun them.
- Run as `macemutest`. The SCHED_FIFO tick thread fails as root, and `chrt -f` is refused even as root in this sandbox.
- Start Xvfb on `:99` before any run. A killed emulator makes the next boot print "may not have been shut down properly". That is expected.
- Boot with audio off:
  `runuser -u macemutest -- env DISPLAY=:99 HOME=/home/macemutest/bii-home XDG_RUNTIME_DIR=/tmp/runtime-macemutest /home/macemutest/<dir>/basilisk68k --config <prefs>`. Copy the build output into `<dir>` first. `macemutest` cannot read `/root`.
- The prefs file must be readable by `macemutest`, so put it in `/tmp`. The System 7 test prefs: `rom /home/macemutest/roms/IICI.ROM`, `disk /home/macemutest/bii-hdd/system7-test.img`, `ramsize 67108864`, `cpu 4`, `fpu true`, `ignoresegv true`, `nogui true`, `nocdrom true`, `nosound true`. With `fpu false`, the IIci ROM prints "This ROM seems to require an FPU". The old binary does the same.
- `--nogui` is headless on its own. An optional `true` or `false` after it is consumed (`src/Unix/main_unix.cpp:339-352`). Without `--nogui`, the settings window blocks a headless run.
- TUN/TAP needs `CAP_NET_ADMIN`. Create `/dev/net/tun` (char 10:200, mode 666), then run with `setpriv --reuid=1001 --regid=1001 --clear-groups --inh-caps +net_admin --ambient-caps +net_admin -- <command>`. Without the capability, a blocking "Cannot attach to Ethernet card" dialog appears.
- Screenshot: Xvfb `import -window root -display :99 <file>`. Headless sway: `grim -o HEADLESS-1 <file>`. `swaymsg seat seat0 cursor` does not give the seat a pointer (`swaymsg -t get_seats` shows `capabilities: 0`), so clicks need a `zwlr_virtual_pointer_v1` client. `wlrctl pointer` moves are relative, and its virtual pointer lasts only as long as its process.
- ROMs are in `/home/macemutest/roms/`: `IICI.ROM`, `Q900.ROM`, `mac_oldworld_rom4mb.rom`, `newworld86.rom`. HDD images are in `/home/macemutest/bii-hdd/`. Boot from a copy of `system7-fresh.img`. A boot writes to the disk, and a booted image may stop booting.
- The sandbox has no ALSA device. With `nosound false`, the emulator fails with "No audio device found". A black 640x480 Xvfb window also appears with an older binary, so it is a sandbox display issue.
- Full GUI testing needs Xorg and Wayland (sway). PipeWire is the preferred sound system. Xvfb is used for boot tests. Headless sway works for Wayland runs: `WLR_BACKENDS=headless WLR_LIBINPUT_NO_DEVICES=1 WLR_RENDERER=pixman sway -c /dev/null`, with `XDG_RUNTIME_DIR` set. The socket is created root-only, so `chmod` it for `macemutest`. Xwayland is not installed here. Synthetic pointer input does not exercise pointer confinement reliably (see `completed.md`, Video, audio, network and input).
- Sandbox results are not the user's results. The user tests on another machine with their own build.

## Repo notes

- `origin` is `nerdistmonk/basilisk68k`. The `upstream` remote is `kanjitalk755/macemu`. basilisk68k is a separate project, and nothing is synced from upstream.
- Use `git log --all` without a path filter. Path-filtered logs miss the history from before the flatten (`f53a9e6a`).
- `src/imgui/` is vendored Dear ImGui v1.93.1, unmodified apart from the added `imconfig.h` and `LICENSE`. Do not edit it. Replace it by re-vendoring a release.
- CMake tracks header dependencies, so header edits rebuild the objects that use them.
- The standalone GUI sources are compiled with `STANDALONE_GUI` for `basilisk68kGUI` (`BII_GUI_SOURCES` in `src/Unix/CMakeLists.txt`).
- Line endings: `src/Unix/tinyxml2.cpp` is CRLF. `src/Unix/tinyxml2.h` is ASCII.
