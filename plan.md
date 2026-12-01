# basilisk68k plan

This file lists open items only. Finished work is in `completed.md`.

BasiliskII (68k) is the only emulator in this repo. It is Linux x86_64 only, built with GCC, and uses SDL3 and Dear ImGui (vendored in `src/imgui`).

## Status

- `origin/master` is at `04add558`.
- In progress: none. Step 8 is done: GTK3 is removed, and the settings window is Dear ImGui on SDL3. Not started: steps 3 and 9. Step 3 scope is set to full parity.

## Resume

1. `cd /root/basilisk68k && git status && git log --oneline -15`.
2. Read Working rules and Open decisions.
3. Ask the open decisions one at a time with `ask_user`. Explain each one first. Do not start Step 3 or any behaviour change before an answer.
4. To build and run, follow Environment.

`plan.md` is the durable record. Session checkpoints are not in the repo and may not exist in a new session.

## Open decisions

None. The decisions so far are recorded in `completed.md` under Closed by decision.

## Open verification

- The standalone `BasiliskIIGUI` ignores `--config`. Only `main_unix` sets `UserPrefsPath` (`src/Unix/prefs_unix.cpp:144`), so the standalone reads `$HOME/.basilisk_ii_prefs`. This predates step 8.
- `--enable-vosf` builds (0 errors, 0 undefined references) but has not been run. It stays an unverified opt-in.
- Word accessors (`005c681f`) have no runtime boot check. They were checked with 4M equivalence cases, a host clean rebuild, the `gcc:16.2.0` container build and a headless `--nogui` run.
- Open question: whether an odd guest PC can reach `GET_OPCODE` (`src/uae_cpu/newcpu.h:113`), which calls `do_get_mem_word_unswapped`.
- The `gcc:16.2.0` container build has not been rerun since the autoconf changes (`59170b6c`, and the `BII_CROSS_SOCKLEN_T` removal), the pointer confinement change (`6c460448`), the GTK removal (`5cb62c6a`), the `dist/` removal (`3f368095`) or the row and label fixes (`04add558`). The user's GCC 16.2.1 has not been tested.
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
| 3 | Port BasiliskII to CMake, GCC only | Not started. Scope: full parity, covering SDL3, the settings window (Dear ImGui), bincue and the generator chain. | Autotools is removed once CMake reaches parity (user decision). Generator chains become custom commands: `build68k` → `cpudefs.cpp`, `gencpu` → `cpuemu.cpp`, `gencomp` → `compemu.cpp`. The step text was written before the merge, so re-check it against the full-parity scope before starting. No CMake files exist yet. Update `readme.md` in this step, at the user's request: Build Requirements is still TBA, and the build instructions describe `autogen.sh`. |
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
- The Makefiles do not track header dependencies. Run `make clean` after header edits.
- The standalone GUI uses the `.guio` pattern rule (`src/Unix/Makefile.in:158`) over `GUI_SRCS` (`src/Unix/Makefile.in:42`).
- Line endings: `src/Unix/tinyxml2.cpp` is CRLF. `src/Unix/tinyxml2.h` is ASCII.
- Lesson: an `#ifdef SHEEPSHAVER` block can sit next to a 68k definition. Removing the block removed the `VIDEO_DEPTH_*` enum in `src/CrossPlatform/video_blit.h`, and it was restored. Check each removed block against `git show <commit>:<file>`.
