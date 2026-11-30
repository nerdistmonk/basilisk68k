# basilisk68k Master Plan

BasiliskII (68k) is now the only emulator in this repo. It is Linux-only, built with GCC, and uses SDL3 and GTK3. SheepShaver and SDL2/GTK2 were removed in `7f5b16f5`. The planned SheepShaver merge was cancelled.

## Status

`nerdistmonk/basilisk68k` master is at `61865f96`, and it is pushed. The documentation corrections are committed there. Uncommitted: this `plan.md` update (open items and resume notes). Commit only on instruction.

- Done: step 1 (non-Linux removal) and step 7 (SDL2/GTK2 removal, at the user's direction).
- Dropped: step 2 (the SheepShaver merge). See "Step 2: dropped".
- Moot: step 4. It changed only SheepShaver, and SheepShaver is gone.
- In progress: step 6 (SDL3 backend). System 7 boots under Xvfb. Input and sound are not tested.
- Not verified: step 5 (GTK3 parity). Step 7 went ahead before it, at the user's direction.
- Not started: steps 3, 8 and 9. Step 3 needs a user decision (see Open questions).

## Start here

1. Repo: `/root/basilisk68k`. `origin` is `nerdistmonk/basilisk68k`. `upstream` is `kanjitalk755/macemu`, for reference only. Read this file, then run `git log --oneline -15`.
2. Read the Working rules before doing anything.
3. Build and test using the Handoff section.
4. Do not start merge work. Step 2 is cancelled.
5. Unimplemented features are listed in `unimplemented.md` (emulator) and `gdb-unimplemented.md` (debugger).
6. Session history: checkpoints are in `/root/.copilot/session-state/8841f8c062c34eb1ac7654b99c764d63/checkpoints/` (see `index.md`). A new session may not have them.

### Resume here

- Committed state: `61865f96`, pushed. The tree is clean except this `plan.md` update.
- No emulator is running. Xvfb was stopped. To test, start Xvfb on `:99` (see Handoff, Environment).
- Next action: ask the user which item to take, starting with "Open questions". Do not start Step 3 or any behaviour change without an answer.

## Phase 1

1. **Drop non-Linux platforms.** Remove macOS and Windows code paths. Linux is the only supported platform.
   *Done in `25aca163`. Removed macOS, Windows, BeOS, AmigaOS, BSD and other non-Linux code, build logic and docs.*
2. **Merge SheepShaver into BasiliskII.**
   *Dropped. The user cancelled the merge. See "Step 2: dropped".*
3. **Port BasiliskII to CMake.** Use GCC only. Run the generator chains as CMake custom commands: `build68k` → `cpudefs.cpp`; `gencpu` → `cpuemu.cpp`; `gencomp` → `compemu.cpp`.
   *Confirmed wanted by the user. Autotools is removed once CMake reaches parity (user decision). Not started. No CMake files exist yet. The step text was written for the merged tree, so scope the design before starting.*
4. **Make direct addressing the SheepShaver default.**
   *Moot. `85901388` changed only `SheepShaver/src/Unix/configure.ac`, and SheepShaver was removed in `7f5b16f5`.*
5. **Reach GTK3 config parity with GTK2.** Every setting in the old `prefs_editor_gtk.cpp` must be reachable in `prefs_editor_gtk3.cpp`. Parity tests must exist before step 7.
   *Not verified. GTK2 was removed in `7f5b16f5` before this check, at the user's direction. The old file is in history: `git show d1ded420:BasiliskII/src/Unix/prefs_editor_gtk.cpp`. No parity tests exist.*
6. **Finish the SDL3 backend.** Complete `video_sdl3.cpp` and `audio_sdl3.cpp` and test them.
   *In progress. Both build. BasiliskII boots System 7 to the desktop under Xvfb with audio off. Key input, mouse and sound in a full run are not tested. This sandbox has no ALSA device. SDL1 support, the X11 video path, the fbdev pref and `--disable-sdl-video` are removed (committed in `9e0d344a`). SDL3 is the only video backend. `--with-sdl1` exits with an error. `--display` is gone from `--help`. `--disable-sdl-video` and `--enable-xf86-dga` are unknown options: configure warns and ignores them.*
7. **Remove GTK2 and SDL2 code.** Originally gated on steps 5 and 6.
   *Done in `7f5b16f5`, at the user's direction. The gate was bypassed. Steps 5 and 6 are still open.*

## Phase 1 decisions

The user made these decisions during the step 1 scope questions. They are implemented in `25aca163`.

- Delete the MacOSX, Windows, BeOS and AmigaOS directories. Remove BSD and other non-Linux Unix branches. A non-Linux configure host gets `AC_MSG_ERROR`.
- Clean vendored code too.
- Sparsebundle: keep it and strip the macOS locking.
- Native-68k: remove everywhere.
- Remove SPARC, ia64, alpha, mips, s390 and hppa code.
- Keycodes: remove the non-Linux sections.
- Remove `HAVE_IPA`.
- Delete `tests/`.
- Remove the macOS JIT variants. Trim comments.
- `README`: restore the acknowledgements, alphabetical from Bassotto to Sliczniak. The Windows-contact paragraph stays removed.
- Keep the Timothy J. Wood attribution at `sigsegv.cpp:7` as a credit.
- Keep `build/` in `.gitignore`. Remove `DerivedData/` and the Xcode block.
- Delete `powerrom_cpu/` and `freebsd-i386.ld`. Both are gone from the tree.

## Step 2: dropped

The user cancelled the SheepShaver merge. The old design notes are in `git show f4f9b083:plan.md`. The uncommitted PPC work is archived in the session files folder (`files/step2-archive/`), not in the repo. No PPC code is in the repo.

Kept from step 2, committed in `909e4c44`:
- Interrupt flags use GCC `__atomic` builtins, not the `intflag_lock` mutex. `TakeInterruptFlag` is one atomic fetch-and. `intlev()` and `SPCFLAGS_TEST` use atomic loads.
- `tick_inhibit` is an atomic bool.

Earlier notes report ThreadSanitizer runs with no races on these, and a 68040 config that reached the desktop with sound on (PipeWire). Those runs are not repeated in this session.

## Phase 2

8. **Port the config GUI from GTK3 to SDL3.** Chosen by the user over Qt6. Start only after the step 5 parity tests exist.
   *Not started.*

## Phase 3

9. **AU/X MMU support.** Depends only on Phase 1.
   *Not started.*

## Working rules

These come from the user's instructions. Follow them in every session.

- Ask before any behaviour change. Use `ask_user`, one question per call, with the recommended option first.
- Do not delegate work to sub-agents. Do the work directly.
- Toolchain: GCC and CMake only. No Clang tooling (clang-format, clang-tidy).
- Platform: Linux only. Do not add macOS or Windows code paths.
- Do not add features the user did not request. State assumptions. If a design detail is unclear, ask instead of assuming. Avoid hardcoded control assignments in remapping features.
- Confirm each bug at runtime (ASan/UBSan or gdb) before changing code.
- Commit and push only on explicit instruction. The sandbox has no git identity. Use `git -c user.name=nerdistmonk -c user.email=5949983+nerdistmonk@users.noreply.github.com`. Add this trailer: `Co-authored-by: copilot-swe-agent[bot] <198982749+Copilot@users.noreply.github.com>`.
- Close background processes cleanly. Stop emulators by literal PID. Do not use `pkill`, `killall`, or `kill $VAR`.
- Run BasiliskII as a non-root user (`macemutest`). Its SCHED_FIFO tick thread fails as root.

## Known gaps

These changes build but are not verified at runtime, or are not verified on this host:

- sshpty: the `_getpty`, `/dev/ptc`, `_CRAY` and `HAVE_NEWS4` arms are removed. `openpty` is now required.
- slirp: the bundled QEMU-era code is replaced by vendored libslirp 4.9.7 (`src/libslirp/`) with a glib-free shim (`compat/glib-compat.c`). The glue is `Unix/slirp_glue.cpp`. Checked by a clean build (0 errors; libslirp adds no warnings), an ASan/UBSan harness run (0 failures), and an emulator smoke test (hostfwd accepts a TCP connect). Not verified: guest-side DHCP/TCP traffic from a System 7 image, and whether guest TCP ISNs depend on the shim's non-cryptographic RNG. `redir` listens on `127.0.0.1` only. The old code bound `0.0.0.0`, so this is a behavior change.
- UAE cores: the MSVC, WIN32 and AMIGA removals are checked only by the build and generator diffs. `uae_cpu_2021` was selected only for ARM hosts (`src/Unix/configure.ac:1161`). It was deleted with the ARM and cxmon removal, so it was never built on this x86_64 host.
- sigsegv: the ia64, sparc, alpha, mips and hppa removals are checked only by compilation.
- cxmon: `main.cpp` lost an `#include <stdlib.h>` that was not verified. cxmon and `--enable-jit-debug` were removed later, so the default build never used them.
- Keycodes: `src/SDL/keycodes` is now a single SDL scancode to Mac keycode table, used by every SDL driver. The old table was keyed by X11 codes and matched by driver name, and the lookup used SDL scancodes, so keys were mistranslated. Re-keyed to SDL scancodes by key name. Runtime check (Xvfb, x11 driver, `keycodes true`): f→3, F10→109, Escape→53, a→0, Home→115, Left→59, Insert→114, Pause→113, PrintScrn→105, Right→60, Up→62, KP Enter→76. Before the re-key, f, F10 and Escape were wrong. The old `src/Unix/keycodes` table was deleted with the X11 path.
- Stale SDL2 wording cleaned: `prefs_sdl.cpp:2`, the `video_sdl3.cpp` renderer and event-watch comments, and `VERSION_STRING` (now "Basilisk II V1.0 SDL3", `src/include/version.h:27`). The macOS (Quartz, cocoa) and Windows keycode sections were removed from `src/SDL/keycodes` for the Linux-only policy. The `sdl x11`, `sdl dga` and `sdl fbcon` sections were removed with the re-key. The vendor-mismatch warning (`STR_KEYCODE_VENDOR_WARN`) was removed too.
- SheepShaver-named comments cleaned. Only the copyright headers remain (`prefs_unix.cpp:4`, `prefs_editor_gtk3.cpp:3`), kept as attribution. The `"SheepShaver"` fake address string was in `sheep_net.c:271`, which was deleted with sheep_net (see Verified).
- Standalone GUI (`--enable-standalone-gui`) aborted at startup with `Gtk-ERROR: Can't create a GtkStyleContext without a display connection` (exit 133). Its `main()` never called `gtk_init()`. HEAD never had that call in this file (`git grep` at `d1ded420`). The only call was in the GTK2 file that was removed. Fixed in `0293b6ff` (see Verified). The default embedded GUI was unaffected because `main_unix.cpp:489` calls `gtk_init()`. The standalone GUI still logs GTK `gtk_application_*` CRITICAL warnings, because it creates windows without a `GtkApplication`. Not fixed.
- Root `README.md` is now BasiliskII-only and SDL 3 (committed in `f86ccd6b`). Its Raspberry Pi link points to a third-party fork, `vaccinemedia/macemu`, which was not checked.
- Stale X11/DGA wording cleaned: `README` (`win/` and `dga/` modes, frameskip, keycodes, quit and suspend text), `src/Unix/BasiliskII.1:63`, and the comments in `video_sdl3.cpp`, `video_blit.cpp`, `video_vosf.h` and `vm_alloc.cpp`. `STR_NO_XVISUAL_ERR` is now `STR_NO_VIDEO_MODES_ERR`. The unused X-only strings were removed from `user_strings_unix.{h,cpp}`.
- Ctrl-Tab hotkey removed (user choice). Ctrl-Tab now reaches the guest as a plain Tab (0x30). The empty `suspend`/`resume` stubs, `emul_suspended`, the Space-to-resume branch, and `STR_SUSPEND_WINDOW_TITLE` went with it. The README "Suspending" section was removed. `frameskip 0` is not a dynamic mode under SDL, so it behaves like 1.
- The About strings in `prefs_editor_gtk3.cpp` lost their dead SDL 1.2 and ESD arms.
- `--display`: the man page entry now says it applies to GTK windows only. `gtk_init()` consumes it (`main_unix.cpp:489`, `prefs_editor_gtk3.cpp:1466`). No SDL code reads it.
- Warnings: the default SDL3 build after `7f5b16f5` has 79 `file:line:col: warning:` lines and 0 errors. Counted with `grep -cE '^[^ ]+:[0-9]+:[0-9]+: warning:'`.
- Non-pthread build (`ac_cv_search_pthread_create=no ./configure --with-sdl3`): fixed in `d1ded420`. Before `7f5b16f5` it gave 0 errors, 0 undefined references and 36 warnings. Not rechecked since the SDL2 and GTK2 removal. Serial, ethernet, audio and slirp are off in this config.
- The `SDL_VERSION_ATLEAST` SDL1/SDL2 `#else` branch in `src/CrossPlatform/video_vosf.h` was removed. `VIDEO_DRV_DEPTH` now uses only `SDL_GetPixelFormatDetails`. The user chose this.
- `--enable-vosf` builds with 0 errors. No VOSF run was done.
- Pre-existing, not fixed: the `distribution` makefiles use `cvs export`, which does not match this git repo.
- gdb stub gaps: `Z2`–`Z4` watchpoints return empty. Stepping over STOP blocks until an interrupt. The window is not pumped while halted. The SIGSEGV path calls `gdb_stub_shutdown` from a signal handler (accepted risk). Runtime-tested, and it did not hang; the lock-window self-deadlock is not ruled out. The default build's speed was not compared before and after `9f4f4f88`.

## Handoff

### Environment

- SDL3 3.4.20 is installed at `/opt/sdl3`. Set `PKG_CONFIG_PATH=/opt/sdl3/lib/pkgconfig` for every configure run. Without it, configure fails with `SDL 3.0 or newer is required`. It no longer exits 0 when SDL3 is missing.
- Build BasiliskII:
  `cd src/Unix && NO_CONFIGURE=1 ./autogen.sh && PKG_CONFIG_PATH=/opt/sdl3/lib/pkgconfig ./configure --with-sdl3 && make clean && make -k -j8`
  Skip `./autogen.sh` if `configure` already exists. Add `--enable-standalone-gui` to the configure line for the standalone GUI variant.
- A clean default SDL3 build should show 0 errors and 0 undefined references.
- BasiliskII fails as root because its SCHED_FIFO tick thread cannot start. `chrt -f` is refused even as root in this sandbox, so run it as `macemutest`.
- TUN/TAP needs `CAP_NET_ADMIN`. Give it to `macemutest` as an ambient capability: `setpriv --reuid=1001 --regid=1001 --clear-groups --inh-caps +net_admin --ambient-caps +net_admin -- <command>`. Create `/dev/net/tun` first (char 10:200, mode 666). Without the capability, TUNSETIFF returns EPERM and shows a blocking "Cannot attach to Ethernet card" dialog.
- Start Xvfb on `:99` before any emulator run. Stop emulator processes by literal PID.
- Boot command, verified with audio off:
  `runuser -u macemutest -- env DISPLAY=:99 HOME=/home/macemutest/bii-home XDG_RUNTIME_DIR=/tmp/runtime-macemutest /root/basilisk68k/src/Unix/BasiliskII --config <prefs>`
- The System 7 boot used `/tmp/system7-nosound-prefs`. That file is temporary. Recreate it with: `rom /home/macemutest/roms/IICI.ROM`, `disk /home/macemutest/bii-hdd/system7-test.img`, `ramsize 67108864`, `cpu 4`, `fpu true`, `ignoresegv true`, `nogui true`, `nocdrom true` and `nosound true`.
- Screenshot: `import -window root -display :99 <file>`.
- The sandbox has no ALSA device. With `nosound false` the emulator fails with "No audio device found".
- Killing the emulator makes the next boot show "may not have been shut down properly". This is expected.
- ROMs are in `/home/macemutest/roms/`: `IICI.ROM`, `Q900.ROM`, `mac_oldworld_rom4mb.rom` and `newworld86.rom`. HDD images are in `/home/macemutest/bii-hdd/`.
- Sandbox results are not the user's results. The user tests on a different machine.
- Full GUI testing needs both Xorg and Wayland (sway). PipeWire is the preferred sound system. Only Xvfb has been used so far.

### Verified

- Default SDL3 build: 0 errors and 0 undefined references, 79 warnings, at `7f5b16f5`.
- Preprocessing: 56 of 57 68k sources match HEAD after the SheepShaver removal. The one difference is the empty `migrate_screen_prefs()` in `video_sdl3.cpp`, a no-op for 68k.
- System 7 boots to the colour desktop as `macemutest` under Xvfb with audio off.
- SDL1 and X11 removal (committed in `9e0d344a`, after `7f5b16f5`): the default SDL3 build has 0 errors, 0 undefined references and 79 warnings. The `--enable-vosf` build has 0 errors and 0 undefined references. `--with-sdl1` exits with an error. `--disable-sdl-video` is an unrecognized option that configure warns about and ignores. `--display` is gone from `--help`. System 7 boots to the desktop after the removal.
- fbdev removal (committed in `9e0d344a`): the default SDL3 build has 0 errors, 0 undefined references and 79 warnings. `prefs_editor_gtk3.cpp` compiles in this config. System 7 boots to the desktop under Xvfb as `macemutest`. A prefs file with a legacy `fbdevicefile` line still loads and prints `WARNING: Unknown preferences keyword 'fbdevicefile'`.
- Dead non-Linux branch in `src/Unix/xpram_unix.cpp` removed (committed in `0293b6ff`): the `#else // __linux__` branch, including `.sheepshaver_nvram`, never compiled on Linux. Preprocessed output for Linux matches HEAD line for line (0 diff lines). The default SDL3 build has 0 errors, 0 undefined references and 79 warnings. The 2 `xpram_unix.cpp` warnings are the pre-existing unused-result warnings.
- Mouse and ADB cursor path (committed in `f86ccd6b`): the `#ifdef POWERPC_ROM` arm of `src/adb.cpp` is removed, along with its `thunks.h` include. That header does not exist in the repo, and the macro was defined nowhere. The 68k `#else` path is kept. The default SDL3 build has 0 errors, 0 undefined references and 79 warnings. System 7 boots to the desktop under Xvfb, and xdotool mouse movement moves the Mac cursor.
- Standalone GUI (committed in `0293b6ff`): `main()` in `prefs_editor_gtk3.cpp` now calls `gtk_init()` after `PrefsInit`, which fixes the startup abort. Start now runs `BasiliskII` from the GUI's directory with `--gui-connection /org/BasiliskII/GUI/<pid>`. The `SheepShaverGUI.app` macOS bundle branch is removed. Tested with `--enable-standalone-gui` under Xvfb as `macemutest`, with no shim: the GUI opens, and Start launches the child, which connects and boots System 7 to the desktop. The default SDL3 build has 0 errors and 79 warnings. After the sheep_net removal the standalone build still has 0 errors. It has 91 warnings: 79 from shared code plus GLib deprecations at `prefs_editor_gtk3.cpp:1446,1561-1567` and `warn_unused_result` in unchanged code.
- About text (committed in `9e0d344a`): now reads "Built with SDL 3 audio and video" (`src/Unix/prefs_editor_gtk3.cpp:109,117,128`). Checked in the binary with `strings`. The GTK About dialog was not opened on screen.
- sheep_net removal (committed in `0293b6ff`): `src/Unix/Linux/NetDriver/` is deleted, and `ether_unix.cpp` has no sheep_net path. The `ether` dropdown lists only `tap*` names, plus `slirp` when built with slirp. This was chosen over also listing `tun` and `vde`. The unknown-device warning stays a `printf`, not a dialog, by user choice. The default SDL3 build has 0 errors and 79 warnings. Runtime, as `macemutest` under Xvfb: `ether slirp` boots System 7 to the desktop. `ether eth0` prints `WARNING: Unknown Ethernet device type eth0, Ethernet disabled`, and boot continues. `ether tun` with a stub `etherconfig` boots System 7 to the desktop when `macemutest` has `CAP_NET_ADMIN` (see Environment). The log shows `selected Ethernet device type tun` and `Using SDL_Renderer`.
- gdb remote stub (committed `f32f0127`, sanitizer fixes in `9f4f4f88`): `src/Unix/gdb_stub.cpp` replaces cxmon. It is enabled by `--gdb-port` or the Network pane, listens on `127.0.0.1`, and halts at reset until gdb connects. Runtime checks under Xvfb as `macemutest`: `?`, `g`/`G`, `P` (committed `873b778d`; raw RSP test with bad index, length, and PC; `g` matches after restore; `gdb-multiarch` `set var $d0` and `$a2` read back; S-bit change through `P` swaps a7 with the other mode's stack pointer), `m`/`M`, `Z0`, `s`, `c`, Ctrl-C (`S02`), `k`, disconnect while halted, bad checksum (`-`), out-of-range `m` (`E01`), and no listener when the port is unset. ASan/UBSan run: 0 ASan errors and 0 frames in `gdb_stub`. The pre-existing UBSan findings were misaligned x86 accessors in `sysdeps.h` and a negative shift in `readcpu.cpp` `handle_merges`. Both are fixed in `9f4f4f88`. The wire is big-endian, so gdb needs `set endian big`.
- SIGSEGV path with the gdb stub (committed in `f32f0127`): `kill -SEGV` as `macemutest` under Xvfb with `ignoresegv false`. Halted with a client connected, running after `c`, and with no `--gdb-port`: each prints `Caught SIGSEGV`, the client gets `W00` then EOF, and the process exits with no hang. `ignoresegv` defaults to true (`src/prefs_items.cpp:138`), so the default run skips faults instead.
- Z1 hardware breakpoints (committed `2d3544b4`): `gdb_stub.cpp` `breakpoint_cmd` accepts Z1/z1 and keeps them in `hw_breakpoints`, separate from Z0's `breakpoints`, so clearing a Z0 at an address keeps a Z1 there. Runtime, as `macemutest` under Xvfb with the stub on `127.0.0.1:1234`: from reset, Z0 and Z1 at `0400008c`, then z0 leaves the stop at `S05` with PC `0400008c`. After z1 and `c`, Ctrl-C gives `S02`. The default SDL3 build compiles `gdb_stub.cpp` with no warnings.
- Reset-PC breakpoint (committed `7579aaf2`): `gdb_stub_start` checks for a breakpoint at the entry PC after the initial halt, and `at_breakpoint()` is shared with `gdb_stub_check`. A plain `c` reports `S05` at `0400002a` with PC unchanged. The next `c` runs on, and Ctrl-C gives `S02`. `s` from reset still executes one instruction and stops. Checked by a raw RSP script as `macemutest` under Xvfb with `nosound true`. The default build compiles with no warnings.

### Not verified

- Key and mouse input, sound, and display in a full SDL3 run.
- GTK3 config parity with GTK2 (steps 5 and 6). GTK2 was removed before the check.
- Anything listed under Known gaps.

### Repo notes

- The local directory is `/root/basilisk68k` (renamed from `macinemu`). The GitHub repo is `nerdistmonk/basilisk68k`, which `origin` points to.
- `BasiliskII/` was flattened into the repo root in `f53a9e6a`. `upstream` (`kanjitalk755/macemu`) still has `BasiliskII/`, so merging from upstream conflicts on every moved file.
- SheepShaver is gone. `SheepShaver/` was deleted in `7f5b16f5`, including its 82 symlinks into `src/`.
- `configure` and `Makefile` are gitignored and generated. Regenerate them with `autogen.sh`.
- `g_resource.cpp` is generated by a rule in `src/Unix/Makefile.in`. Do not edit it.
- The Makefiles do not track header dependencies. Run `make clean` after header edits.
- The standalone GUI build uses the `.guio` pattern rule (`src/Unix/Makefile.in:175`) over `GUI_SRCS` (`Makefile.in:45`).
- `cxmon/` was removed. It was used only by `--enable-jit-debug` (`src/Unix/configure.ac:208`).
- Lesson: an `#ifdef SHEEPSHAVER` block can sit next to a 68k definition, and removing the block removed the definition too. The `VIDEO_DEPTH_*` enum in `src/CrossPlatform/video_blit.h` was lost this way and restored. Check each removed block against `git show <commit>:<file>`.
- Line endings: `src/Unix/tinyxml2.cpp` is CRLF. `tinyxml2.h` is ASCII.
- `README` is UTF-8. Its baseline was ISO-8859-1 (`é` was `0xE9`). The file tools cannot write latin-1. Decision: keep UTF-8.
- The PPC merge work is archived in the session folder, `files/step2-archive/`, not in the repo.

## Open items

Needs a decision before work starts:
- **Step 3 (CMake).** The step text was written for the merged tree, so its scope must be set first.
- **ROM lookup.** The ROM is opened from the current directory (`src/Unix/main_unix.cpp:601`), and the docs say so. Also searching the executable's directory would be a behaviour change.
- **Missing ROM.** `ErrorAlert` (`src/Unix/main_unix.cpp:1072`) shows a modal `display_alert` in GTK builds, so a headless run appears to hang. Not re-tested.

Small fixes, not made yet:
- `--help` labels `--break` as `ADDRESS` (`src/Unix/main_unix.cpp:304`). It is a ROM offset (`src/rom_patches.cpp:46`).
- `--help` `[default=...]` shows the loaded prefs value, not the compiled default (`src/prefs.cpp:166-180`).
- The man page date is still "January, 2002" (`src/Unix/BasiliskII.1:1`).
- Root `README.md:16-17` links to `vaccinemedia/macemu`. Unchecked.

Verification still open (steps 5 and 6, details in Known gaps):
- Key, mouse and sound in a full SDL3 run.
- GTK3 parity with the removed GTK2 editor. No parity tests exist.
- Non-pthread build, not rechecked since `7f5b16f5`. VOSF not run.
- Standalone GUI logs GTK `gtk_application_*` CRITICAL warnings. Not fixed.

Recorded limits, with no action without a decision (see `unimplemented.md` and `gdb-unimplemented.md`):
- Sony and Disk codes 43 and 100 are unknown. Left as is by user choice.
- Accessor speed after `9f4f4f88` was never measured.
- gdb: watchpoints Z2–Z4 declined. STOP blocks until interrupt. The window is not pumped while halted. The SIGSEGV self-deadlock is not ruled out.

Repo:
- After the flatten (`f53a9e6a`), merges from `upstream` conflict on every moved file. No merge plan exists.

## Open questions

Decisions needed from the user, one question at a time:
1. What is the scope of Step 3 (CMake) for the merged tree?
2. Should the ROM also be searched in the executable's directory, or stay current-directory only?
3. For a missing ROM, should the modal dialog stay, or should the error be printed and the emulator exit?
4. Should the four small fixes above be made?

Decisions recorded: the local directory is `basilisk68k`, the README stays UTF-8, and Phase 2 targets SDL3.
