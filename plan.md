# basilisk68k plan

This file lists open items only. Finished work is in `completed.md`.

BasiliskII (68k) is the only emulator in this repo. It is Linux x86_64 only, built with GCC, and uses SDL3 and GTK3.

## Status

- `origin/master` is at `be4fc12c`. The hotkey removal and click-to-grab rework (step 6) are uncommitted. Commit and push only on instruction. The user chose to keep `ad53edfc` and `59170b6c` (see `completed.md`, Closed by decision).
- The user ran the SDL3 build on their machine. Sound works, guest internet works, and Bryce 3D renders repeatedly with no sign of instability.
- In progress: step 6. Not started: steps 3, 8 and 9.

## Resume

1. `cd /root/basilisk68k && git status && git log --oneline -15`.
2. Read Working rules and Open decisions.
3. Ask the open decisions one at a time with `ask_user`. Explain each one first. Do not start Step 3 or any behaviour change before an answer.
4. To build and run, follow Environment.

`plan.md` is the durable record. Session checkpoints are not in the repo and may not exist in a new session.

## Open decisions

None. The decisions so far are recorded in `completed.md` under Closed by decision.

## Open verification

- Hotkey removal, click-to-grab with middle-click release, and Ctrl-Return fullscreen build with 0 errors and 0 warnings (`g++-14`). The standalone GUI also builds with 0 warnings, and it starts under Xvfb with no GTK builder errors. Runtime input behaviour is not verified. Under Xvfb the guest stays black at 100% CPU, even with the pre-change binary. The user must test on their machine.
- `--enable-vosf` builds (0 errors, 0 undefined references) but has not been run. It stays an unverified opt-in.
- Word accessors (`005c681f`) have no runtime boot check. They were checked with 4M equivalence cases, a host clean rebuild, the `gcc:16.2.0` container build and a headless `--nogui` run.
- Open question: whether an odd guest PC can reach `GET_OPCODE` (`src/uae_cpu/newcpu.h:113`), which calls `do_get_mem_word_unswapped`.
- The `gcc:16.2.0` container build has not been rerun since the autoconf changes (`59170b6c`, and the `BII_CROSS_SOCKLEN_T` removal). The user's GCC 16.2.1 has not been tested.

## Recorded limits

These were left as they are, by the user's choice. Details are in `unimplemented.md`.

- Guest TCP ISNs are predictable. libslirp uses a counter (`src/libslirp/src/tcp_subr.c:50`, marked `/* wrong */`), not an RNG, and the shim has no RNG. Recorded in `8f70cedb`.
- Sony and Disk warnings `SonyStatus(43)`, `SonyControl(100)` and `DiskControl(100)`. The codes are unknown (`src/sony.cpp:471-472,537-538`, `src/disk.cpp:434-435`).
- gdb: Z2–Z4 watchpoints are not implemented. STOP blocks until an interrupt, and the window is not pumped while halted. The SIGSEGV path calls `gdb_stub_shutdown` from a signal handler. This is an accepted risk, and a lock-window self-deadlock is not ruled out.

## Steps

Phase 1 is steps 1–7, Phase 2 is step 8, and Phase 3 is step 9. Steps 1, 2, 4, 5 and 7 are finished or moot. Their details are in `completed.md`.

| # | Step | Status | Notes |
|---|---|---|---|
| 3 | Port BasiliskII to CMake, GCC only | Not started. Scope: full parity, covering SDL3, the GTK3 UI, bincue and the generator chain. | Autotools is removed once CMake reaches parity (user decision). Generator chains become custom commands: `build68k` → `cpudefs.cpp`, `gencpu` → `cpuemu.cpp`, `gencomp` → `compemu.cpp`. The step text was written before the merge, so re-check it against the full-parity scope before starting. No CMake files exist yet. |
| 6 | Finish the SDL3 backend | In progress. System 7 boots under Xvfb with audio off. Hotkeys are removed (uncommitted). | Left-click grabs the mouse, middle-click releases it, and Ctrl-Return toggles fullscreen, the only key exception. All other hotkeys are gone, including Ctrl-Esc, Ctrl-F1, Ctrl-F5 and the `hotkey` pref. The remaining scope is not written down. Define it with the user before starting. |
| 8 | Port the config GUI from GTK3 to SDL3 | Not started. Chosen over Qt6. | Start after the step 5 parity tests exist. No parity tests exist yet. |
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

