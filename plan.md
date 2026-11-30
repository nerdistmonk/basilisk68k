# basilisk68k plan

BasiliskII (68k) is the only emulator in this repo. It is Linux-only, built with GCC, and uses SDL3 and GTK3. SheepShaver, SDL1/SDL2 and GTK2 code are removed. The previous version of this file is in git at `17522d52`.

## Status

- Latest commit on `master` is the newest one in `git log`. It contains the dead-code removals and the fixes listed below. Earlier commits are in the Recent commits line.
- Included in the latest commit: removal of dead SPARC, MSVC and `POWERPC_ROM` code, plus `runtool.c` and `linux-x86_64.ld`. The disabled `&& 0` / `#if 0` blocks in `compemu_support.cpp` and `sysdeps.h` are removed, as is the non-Linux `#else` arm of `prefs_unix.cpp`, and the always-true `#ifdef USE_SDL_AUDIO` guards (see Other removals). It also has the About label fix, the `--help` `--break` relabel, the `--help` default fix, the man page date, and the README Raspberry Pi link removal. The GCC 16 build fix is in `074c1f03`. Its details are in the Verification log.
- Recent commits: `44acc71b` and `7d03e48f` (docs), `074c1f03` (GCC 16 build fix), `604d10c1` and `c06869d8` (OSS/ESD removal), `868ca3fc` (missing-ROM handling), `2975ad6d` (ROM lookup decision), `934a2c4c` (ROM lookup falls back to the executable's directory), `e3699cea` (36 build warnings fixed).
- Done: step 1 (`25aca163`). Step 7 (`7f5b16f5`) went ahead before steps 5 and 6, at the user's direction.
- In progress: step 6, the SDL3 backend. System 7 boots under Xvfb with audio off.
- Not verified: step 5, GTK3 parity.
- Not started: steps 3, 8 and 9. Step 3 needs a scope decision.
- Dropped: step 2, the SheepShaver merge (cancelled by the user). Moot: step 4.
- No emulator or Xvfb is running.

## Resume

1. `cd /root/basilisk68k && git status && git log --oneline -15`.
2. Read Working rules and Open decisions.
3. Ask the open decisions one at a time, with `ask_user`. Do not start Step 3 or any behaviour change before an answer.
4. To build and run, follow Environment.

Session checkpoints are in `/root/.copilot/session-state/8841f8c062c34eb1ac7654b99c764d63/checkpoints/` (see `index.md`). A new session may not have them.

## Open decisions

Each needs the user's answer. Ask one at a time, recommended option first.

1. **Step 3 (CMake) scope**, decided: full parity (SDL3, GTK3 UI, bincue and the generator chain). The step text was written before the merge, so re-check it against this scope when starting.
2. **Small fixes**, five made (in the latest commit), none open:
   - `--help` labels `--break` as `OFFSET`, not `ADDRESS` (`src/Unix/main_unix.cpp:326`). The value is a ROM offset (`src/rom_patches.cpp:46`). Fixed, by the user's choice (in the latest commit). The man page already said `offset`.
   - `--help` `[default=...]` now shows the built-in default, not the value from the prefs file. Fixed, by the user's choice (in the latest commit). `usage()` resets the prefs list and loads only the defaults (`src/Unix/main_unix.cpp:320-333`).
   - The man page date was "January, 2002". Changed to "November, 2026", by the user's choice (in the latest commit). It is the `.TH` line in `src/Unix/BasiliskII.1:1`.
   - Root `README.md` linked Raspberry Pi users to `vaccinemedia/macemu`. Removed, by the user's choice (in the latest commit). The repo exists, but it is a fork of upstream that still includes SheepShaver.
   - About text: fixed, in the latest commit. `ABOUT_VIDEO` and `ABOUT_AUDIO` in `src/Unix/prefs_editor_gtk3.cpp:105-106` were swapped, so the dialog read "Built with SDL 3 audio and video". By the user's choice it now reads "Built with SDL 3 video and audio".
3. **Dead code left after the removal**, not decided yet:
   - Disabled `&& 0` and `#if 0` blocks at `src/uae_cpu/compiler/compemu_support.cpp:80` and `:5611`, and `src/Unix/sysdeps.h:215`. Removed, by the user's choice (in the latest commit).
   - The non-Linux `#else` at `src/Unix/prefs_unix.cpp:237`. Removed, by the user's condition (in the latest commit). See Other removals.
   - Always-true `#ifdef USE_SDL_AUDIO` guards. Removed, by the user's choice (in the latest commit). See Other removals.
   - The `--with-sdl1` and `--with-gtk=2` error guards in `configure.ac`. Kept, by the user's choice. Each exits with an error for a removed option.

Open verification, no decision needed:
- Keyboard in a full SDL3 run. Sound was confirmed by the user on their machine (see Verification log). The sandbox has no ALSA device, so it was not tested there.
- Step 5, GTK3 parity. No parity tests exist. The old editor is `git show d1ded420:BasiliskII/src/Unix/prefs_editor_gtk.cpp`.
- Non-pthread build, not rechecked since `7f5b16f5`. `--enable-vosf` builds but was not run.
- Standalone GUI may log GTK CRITICAL warnings. Not reproduced in this pass, and the cause is not confirmed. Not fixed.
- slirp: guest DHCP and TCP from a System 7 image not tested. Unknown whether guest TCP ISNs depend on the shim's non-cryptographic RNG.
- Accessor speed after `9f4f4f88` was never measured.

Recorded limits, left as they are by user choice (details in `unimplemented.md`, emulator and GDB sections):
- Sony and Disk warnings `SonyStatus(43)`, `SonyControl(100)` and `DiskControl(100)`. The codes are unknown (`src/sony.cpp:471-472,537-538`, `src/disk.cpp:434-435`).
- gdb: Z2–Z4 watchpoints are not implemented. STOP blocks until an interrupt. The window is not pumped while halted. The SIGSEGV path calls `gdb_stub_shutdown` from a signal handler (accepted risk; a lock-window self-deadlock is not ruled out).

Repo:
- After the flatten (`f53a9e6a`), merges from `upstream` conflict on every moved file. No merge plan exists.

## Steps

Phase 1 is steps 1–7, Phase 2 is step 8, Phase 3 is step 9.

| # | Step | Status | Commit or note |
|---|---|---|---|
| 1 | Drop non-Linux platforms | Done | `25aca163` |
| 2 | Merge SheepShaver into BasiliskII | Dropped | See Step 2 notes below |
| 3 | Port BasiliskII to CMake, GCC only | Not started; scope set to full parity | Autotools is removed once CMake reaches parity (user decision). Generator chains become custom commands: `build68k` → `cpudefs.cpp`, `gencpu` → `cpuemu.cpp`, `gencomp` → `compemu.cpp`. No CMake files exist yet. |
| 4 | Direct addressing as the SheepShaver default | Moot | `85901388` touched only SheepShaver, which `7f5b16f5` removed |
| 5 | GTK3 config parity with GTK2 | Not verified | The check came after GTK2 was removed. Parity tests were meant to gate step 7; the gate was bypassed. |
| 6 | Finish the SDL3 backend | In progress | `9e0d344a` removed SDL1, X11, fbdev and `--disable-sdl-video`. See Verification log. |
| 7 | Remove GTK2 and SDL2 code | Done | `7f5b16f5`, at the user's direction |
| 8 | Port the config GUI from GTK3 to SDL3 | Not started | Chosen over Qt6. Start after the step 5 parity tests exist. |
| 9 | AU/X MMU support | Not started | Depends only on Phase 1 |

### Step 2 notes

The user cancelled the SheepShaver merge. Old design notes are in `git show f4f9b083:plan.md`. The uncommitted PPC work is archived in the session folder (`files/step2-archive/`), not in the repo.

Kept from step 2, in `909e4c44`:
- Interrupt flags use GCC `__atomic` builtins instead of the `intflag_lock` mutex. `TakeInterruptFlag` is one atomic fetch-and. `intlev()` and `SPCFLAGS_TEST` use atomic loads.
- `tick_inhibit` is an atomic bool.

Earlier notes report ThreadSanitizer runs with no races on these, and a 68040 config with sound on (PipeWire). Those runs were not repeated.

## Decisions made

These are the user's decisions. Do not reverse them without asking.

- **Platform.** Linux only. Removed: MacOSX, Windows, BeOS, AmigaOS and BSD directories, branches, keycode sections and build logic. A non-Linux configure host gets `AC_MSG_ERROR`. Done in `25aca163`.
- **Also removed.** SPARC, ia64, alpha, mips, s390 and hppa code; native-68k everywhere; `HAVE_IPA`; `tests/`; macOS JIT variants; `powerrom_cpu/`; `freebsd-i386.ld`; `cxmon/`; `DerivedData/` and the Xcode block; the sheep_net driver (`src/Unix/Linux/NetDriver/`).
- **Kept.** The sparsebundle code, with the macOS locking stripped. `build/` in `.gitignore`. The Timothy J. Wood credit at `sigsegv.cpp:7`. The copyright headers at `prefs_unix.cpp:4` and `prefs_editor_gtk3.cpp:3`.
- **README.** Acknowledgements restored, alphabetical from Bassotto to Sliczniak. The Windows-contact paragraph stays removed. The file stays UTF-8. Its baseline was ISO-8859-1.
- **Video.** SDL3 is the only backend. `--with-sdl1` exits with an error.
- **Audio.** SDL3 is the only audio backend. `--enable-sdl-audio` and `--with-esd` are removed, along with `src/Unix/audio_oss_esd.cpp` and `src/Unix/m4/esd.m4`. The `dsp` and `mixer` prefs are removed. An old prefs file with these keys prints `WARNING: Unknown preferences keyword`. The dummy backend remains for builds without pthreads. The About macros in `prefs_editor_gtk3.cpp` assume SDL audio, so the `no audio` branch is removed. Committed in `c06869d8` and `604d10c1`.
- **Ethernet.** The `ether` dropdown lists `tap*` names, plus `slirp` when built with it. An unknown device prints a warning, not a dialog. sheep_net was removed rather than also listing `tun` and `vde`.
- **Hotkeys.** The Ctrl-Tab suspend hotkey is removed. Ctrl-Tab now sends Tab (0x30) to the guest. The suspend and resume stubs are gone. Under SDL, `frameskip 0` behaves like 1.
- **Video depth.** `VIDEO_DRV_DEPTH` uses only `SDL_GetPixelFormatDetails`. The `SDL_VERSION_ATLEAST` SDL1/SDL2 branch in `video_vosf.h` is removed.
- **Phase 2.** The config GUI targets SDL3, not Qt6.
- **Layout.** `BasiliskII/` was flattened into the root (`f53a9e6a`). The local directory is `basilisk68k`.
- **ROM lookup.** With no `rom` line, the ROM is read from the launch directory, then from the executable's directory (`open_default_rom()`, `src/Unix/main_unix.cpp:88`). An explicit `rom` path never falls back. The GUI Start check uses the same lookup (`cb_start`, `src/Unix/prefs_editor_gtk3.cpp:423`). Done in `934a2c4c`.
- **Missing ROM.** In GUI mode, `ErrorAlert` (`src/Unix/main_unix.cpp:1097`) keeps the modal dialog. When headless (`--nogui`), it prints `ERROR: Cannot open ROM file.` and opens no dialog. The exit status is 1 for a missing or invalid ROM (`quit_status`, `main_unix.cpp:819`). With no display, GTK exits 1 before the ROM check. Left as is, by the user's choice. Committed in `868ca3fc`.
- **PowerPC host.** Kept, by the user's choice. The PowerPC code in `src/CrossPlatform/sigsegv.cpp`, `src/Unix/sysdeps.h` and `configure.ac` stays.
- **Dead old-system code.** Removed, by the user's choice: the SPARC asm in `src/uae_cpu/m68k.h` and `gencpu.c`, `MSVC_INTRINSICS`, the `POWERPC_ROM` guards, `src/Unix/Linux/runtool.c` and `src/Unix/ldscripts/linux-x86_64.ld`. In the latest commit. See Other removals.
- **Disabled code blocks.** Removed, by the user's choice: the `RECORD_REGISTER_USAGE` profiler and its helpers in `compemu_support.cpp` (enabled only under `&& 0`), the disabled `sbrk` branch of `do_alloc_code` with `CODE_ALLOC_*`, and the `#if 0` x86 `testandset` in `sysdeps.h`, and the non-Linux `#else` arm of `src/Unix/prefs_unix.cpp`, which duplicated the Linux arm. In the latest commit. See Other removals.
- **Always-true SDL audio guards.** Removed, by the user's choice: the `#ifdef USE_SDL_AUDIO` guards in `bincue.cpp`, `bincue.h`, `emul_op.cpp` and `main_unix.cpp`, and the `USE_SDL_AUDIO || USE_SDL_VIDEO` guard on the `my_sdl.h` include in `prefs_editor_gtk3.cpp`. `configure.ac` always defines both macros, so the guarded code always compiled. In the latest commit. See Other removals.
- **About text.** `ABOUT_VIDEO` and `ABOUT_AUDIO` were swapped in `src/Unix/prefs_editor_gtk3.cpp`. The user chose to fix the labels, so the About dialog reads "Built with SDL 3 video and audio". In the latest commit.
- **Step 3 scope.** Full parity: the CMake build covers SDL3, the GTK3 UI, bincue and the generator chain, before Autotools is removed. The user chose this over a default-build-only port.
- **`--help` defaults.** `[default=...]` shows the built-in value, not the prefs file's value, by the user's choice. `usage()` resets the prefs list and loads only the defaults. It runs both before and after `PrefsInit`, so the reset covers both call sites. In the latest commit.
- **Man page date and README link.** The man page date is now "November, 2026" (the sandbox date), not "January, 2002". The README's Raspberry Pi link to `vaccinemedia/macemu` is removed. Both by the user's choice, in the latest commit.
- **configure.ac error guards.** Kept, by the user's choice. `--with-sdl1` and `--with-gtk=2` still exit with an error, so an old script gets a clear message.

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

## Environment

- Compiler: GCC 16.2.0 is the reference compiler for verification. Source: the Docker Hub official image `gcc:16.2.0` (`docker pull gcc:16.2.0`). The GNU tarball from mirrorservice.org was unreachable from the sandbox, so the image was used instead. The user's build reports GCC 16.2.1, which has not been tested. The host's `g++-14` is used for the local build (`CXX=g++-14`, `-std=gnu++20`).
- SDL3 3.4.20 is at `/opt/sdl3`. Every configure run needs `PKG_CONFIG_PATH=/opt/sdl3/lib/pkgconfig`. Without it, configure fails with `SDL 3.0 or newer is required`.
- Build: `cd src/Unix && NO_CONFIGURE=1 ./autogen.sh && PKG_CONFIG_PATH=/opt/sdl3/lib/pkgconfig ./configure --with-sdl3 && make clean && make -k -j8`. Skip `autogen.sh` if `configure` exists. Add `--enable-standalone-gui` for the standalone GUI. Expect 0 errors, 0 warnings and 0 undefined references (`e3699cea`).
- GCC 16 check (container): `docker run --rm -v /root/basilisk68k/src:/src -v /opt/sdl3:/opt/sdl3 -w /src/Unix gcc:16.2.0 bash -c 'ln -sf "$(command -v g++)" /usr/local/bin/g++-14; make clean; make -k -j2'`. The symlink is needed because this tree was configured with `CXX=g++-14`. Start the Docker daemon first if `docker info` fails.
- `configure` and `Makefile` are gitignored and generated. Regenerate them with `autogen.sh`.
- Run as `macemutest`. The SCHED_FIFO tick thread fails as root, and `chrt -f` is refused even as root in this sandbox.
- Start Xvfb on `:99` before any run. A killed emulator makes the next boot print "may not have been shut down properly". That is expected.
- Boot with audio off:
  `runuser -u macemutest -- env DISPLAY=:99 HOME=/home/macemutest/bii-home XDG_RUNTIME_DIR=/tmp/runtime-macemutest /root/basilisk68k/src/Unix/BasiliskII --config <prefs>`
- The prefs file must be readable by `macemutest`, so put it in `/tmp`. The System 7 test prefs (recreate in `/tmp`): `rom /home/macemutest/roms/IICI.ROM`, `disk /home/macemutest/bii-hdd/system7-test.img`, `ramsize 67108864`, `cpu 4`, `fpu true`, `ignoresegv true`, `nogui true`, `nocdrom true`, `nosound true`.
- `--nogui` takes an explicit `true` or `false` (`src/Unix/main_unix.cpp:388-400`). Without `--nogui true`, the GTK prefs window blocks a headless run.
- TUN/TAP needs `CAP_NET_ADMIN`. Create `/dev/net/tun` (char 10:200, mode 666), then run with `setpriv --reuid=1001 --regid=1001 --clear-groups --inh-caps +net_admin --ambient-caps +net_admin -- <command>`. Without the capability, a blocking "Cannot attach to Ethernet card" dialog appears.
- Screenshot: `import -window root -display :99 <file>`.
- ROMs are in `/home/macemutest/roms/`: `IICI.ROM`, `Q900.ROM`, `mac_oldworld_rom4mb.rom`, `newworld86.rom`. HDD images are in `/home/macemutest/bii-hdd/`.
- The sandbox has no ALSA device. With `nosound false`, the emulator fails with "No audio device found".
- Full GUI testing needs Xorg and Wayland (sway). PipeWire is the preferred sound system. Only Xvfb has been used so far.
- Sandbox results are not the user's results. The user tests on another machine, with their own build.

## Verification log

"Runtime" means run under Xvfb as `macemutest`. "Build" means compile-only.

### User report (user's machine, not the sandbox)
- The user built basilisk68k with no issues (GCC 16.2.1 per the earlier log) and reports sound working with SDL3 audio. Not reproduced in the sandbox.

### Build
- Default SDL3 build: 0 errors and 0 warnings after `e3699cea` (clean rebuild). Before that, 79 warnings at `0293b6ff`. Standalone GUI: 91 warnings at `0293b6ff`, not rechecked since.
- OSS/ESD removal (`c06869d8`): 0 errors and 0 warnings after a clean rebuild with SDL3 audio only. `config.h` has `USE_SDL_AUDIO 1` and no ESD. `--help` shows no `sdl-audio` or `esd` options.
- GCC 16 (committed in `074c1f03`): `gcc:16.2.0` container, default C++20, no-GTK SDL3 build, clean: 0 errors and 0 warnings.
- Working tree with the dead-code removals (in the latest commit), `gcc:16.2.0` container, `make clean && make -j8`: the log shows `g++ (GCC) 16.2.0`, `EXIT 0`, and 0 errors and 0 warnings. The container's `g++-14` is a symlink to GCC 16.2.0. The copy matched the working tree. Before the fix, the same build failed with `PATH_MAX` undeclared (`main_unix.cpp:94`) and warned at `tinyxml2.h:155` (`-Wtemplate-id-cdtor`) and `extfs.cpp:704` (`-Wdeprecated-enum-enum-conversion`). The user's exact version, GCC 16.2.1, was not available. The Ubuntu PPA route failed: Launchpad is unreachable and `gcc-16` is not in noble's archive.
- GTK3 with `-std=gnu++20` (GCC 14 host, scratch copy of `src/`): clean, 0 errors and 0 warnings, and it links. `prefs_editor_gtk3.cpp` was compiled.
- Non-pthread build: fixed in `d1ded420`. Not rechecked since `7f5b16f5`.
- `--enable-vosf`: 0 errors and 0 undefined references. Not run.
- Preprocessing after `7f5b16f5`: 56 of 57 68k sources match HEAD. The one difference was an empty `migrate_screen_prefs()` in `src/SDL/video_sdl3.cpp`, a no-op for 68k. It was removed in `9e0d344a`.
- Pre-existing, not fixed: the `distribution` makefiles use `cvs export`, which does not match this git repo.

### Boot and display
- Runtime: System 7 boots to the colour desktop with audio off (`7f5b16f5`, and rechecked after `9e0d344a`, `f86ccd6b` and `0293b6ff`).
- Dead-code removal (in the latest commit): an Xvfb boot of System 7 (`IICI.ROM`, a 512 MB disk copy, 32 MB RAM, `nosound`, `nogui`) shows a black 640x480 window at 98% CPU. An older binary (`/home/macemutest/bin/BasiliskII`) gives the same black window under the same prefs, so this is a sandbox display issue, not a regression. It is not a boot proof. The user reported the build running on their machine.
- Missing ROM, headless, on the GCC 16.2.0 build: an explicit `rom` path that does not exist, and no `rom` line with no ROM in the launch directory, both print `ERROR: Cannot open ROM file.` and exit 1 (`src/Unix/main_unix.cpp:630-633`).
- OSS/ESD removal (`c06869d8`): headless boot to the desktop under Xvfb. The GTK Audio/Video tab shows only "Enable sound output". The old `dsp` and `mixer` lines print `WARNING: Unknown preferences keyword`.
- `9e0d344a`: `--display` is gone from `--help` and applies only to GTK windows (`src/Unix/main_unix.cpp:489`). `--disable-sdl-video` and `--enable-xf86-dga` are unknown options, so configure warns and ignores them. A legacy `fbdevicefile` line still loads and prints `WARNING: Unknown preferences keyword 'fbdevicefile'`.
- About text (in the latest commit): the labels were swapped, so the string read "Built with SDL 3 audio and video". The fix is at `src/Unix/prefs_editor_gtk3.cpp:105-106`. Compiled with `-DENABLE_GTK`: 0 errors and 0 warnings. `strings` on the object shows "Built with SDL 3 video and audio". The About dialog was not opened.
- `--help` `--break` label (in the latest commit): now `--break OFFSET` and "set ROM breakpoint at hexadecimal ROM offset" (`src/Unix/main_unix.cpp:326`). The parser reads hex (`main_unix.cpp:392-398`). Incremental `make -j8` in `src/Unix` exits 0 with no warnings, and `./BasiliskII --help` shows the new text.
- `--help` defaults (in the latest commit): with a prefs file that sets `ramsize 7777777`, `--help` and the unrecognized-option path (`--bogus`) both show `[default=8388608]`, the built-in value from `src/prefs_items.cpp:113`. Incremental `make -j8` exits 0 with no warnings.
- Man page date and README link (in the latest commit): `.TH` now reads "November, 2026" (`src/Unix/BasiliskII.1:1`). `man` is not installed here, so the change was checked by reading only. The README Raspberry Pi link is removed. `grep -rn vaccinemedia` finds no matches except this plan. `gh api repos/vaccinemedia/macemu` confirms the repo exists, is a fork of `kanjitalk755/macemu`, and last pushed on 2024-12-05.
- Version string: "Basilisk II V1.0 SDL3" (`src/include/version.h:27`).

### Input
- Mouse and ADB: the `#ifdef POWERPC_ROM` arm in `src/adb.cpp` is removed (`f86ccd6b`). The header it included does not exist, and the macro was defined nowhere. Runtime: xdotool moves the Mac cursor.
- Keycodes (`9c586a4d`): `src/SDL/keycodes` is now one SDL scancode to Mac keycode table, used by every SDL driver. It was keyed by X11 codes before, so keys were mistranslated (f, F10 and Escape were wrong). Runtime check (Xvfb, `keycodes true`): f→3, F10→109, Escape→53, a→0, Home→115, Left→59, Insert→114, Pause→113, PrintScrn→105, Right→60, Up→62, KP Enter→76.

### Network
- Runtime: `ether slirp` boots System 7 to the desktop (`0293b6ff`). `ether eth0` prints `WARNING: Unknown Ethernet device type eth0, Ethernet disabled`, and boot continues. `ether tun` with a stub `etherconfig` boots to the desktop with `CAP_NET_ADMIN`.
- slirp: vendored libslirp 4.9.7 (`src/libslirp/`) with a glib-free shim (`compat/glib-compat.c`). Glue is `src/Unix/slirp_glue.cpp`. Checked by a clean build with no libslirp warnings, an ASan/UBSan harness with 0 failures, and an emulator smoke test where a hostfwd accepts a TCP connect.
- Port forwards (`redir`) listen on `127.0.0.1` by default. The old code bound `0.0.0.0`, so this is a behaviour change. `redir_lan` opts into the LAN: it binds to `redir_lan_addr`, which defaults to `0.0.0.0` (`src/prefs_items.cpp:52-53,109`; bind logic at `src/Unix/ether_unix.cpp:837-844`). Added in `f451a745`. `README` documents both prefs.
- sshpty: `openpty` is now required. The `_getpty`, `/dev/ptc`, `_CRAY` and `HAVE_NEWS4` arms are removed. Build only.

### gdb stub
The stub replaces cxmon (`f32f0127`). Details are in the GDB section of `unimplemented.md`.
- Enabled by `--gdb-port` or the Network pane. Listens on `127.0.0.1`. Halts at reset until gdb connects. The wire is big-endian, so gdb needs `set endian big`.
- Runtime, checked: `?`, `g`/`G`, `P` (`873b778d`), `m`/`M`, `Z0`, `s`, `c`, Ctrl-C (`S02`), `k`, disconnect while halted, bad checksum (`-`), out-of-range `m` (`E01`), and no listener when the port is unset.
- Z1 hardware breakpoints (`2d3544b4`) are stored apart from Z0. Clearing a Z0 keeps a Z1 at the same address.
- Reset-PC breakpoint (`7579aaf2`): a plain `c` reports `S05` at `0400002a` with PC unchanged. The next `c` runs on. `s` from reset executes one instruction.
- SIGSEGV path (`f32f0127`, with `ignoresegv false`): halted with a client, running, and with no `--gdb-port`. Each case prints `Caught SIGSEGV`, the client gets `W00`, and the process exits without hanging. `ignoresegv` defaults to true (`src/prefs_items.cpp:138`).
- ASan/UBSan: 0 ASan errors and 0 frames in `gdb_stub`. The pre-existing UBSan findings were misaligned x86 accessors in `sysdeps.h` and a negative shift in `readcpu.cpp` `handle_merges`. Both are fixed in `9f4f4f88`.

### Standalone GUI
- `main()` in `prefs_editor_gtk3.cpp` now calls `gtk_init()` after `PrefsInit` (`0293b6ff`). Before, it aborted at startup with `Gtk-ERROR: Can't create a GtkStyleContext without a display connection` (exit 133). The embedded GUI was never affected, because `main_unix.cpp:489` calls `gtk_init()`.
- Runtime: the GUI opens. Start launches BasiliskII from the GUI's directory with `--gui-connection`, and the child boots System 7 to the desktop.
- `934a2c4c`: with no `rom` line and the ROM beside the executable, Start passes the ROM check and logs `Reading ROM file...`. Runtime under Xvfb, clicked with xdotool. Only the audio-missing warning dialog appears.
- Missing ROM (`868ca3fc`, `ErrorAlert`): with `--nogui` and a display, the message prints and the process exits 1. Missing and bad-size ROMs were both tested. In GUI mode with a 100-byte ROM, the dialog shows "Invalid ROM file size..." with a Quit button.
- The `SheepShaverGUI.app` bundle branch is removed. GTK CRITICAL warnings may remain. See Open verification.

### Other removals
- Dead old-system code (in the latest commit): the SPARC V8/V9 asm in `src/uae_cpu/m68k.h` (about 650 lines, plus the `SPARC_ASSEMBLY` define in `gencpu.c`), `MSVC_INTRINSICS` (`m68k.h:28`), the `POWERPC_ROM` guards in `serial.h` and `xpram.h` (the `dt_store` member had no users), and the unreferenced `src/Unix/Linux/runtool.c` and `src/Unix/ldscripts/linux-x86_64.ld`. Verified: the preprocessed output of all 16 compared translation units matches HEAD. The generated `cpuemu.cpp`, `compemu.cpp`, `cputbl.h` and `comptbl.h` are byte-identical to HEAD. The clean g++-14 build and the GCC 16.2.0 container build each show 0 warnings.
- Disabled code blocks (in the latest commit): `RECORD_REGISTER_USAGE`, the `do_alloc_code` sbrk branch and the `sysdeps.h` `#if 0` `testandset` are removed. The 115 translation units of `src/Unix` were preprocessed with `-E -P` before and after. The only differences are the empty `flush_reg_count`/`record_register` stubs and their calls, and the `do_alloc_code` signature. The clean g++-14 no-GTK build and the GCC 16.2.0 container build each exit 0 with 0 warnings. `gencpu.c` and `gencomp.c` include `sysdeps.h`, but the change removed only a disabled block, so generator output is not expected to change. It was not compared again.
- Non-Linux prefs arm (in the latest commit): the `#else` arm of `src/Unix/prefs_unix.cpp` and its outer `#ifdef __linux__` are removed. The arm was unreachable because g++ predefines `__linux__` (checked with `g++-14 -dM -E`). Every symbol it defined (`PREFS_FILE_NAME`, `UserPrefsPath`, `LoadPrefs`, `SavePrefs`) is also defined in the Linux arm. The `-E -P` output of `prefs_unix.cpp` is identical to HEAD (25511 lines). The clean g++-14 no-GTK build exits 0 with 0 warnings. The GCC 16.2.0 container build was not rerun. This is the same kind of removal as `0293b6ff`.
- Always-true `USE_SDL_AUDIO` guards (in the latest commit): ten guard sites are removed. Six are in `src/bincue.cpp`, one in `src/include/bincue.h` (the externs), one in `src/emul_op.cpp`, one in `src/Unix/main_unix.cpp`, and one `||` guard on the `my_sdl.h` include in `src/Unix/prefs_editor_gtk3.cpp`. `configure.ac:468` and `:472` always define `USE_SDL_VIDEO` and `USE_SDL_AUDIO`. The stale comment at `src/dummy/audio_dummy.cpp:31` is updated. The `-E -P` output against HEAD is identical for `emul_op.cpp` and `main_unix.cpp`. `bincue.cpp` differs only in leading whitespace, and `prefs_editor_gtk3.cpp` only in one `__LINE__` value. The clean g++-14 no-GTK build exits 0 with 0 warnings. The GCC 16.2.0 container build exits 0 with 0 warnings. `bincue.cpp` is opt-in (`--with-bincue`), so the default build does not compile it. Compiled alone with g++-14 and `-Wall`, it has the same three warnings as HEAD and no new ones. `prefs_editor_gtk3.cpp` needs `-DENABLE_GTK` (or `STANDALONE_GUI`) to compile, because that define gates the prototypes in `src/include/prefs_editor.h:25` and `:39-40`. With it, the file compiles with 0 errors and 0 warnings, the same as HEAD. Without it, HEAD and the working tree both fail on `cb_swap_opt_cmd` and `cb_infobar_show`, so the failure is not from this change.
- `src/Unix/xpram_unix.cpp`: the dead `#else // __linux__` branch is removed (`0293b6ff`). Linux preprocessed output matches HEAD line for line.
- sigsegv: the ia64, sparc, alpha, mips and hppa removals. Build only.
- UAE cores: the MSVC, WIN32 and AMIGA removals. Build and generator diffs only. `uae_cpu_2021` was selected only for ARM hosts, in `configure.ac`. That selection and the code were removed in `f32f0127`, so it was never built on x86_64.
- cxmon: `main.cpp` lost an `#include <stdlib.h>`, not verified. The default build never used cxmon.
- Stale SDL2, X11, DGA, fbdev and SheepShaver wording is cleaned from `README`, the man page, comments and `user_strings_unix.{h,cpp}`. `STR_NO_XVISUAL_ERR` is now `STR_NO_VIDEO_MODES_ERR`. Build only.

### Documentation (committed)
- `f80b489`: created `unimplemented.md` (emulator) and `gdb-unimplemented.md` (debugger). Later merged into one `unimplemented.md` on GitHub, and `gdb-unimplemented.md` was deleted.
- `61865f96`: `README` prefs lookup order, tunconfig path, ROM read from the current directory, and frameskip default 6. `INSTALL` gets the `./autogen.sh` note and the `PKG_CONFIG_PATH` note. The man page gets `--config`, `--gdb-port`, the ethernet line and the FILES entries.

## Repo notes

- `origin` is `nerdistmonk/basilisk68k`. `upstream` is `kanjitalk755/macemu`, kept for reference only. It still has `BasiliskII/`.
- Use `git log --all` without a path filter. Path-filtered logs miss the history from before the flatten (`f53a9e6a`). `git log -- '*keycodes'` shows only the flatten commit.
- `g_resource.cpp` is generated by a rule in `src/Unix/Makefile.in:255`. It is not tracked. Do not edit it.
- The Makefiles do not track header dependencies. Run `make clean` after header edits.
- The standalone GUI uses the `.guio` pattern rule (`src/Unix/Makefile.in:171`) over `GUI_SRCS` (`src/Unix/Makefile.in:44`).
- `cxmon/` was used only by `--enable-jit-debug`. Both were removed in `f32f0127`.
- Lesson: an `#ifdef SHEEPSHAVER` block can sit next to a 68k definition. Removing the block removed the `VIDEO_DEPTH_*` enum in `src/CrossPlatform/video_blit.h`, and it was restored. Check each removed block against `git show <commit>:<file>`.
- Line endings: `src/Unix/tinyxml2.cpp` is CRLF. `src/Unix/tinyxml2.h` is ASCII.
