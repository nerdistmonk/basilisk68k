# basilisk68k plan

This file lists open items only. Finished work is in `completed.md`.

BasiliskII (68k) is the only emulator in this repo. It is Linux x86_64 only, built with GCC and CMake, and uses SDL3 and Dear ImGui (vendored in `src/imgui`).

## Status

- `origin/master` is at `9f9c3303`, the CMake port.
- In progress: none. Step 8 is done: GTK3 is removed, and the settings window is Dear ImGui on SDL3. Step 3 is done and committed as `9f9c3303`: CMake replaces autotools, and autotools is removed. Not started: step 9.
- Uncommitted: the unused x86 FPU core is deleted, with its `FPU_X86` branches (`src/uae_cpu/fpu/`). It is verified by preprocessing, see `completed.md`. Waiting for a commit instruction.

## Resume

1. `cd /root/basilisk68k && git status && git log --oneline -15`.
2. Read Working rules and Open decisions.
3. Ask the open decisions one at a time with `ask_user`. Explain each one first. Do not start any behaviour change before an answer.
4. To build and run, follow Environment.

`plan.md` is the durable record. Session checkpoints are not in the repo and may not exist in a new session.

## Open decisions

None.

## Open verification

- The standalone `BasiliskIIGUI` ignores `--config`. Only `main_unix` sets `UserPrefsPath` (`src/Unix/prefs_unix.cpp:144`), so the standalone reads `$HOME/.basilisk_ii_prefs`. This predates step 8.
- `--enable-vosf` (`-DENABLE_VOSF=ON` in CMake) has been run only with the CMake build. It compiles with 0 warnings and boots System 7 to the desktop under Xvfb with no fallback message. The autotools build is removed, so there is no comparison left. It stays an opt-in.
- Word accessors (`005c681f`) have no runtime boot check. They were checked with 4M equivalence cases, a host clean rebuild, the `gcc:16.2.0` container build and a headless `--nogui` run.
- Open question: whether an odd guest PC can reach `GET_OPCODE` (`src/uae_cpu/newcpu.h:113`), which calls `do_get_mem_word_unswapped`.
- The `gcc:16.2.0` container build passes with the CMake build (0 warnings, 0 errors, standalone GUI on). It predates the uncommitted x86 FPU removal, which is built with g++-14 only. The user's GCC 16.2.1 has not been tested.
- `WITH_LIBVHD` has not been built. libvhd is not installed in the sandbox, so configure stops with a clear find_library error.
- The settings window's volume drag reorder and About dialog have not been checked at runtime.

## Recorded limits

These were left as they are, by the user's choice. Details are in `unimplemented.md`.

- Guest TCP ISNs are predictable. libslirp uses a counter (`src/libslirp/src/tcp_subr.c:50`, marked `/* wrong */`), not an RNG, and the shim has no RNG. Recorded in `8f70cedb`.
- Sony and Disk warnings `SonyStatus(43)`, `SonyControl(100)` and `DiskControl(100)`. The codes are unknown (`src/sony.cpp:471-472,537-538`, `src/disk.cpp:434-435`).
- gdb: Z2–Z4 watchpoints are not implemented. STOP blocks until an interrupt, and the window is not pumped while halted. The SIGSEGV path calls `gdb_stub_shutdown` from a signal handler. This is an accepted risk, and a lock-window self-deadlock is not ruled out.

## Steps

Phase 1 is steps 1–7, Phase 2 is step 8, and Phase 3 is step 9. Steps 1, 2, 4, 5, 6 and 7 are finished or moot. Their details are in `completed.md`.

| # | Step | Status | Notes |
|---|---|---|---|
| 3 | Port BasiliskII to CMake, GCC only | Done, committed as `9f9c3303`. `src/Unix/CMakeLists.txt` replaces `configure.ac` and `Makefile.in`, and the autotools files are removed. | Full parity was checked: the config macros, the generated CPU sources (byte-identical), the compile flags and defines per file, the object set, and boots (JIT on and off, VOSF, standalone GUI). Details are in `completed.md`. `readme.md` is updated in this step, at the user's request. |
| 8 | Port the config GUI from GTK3 to SDL3 | Done. Dear ImGui v1.93.1 (`src/imgui`, unmodified) on SDL3 is the only settings window. GTK3 and its dependencies are removed. Details are in `completed.md`. | The user chose the port over a cut-down vendored GTK3, and dropped the step 5 test gate. |
| 9 | AU/X MMU support | Not started. | Depends only on Phase 1. |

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
- Run BasiliskII as `macemutest`, not root.
- The decisions recorded in `completed.md` are the user's. Do not reverse them without asking.

## Environment