- Compiler: GCC 16.2.0 is the reference for verification. Source: the Docker Hub image `gcc:16.2.0` (`docker pull gcc:16.2.0`), because the GNU tarball mirror was unreachable from the sandbox. The host's `g++-14` (GCC 14.2.0) builds locally (`CXX=g++-14`, `-std=gnu++20`). The default `g++` is GCC 13.3.0.
- SDL3 3.4.20 is at `/opt/sdl3`. Every configure run needs `PKG_CONFIG_PATH=/opt/sdl3/lib/pkgconfig`. Without it, configure fails with `SDL 3.0 or newer is required`.
- Build: `cd src/Unix && NO_CONFIGURE=1 ./autogen.sh && CXX=g++-14 PKG_CONFIG_PATH=/opt/sdl3/lib/pkgconfig ./configure && make clean && make -k -j8`. Add `--enable-standalone-gui` for the standalone GUI. Expect 0 errors, 0 warnings and 0 undefined references (`e3699cea`).
- `configure` and `Makefile` are gitignored and generated. After any `configure.ac` edit, regenerate with `autogen.sh` and reconfigure before trusting a build. A stale `configure` kept linking `-lrt` until it was regenerated.
- `autoupdate FILE` rewrites FILE in place. Run it only on a scratch copy.
- GCC 16 check (container), on a scratch copy so build output stays out of the repo: `rm -rf /tmp/gcc16 && cp -a /root/basilisk68k/src /tmp/gcc16`, then `docker run --rm -v /tmp/gcc16:/src -v /opt/sdl3:/opt/sdl3 -w /src/Unix gcc:16.2.0 bash -c 'ln -sf "$(command -v g++)" /usr/local/bin/g++-14; make clean; make -k -j2'`. The symlink is needed because this tree was configured with `CXX=g++-14`. Start the Docker daemon first if `docker info` fails.
- Run as `macemutest`. The SCHED_FIFO tick thread fails as root, and `chrt -f` is refused even as root in this sandbox.
- Start Xvfb on `:99` before any run. A killed emulator makes the next boot print "may not have been shut down properly". That is expected.
- Boot with audio off:
  `runuser -u macemutest -- env DISPLAY=:99 HOME=/home/macemutest/bii-home XDG_RUNTIME_DIR=/tmp/runtime-macemutest /root/basilisk68k/src/Unix/BasiliskII --config <prefs>`
- The prefs file must be readable by `macemutest`, so put it in `/tmp`. The System 7 test prefs: `rom /home/macemutest/roms/IICI.ROM`, `disk /home/macemutest/bii-hdd/system7-test.img`, `ramsize 67108864`, `cpu 4`, `fpu true`, `ignoresegv true`, `nogui true`, `nocdrom true`, `nosound true`. With `fpu false`, the IIci ROM prints "This ROM seems to require an FPU". The old binary does the same.
- `--nogui` is headless on its own. An optional `true` or `false` after it is consumed (`src/Unix/main_unix.cpp:382-397`). Without `--nogui`, the GTK prefs window blocks a headless run.
- TUN/TAP needs `CAP_NET_ADMIN`. Create `/dev/net/tun` (char 10:200, mode 666), then run with `setpriv --reuid=1001 --regid=1001 --clear-groups --inh-caps +net_admin --ambient-caps +net_admin -- <command>`. Without the capability, a blocking "Cannot attach to Ethernet card" dialog appears.
- Screenshot: `import -window root -display :99 <file>`.
- ROMs are in `/home/macemutest/roms/`: `IICI.ROM`, `Q900.ROM`, `mac_oldworld_rom4mb.rom`, `newworld86.rom`. HDD images are in `/home/macemutest/bii-hdd/`.
- The sandbox has no ALSA device. With `nosound false`, the emulator fails with "No audio device found". A black 640x480 Xvfb window also appears with an older binary, so it is a sandbox display issue.
- Full GUI testing needs Xorg and Wayland (sway). PipeWire is the preferred sound system. Only Xvfb has been used so far.
- Sandbox results are not the user's results. The user tests on another machine with their own build.

## Repo notes

- `origin` is `nerdistmonk/basilisk68k`. `upstream` is `kanjitalk755/macemu`, kept for reference only. It still has `BasiliskII/`.
- Use `git log --all` without a path filter. Path-filtered logs miss the history from before the flatten (`f53a9e6a`).
- Open: after the flatten (`f53a9e6a`), merges from `upstream` conflict on every moved file. No merge plan exists.
- Removed (uncommitted): the root `Makefile` and `BasiliskII.spec`, with their CVS-based `tarball` and `rpm` targets. See `completed.md`.
- `g_resource.cpp` is generated by a rule in `src/Unix/Makefile.in:256`. It is not tracked. Do not edit it.
- The Makefiles do not track header dependencies. Run `make clean` after header edits.
- The standalone GUI uses the `.guio` pattern rule (`src/Unix/Makefile.in:172`) over `GUI_SRCS` (`src/Unix/Makefile.in:45`).
- Line endings: `src/Unix/tinyxml2.cpp` is CRLF. `src/Unix/tinyxml2.h` is ASCII.
- Lesson: an `#ifdef SHEEPSHAVER` block can sit next to a 68k definition. Removing the block removed the `VIDEO_DEPTH_*` enum in `src/CrossPlatform/video_blit.h`, and it was restored. Check each removed block against `git show <commit>:<file>`.