- Compiler: GCC 16.2.0 is the reference for verification. Source: the Docker Hub image `gcc:16.2.0` (`docker pull gcc:16.2.0`), because the GNU tarball mirror was unreachable from the sandbox. The host's `g++-14` (GCC 14.2.0) builds locally (`-DCMAKE_CXX_COMPILER=g++-14`). No `-std` flag is set, so the compiler default applies. The default `g++` is GCC 13.3.0.
- SDL3 3.4.20 is at `/opt/sdl3`. Every CMake configure needs `PKG_CONFIG_PATH=/opt/sdl3/lib/pkgconfig`. Without it, configure fails with `Package 'sdl3', required by 'virtual:world', not found`.
- Build: `PKG_CONFIG_PATH=/opt/sdl3/lib/pkgconfig cmake -S src/Unix -B build -DCMAKE_CXX_COMPILER=g++-14 && cmake --build build -j2`. Add `-DENABLE_STANDALONE_GUI=ON` for the standalone GUI. Expect 0 errors and 0 warnings.
- CMake writes `config.h` and the generated CPU sources (`cpudefs.cpp`, `cpuemu.cpp`, `cputbl.h`, `cpustbl.cpp`, `compemu.cpp`, `compstbl.cpp`, `comptbl.h`) into the build directory. A `config.h` left in `src/Unix` by an old autotools build stops configure with an error. Delete it.
- Option probes (`src/Unix/cmake/tests/`) are run during configure and cached. Delete the build directory to rerun them.
- GCC 16 check (container), on a scratch copy so build output stays out of the repo: `rm -rf /tmp/gcc16 && mkdir /tmp/gcc16 && cp -a /root/basilisk68k/src /tmp/gcc16/ && rm -f /tmp/gcc16/src/Unix/config.h`, then `docker run --rm -v /tmp/gcc16/src:/src -v /opt/sdl3:/opt/sdl3 -w /src gcc:16.2.0 bash -c 'apt-get update -qq >/dev/null 2>&1 && apt-get install -y -qq cmake >/dev/null 2>&1; PKG_CONFIG_PATH=/opt/sdl3/lib/pkgconfig cmake -S Unix -B /src/build-container -DCMAKE_C_COMPILER=gcc -DCMAKE_CXX_COMPILER=g++ && cmake --build /src/build-container -j2'`. The image has no cmake, so apt installs it. Start the Docker daemon first if `docker info` fails.
- Run as `macemutest`. The SCHED_FIFO tick thread fails as root, and `chrt -f` is refused even as root in this sandbox.
- Start Xvfb on `:99` before any run. A killed emulator makes the next boot print "may not have been shut down properly". That is expected.
- Boot with audio off:
  `runuser -u macemutest -- env DISPLAY=:99 HOME=/home/macemutest/bii-home XDG_RUNTIME_DIR=/tmp/runtime-macemutest /home/macemutest/bii-cmake/BasiliskII --config <prefs>`. Copy the build output there first. `macemutest` cannot read `/root`.
- The prefs file must be readable by `macemutest`, so put it in `/tmp`. The System 7 test prefs: `rom /home/macemutest/roms/IICI.ROM`, `disk /home/macemutest/bii-hdd/system7-test.img`, `ramsize 67108864`, `cpu 4`, `fpu true`, `ignoresegv true`, `nogui true`, `nocdrom true`, `nosound true`. With `fpu false`, the IIci ROM prints "This ROM seems to require an FPU". The old binary does the same.
- `--nogui` is headless on its own. An optional `true` or `false` after it is consumed (`src/Unix/main_unix.cpp:338-350`). Without `--nogui`, the settings window blocks a headless run.
- TUN/TAP needs `CAP_NET_ADMIN`. Create `/dev/net/tun` (char 10:200, mode 666), then run with `setpriv --reuid=1001 --regid=1001 --clear-groups --inh-caps +net_admin --ambient-caps +net_admin -- <command>`. Without the capability, a blocking "Cannot attach to Ethernet card" dialog appears.
- Screenshot: Xvfb `import -window root -display :99 <file>`. Headless sway: `grim -o HEADLESS-1 <file>`. `swaymsg seat seat0 cursor` does not give the seat a pointer (`swaymsg -t get_seats` shows `capabilities: 0`), so clicks need a `zwlr_virtual_pointer_v1` client. `wlrctl pointer` moves are relative, and its virtual pointer lasts only as long as its process.
- ROMs are in `/home/macemutest/roms/`: `IICI.ROM`, `Q900.ROM`, `mac_oldworld_rom4mb.rom`, `newworld86.rom`. HDD images are in `/home/macemutest/bii-hdd/`.
- The sandbox has no ALSA device. With `nosound false`, the emulator fails with "No audio device found". A black 640x480 Xvfb window also appears with an older binary, so it is a sandbox display issue.
- Full GUI testing needs Xorg and Wayland (sway). PipeWire is the preferred sound system. Xvfb is used for boot tests. Headless sway works for Wayland runs: `WLR_BACKENDS=headless WLR_LIBINPUT_NO_DEVICES=1 WLR_RENDERER=pixman sway -c /dev/null`, with `XDG_RUNTIME_DIR` set. The socket is created root-only, so `chmod` it for `macemutest`. Xwayland is not installed here. Synthetic pointer input does not exercise pointer confinement reliably (see `completed.md`, Input).
- Sandbox results are not the user's results. The user tests on another machine with their own build.

## Repo notes

- `origin` is `nerdistmonk/basilisk68k`. basilisk68k is a separate project from `kanjitalk755/macemu`, and there is no upstream sync.
- Use `git log --all` without a path filter. Path-filtered logs miss the history from before the flatten (`f53a9e6a`).
- `src/imgui/` is vendored Dear ImGui v1.93.1, unmodified apart from the added `imconfig.h` and `LICENSE`. Do not edit it. Replace it by re-vendoring a release.
- CMake tracks header dependencies, so header edits rebuild the objects that use them.
- The standalone GUI sources are compiled with `STANDALONE_GUI` for `BasiliskIIGUI` (`BII_GUI_SOURCES` in `src/Unix/CMakeLists.txt`).
- Line endings: `src/Unix/tinyxml2.cpp` is CRLF. `src/Unix/tinyxml2.h` is ASCII.
- Lesson: an `#ifdef SHEEPSHAVER` block can sit next to a 68k definition. Removing the block removed the `VIDEO_DEPTH_*` enum in `src/CrossPlatform/video_blit.h`, and it was restored. Check each removed block against `git show <commit>:<file>`.
