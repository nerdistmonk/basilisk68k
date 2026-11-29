# macinemu Master Plan

Consolidate BasiliskII (68k) and SheepShaver (PPC) into one Linux-only codebase built with CMake and GCC.

This is a rough draft. The order of steps reflects revisions made during planning.

## Status

`origin/master` is at `f4f9b083`. The last code change is `909e4c44`.

- Done: steps 1 and 4.
- Dropped: step 2 (the merge). The user cancelled it. The interrupt-flag part stays committed in `909e4c44`. The uncommitted PPC work is archived in the session files folder (`files/step2-archive/`), not in the repo.
- In progress: step 6 (SDL3 backend).
- Committed: the non-pthread build fixes (see Known gaps).
- Not started: steps 3, 5, 7, 8 and 9.
- Next: no step is queued. The user decides the next step.

## Start here

1. Repo: `/root/macinemu`. `origin` is `nerdistmonk/macinemu`. `upstream` is `kanjitalk755/macemu`, the original project, for reference only. Read this file, then run `git log --oneline -15`.
2. Read the Working rules before doing anything.
3. Build and test using the Handoff section.
4. Step 2 is dropped. Do not start merge work without the user's go-ahead.
5. Optional history: session checkpoints are in `/root/.copilot/session-state/c03db64816e24d8c890163d53c59f59b/checkpoints/` (see `index.md`). A new session may not have them.

## Phase 1

1. **Drop non-Linux platforms.** Remove macOS and Windows code paths. Linux is the only supported platform.
   *Done in `25aca163`. Removed macOS, Windows, BeOS, AmigaOS, BSD and other non-Linux code, build logic and docs. See Known gaps.*
2. **Merge SheepShaver into BasiliskII.** Build one binary with both CPU cores. The prefs file selects the core.
   *Dropped. The user cancelled the merge. The interrupt-flag and `tick_inhibit` atomics stay committed in `909e4c44`. The design decisions are kept below for reference only.*
3. **Port the merged tree to CMake.** Use GCC only. Run the generator chains as CMake custom commands:
   - BasiliskII: `build68k` → `cpudefs.cpp`; `gencpu` → `cpuemu.cpp`; `gencomp` → `compemu.cpp`.
   - SheepShaver: `dyngen` and `genexec.pl` → `ppc-execute-impl.cpp`, plus the precompiled path.
   *Not started. No CMake files exist yet.*
4. **Make direct addressing the SheepShaver default.** Guest address 0 is mapped at a non-zero host offset, so the low-memory mapping needs neither root nor a file capability. This replaces the earlier `setcap` step. Real addressing stays available through `--enable-addressing=real`.
   *Done in `85901388`. Configure defaults to `direct`.*
5. **Reach GTK3 config parity with GTK2.** Every setting in `prefs_editor_gtk.cpp` must be reachable in `prefs_editor_gtk3.cpp`. Parity tests must exist before step 7.
   *Not started. BasiliskII's `prefs_editor_gtk3.cpp` exists. SheepShaver's is a symlink to it. No parity tests exist.*
6. **Finish the SDL3 backend.** Complete `video_sdl3.cpp` and `audio_sdl3.cpp` and test them.
   *In progress. Both files are in `BasiliskII/src/SDL/` and build. Both emulators start under Xvfb. Key input and sound are not tested.*
7. **Remove GTK2 and SDL2 code.** Do this only after steps 5 and 6 are done.
   *Not started.*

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
- `BasiliskII/README`: restore the acknowledgements, alphabetical from Bassotto to Sliczniak. The Windows-contact paragraph stays removed.
- Keep the Timothy J. Wood attribution at `sigsegv.cpp:7` as a credit.
- Keep `build/` in `.gitignore`. Remove `DerivedData/` and the Xcode block.
- Delete `powerrom_cpu/`, `SheepShaver/doc/BeOS/` and `freebsd-i386.ld`.

## Step 2 decisions

Dropped. The user cancelled the merge. These decisions are kept for reference only. The interrupt-flag change is committed in `909e4c44`. The PPC work was archived, not committed.

- The 68k branch is the main line. The PPC branch is an offshoot that must be cuttable with little effort. The user stated this. PPC code must sit behind a small, named set of hook points: interrupt dispatch, the CPU-core selector, and the PPC-only config rows. Removing the PPC branch deletes those hooks and the PPC-only files. It must not require rewriting 68k code. This does not reduce the PPC work; it must still be done fully.
- PPC branch is a build-time option, on by default. The user chose this. Setting it off compiles out `kpx_cpu`, the PPC-only files, and the PPC hooks. Step 2 uses an Autotools configure switch, because the build is still Autotools. Step 3 (CMake port, later) turns it into a CMake option. The prefs choice still applies when it is on.
- BasiliskII hosts the merged binary. Its `main_unix.cpp` and main loop are the entry point.
- `kpx_cpu` lives in its own folder, `BasiliskII/src/kpx_cpu`, next to `uae_cpu`. It is not folded into the BasiliskII source files.
- The config GUI runs in-process, as in BasiliskII. SheepShaver's RPC GUI process (`SheepShaver/src/Unix/main_unix.cpp:860`) is not carried over.
- The CPU core is chosen by the prefs file, not by the ROM. The user made this decision. The ROM facts below are for checking that the setting matches the ROM. Interrupts dispatch to the chosen core. SheepShaver's `MODE_68K` is the Mac ROM's own 68k emulator, not a second core.
- Interrupt flags use atomic operations (GCC `__atomic` builtins), as in SheepShaver. This replaces BasiliskII's `intflag_lock` mutex (`BasiliskII/src/Unix/main_unix.cpp:136`, `:1064-1074`). The flag is one 32-bit word, so atomic read-modify-write is enough. `TakeInterruptFlag` (`BasiliskII/src/Unix/main_unix.cpp`) is one atomic fetch-and, so a tick that lands between the check and the clear is no longer lost. `intlev()` (`BasiliskII/src/uae_cpu/basilisk_glue.cpp`) and `SPCFLAGS_TEST` (`BasiliskII/src/uae_cpu/spcflags.h`) use atomic loads, and spcflags set and clear are atomic. Status: implemented and committed. The build is clean. ThreadSanitizer reports no interrupt-flag or spcflags races. The 68040 config boots to the desktop. Tested with sound on (PipeWire, `nosound false`). The 68040 config reaches the desktop with the audio stream running, and `INTFLAG_AUDIO` goes through `TakeInterruptFlag` (14 hits in about 25 s).
- `tick_inhibit` (`BasiliskII/src/emul_op.cpp`, `BasiliskII/src/Unix/main_unix.cpp`) is now an atomic bool. `EmulOp` writes it and the tick thread reads it. Status: implemented and committed. ThreadSanitizer no longer reports it, and the 68040 config still boots to the desktop.
- Only the chosen core receives interrupts. `TriggerInterrupt` signals only that core. The user made this decision. BasiliskII sets `SPCFLAG_INT` (`BasiliskII/src/uae_cpu/basilisk_glue.cpp:154`). SheepShaver calls `ppc_cpu->trigger_interrupt()` (`SheepShaver/src/kpx_cpu/sheepshaver_glue.cpp:945`). The merged binary keeps one dispatch point that forwards to the chosen core.
- SheepShaver's `main`, `video`, and `emul_op` stay as separate PPC-only files. They are not merged into BasiliskII's versions. The user made this decision.
- SheepShaver's other top-level files also stay as PPC-only files. These are `ether`, `rom_patches`, `rsrc_patches`, `thunks`, `serial`, `prefs_items`, `macos_util`, `name_registry`, `gfxaccel`, and `user_strings`. The user made this decision.
- CPU type comes from the prefs file, not auto-detection. The user made this decision. The ROM-detection facts below are still useful for validating that the setting matches the ROM. BasiliskII reads a 16-bit version at byte 8 (`BasiliskII/src/rom_patches.cpp:834`). Your IICI and Q900 ROMs both read `0x067c`. SheepShaver matches a name string at offset `0x30d064` (`SheepShaver/src/rom_patches.cpp:683-693`). `mac_oldworld_rom4mb.rom` reads "Boot TNT". `newworld86.rom` has "NewWorld" at byte 96 and no string at `0x30d064`, so it only matches after `DecodeROM` runs. Unverified: the PPC check may read past the end of a 512 KB 68k ROM. Also not yet tested: booting `newworld86.rom` in SheepShaver.
- Build: one program with both CPU cores built in. The user made this decision. Step 3's CMake build compiles `uae_cpu` and `kpx_cpu` into the same binary. The prefs setting picks the core at startup.
- Config window: one shared GTK3 window, `BasiliskII/src/Unix/prefs_editor_gtk3.cpp`. SheepShaver's copy is a symlink to it. The settings differ, from `prefs_items.cpp` and the Unix prefs files. BasiliskII-only: `cpu`, `fpu`, `modelid`, JIT options, UDP tunnel. SheepShaver-only: `cpuclock`, `jit68k`, `ignoreillegal`, `nonet`, `screenmodes`, `windowmodes`, `gfxaccel`, `hardcursor`. Shared: `ether`, `etherconfig`, `keycodes`, `keycodefile`, `mousewheelmode`, `mousewheellines`, `idlewait`, `dsp`, `mixer`. The user decided: show only the rows for the chosen CPU core, hiding the rest. Not exhaustive.
- Config window selector: the 68k/PPC core selector goes on the Memory/Misc tab, next to the CPU type row. The user chose this. The tabs are Volumes, Audio/Video, Input, Ports, Memory/Misc, and JIT (`BasiliskII/src/Unix/ui/prefs-editor.ui`, tab titles at lines 434, 832, 1238, 1791, 2040, 2178). CPU type is at line 1829.
- Ports tab networking: `ether` and `etherconfig` are shown for both cores. Both emulators select the host backend (tap, tun, or slirp) with `ether` (`BasiliskII/src/Unix/ether_unix.cpp:240`, `SheepShaver/src/Unix/ether_unix.cpp:240`). `nonet` is shown for PPC only (`SheepShaver/src/prefs_items.cpp:52`). The UDP tunnel rows (`udptunnel`, `udpport`, `udpappletalkonly`) are shown for 68k only. SheepShaver's GUI already hides them. The user chose this.
- Current hiding mechanism: the shared GTK3 window uses compile-time `#ifdef SHEEPSHAVER` branches to hide rows (`BasiliskII/src/Unix/prefs_editor_gtk3.cpp`, `hide_widget` calls at lines ~650-660). The merged build needs runtime hiding by the chosen core instead.
- Audio/Video tab, PPC-only settings: `windowmodes`, `screenmodes`, and `hardcursor` get GUI rows, shown when PPC is chosen. The user chose this. These widgets do not exist in `prefs-editor.ui` yet, so they are new UI work for the implementation step. The shared `screen` key (`win/W/H`, `fbdev/W/H`, `dga/W/H`) stays shared between cores. The shared GTK3 window writes it (`BasiliskII/src/Unix/prefs_editor_gtk3.cpp:347-352`).
- Deferred: row grouping in the Volumes, Input, and Memory/Misc tabs. Volumes rows are all shared. Memory/Misc has BasiliskII-only `cpu` and `modelid`.
- JIT tab: kept for both cores. It shows only the rows for the chosen core. With 68k that is BasiliskII's `jit`, `jitfpu`, `jitcachesize`, `jitlazyflush`, `jitinline`, `jitdebug`, and `jitblacklist` (`BasiliskII/src/prefs_items.cpp:64-70`). With PPC that is SheepShaver's `jit` and `jit68k` (`SheepShaver/src/prefs_items.cpp:58-59`). The user chose this.
- Guest memory mapping: one runtime base for both cores. The user chose this. Both x86_64 builds use direct addressing (host = base + guest). BasiliskII's base is set at runtime (`BasiliskII/src/Unix/main_unix.cpp:682`). SheepShaver's base is a fixed `NATMEM_OFFSET` of `0x10000000` (`SheepShaver/src/Unix/config.h:352`, used at `SheepShaver/src/kpx_cpu/src/cpu/vm.hpp:195-196`). The merged build uses the runtime base for both. The SheepShaver PPC core must read it at runtime. The `MEM_BULK` branch in `vm.hpp` already supports a runtime base, but it is untested and has special cases for the zero page and kernel data. An earlier note called BasiliskII a plain cast. That was wrong. The plain cast applies only with real addressing.
- Unverified: the PPC check may read past the end of a 512 KB 68k ROM. `newworld86.rom` has not been booted in SheepShaver. Code has not started.

## Phase 2

8. **Port the config GUI from GTK3 to SDL3 or Qt6.** Start only after the step 5 parity tests exist.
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
- Commit and push only on explicit instruction. The sandbox has no git identity. Use `git -c user.name=nerdistmonk -c user.email=<author email>`, where the email is that of commit `25aca163` (`git log -1 --format='%an <%ae>' 25aca163`). Add this trailer: `Co-authored-by: copilot-swe-agent[bot] <198982749+Copilot@users.noreply.github.com>`.
- Close background processes cleanly. Stop emulators by literal PID. Do not use `pkill`, `killall`, or `kill $VAR`.
- Run BasiliskII as a non-root user (`macemutest`). Its SCHED_FIFO tick thread fails as root.

## Known gaps

These changes build but are not verified at runtime:

- sshpty: the `_getpty`, `/dev/ptc`, `_CRAY` and `HAVE_NEWS4` arms are removed. `openpty` is now required.
- slirp: the `NEED_TYPEDEFS` and `DECLARE_IOVEC` blocks are removed.
- UAE cores: the MSVC, WIN32 and AMIGA removals are checked only by the BasiliskII build and generator diffs. `uae_cpu_2021` is ARM-only and is not built on this host.
- `dyngen.c`: the HOST_PPC declaration fix (around line 1183) is untested at runtime.
- sigsegv: the ia64, sparc, alpha, mips and hppa removals are checked only by compilation.
- cxmon: `main.cpp` lost an `#include <stdlib.h>` that was not verified. cxmon is not built by the emulator Makefiles.
- Keycodes: `BasiliskII/src/Unix/keycodes` has 364 lines and 6 sections. It is checked by diff and a smoke test only. Key input is not confirmed.
- Pre-existing, not fixed: the `distribution` makefiles use `cvs export`, which does not match this git repo.
- Pre-existing, not fixed: `./configure --with-sdl3` exits 0 even when SDL3 is missing.
- Warnings are unchanged from baseline: BasiliskII 79, SheepShaver 162.
- Non-pthread build (`ac_cv_search_pthread_create=no ./configure --with-sdl3`) failed to link before. The fixes are committed: slirp is gated on pthreads in `configure.ac`, `PlayStartupSound` is a no-op stub in `dummy/audio_dummy.cpp`, and the `use_gui` and `tick_inhibit` declarations moved out of their pthread guards in `main_unix.cpp`. From a clean HEAD plus these edits: pthread has 0 errors and 79 warnings (the same set as HEAD). Non-pthread has 0 errors, 0 undefined references and 36 warnings, 3 of them in `audio_dummy.cpp` from existing stubs. Only `--help` was run. Serial, ethernet, audio and slirp are off in this config.

## Handoff

### Environment

- SDL3 3.4.20 is installed at `/opt/sdl3`. Set `PKG_CONFIG_PATH=/opt/sdl3/lib/pkgconfig` for every configure run.
- Build BasiliskII:
  `cd BasiliskII/src/Unix && ./autogen.sh && PKG_CONFIG_PATH=/opt/sdl3/lib/pkgconfig ./configure --with-sdl3 && make clean && make -j2`
  Skip `./autogen.sh` if `configure` already exists.
- Build SheepShaver:
  `cd SheepShaver/src/Unix && ./autogen.sh && PKG_CONFIG_PATH=/opt/sdl3/lib/pkgconfig ./configure --with-sdl3 && make clean && make -j4`
- A clean build should show 0 errors and 0 undefined references.
- BasiliskII fails as root because its SCHED_FIFO tick thread cannot start. Run it as a non-root user.
- Run tests under Xvfb on `:99`. Start Xvfb first. Stop emulator processes by literal PID.
- Test user `macemutest`, home `/home/macemutest`. Run the emulators from its home with `runuser -u macemutest -- env HOME=/home/macemutest DISPLAY=:99 timeout N <binary>`.
- Binaries: `BasiliskII/src/Unix/BasiliskII` and `SheepShaver/src/Unix/SheepShaver`.
- SheepShaver prefs: `/home/macemutest/ss-home/.config/SheepShaver/prefs`. They set the Old World ROM, `/home/macemutest/ss-hdd/macos9.img` as the disk, 64 MB RAM, `nogui`, `nosound`, `nonet`, `jit false` and `bootdriver -62`.
- ROMs: `/home/macemutest/roms/mac_oldworld_rom4mb.rom` (Old World) and `/home/macemutest/roms/newworld86.rom` (NewWorld, for the 8.6 test).
- Mac OS 7.6.1 HDD: `/home/macemutest/ss-hdd/macos9.img`. The user supplied it.
- Outside the repo, under `/root`: `/root/baseline-src` (pristine pre-Phase-1 tree, for diffs), `/root/macos7-work/macos7-disk.img` (System 7 image), and `/root/rom-work/` (Mac OS 8.6 media, logs and screenshots).
- Sandbox test results are not the user's results. The user tests on a different machine.
- Full GUI testing needs both Xorg and Wayland (sway). PipeWire is the preferred sound system. So far only Xvfb has been used.

### Verified

- Both emulators build with GCC and SDL3.
- Both start under Xvfb as a non-root user. BasiliskII ran 40 s and SheepShaver ran 120 s without crashing.
- Both GTK3 config windows open under Xvfb.
- Mac OS 7.6.1 boots to the desktop in SheepShaver with the Old World ROM. The user reported this. I have not confirmed it myself.

### Not verified

- Key and mouse input, sound, and display output in a full run.
- Anything listed under Known gaps.

### Repo notes

- 82 files in `SheepShaver/src/` are git symlinks into `BasiliskII/src/`. Examples: `SDL`, `CrossPlatform/sigsegv.{h,cpp}`, `slirp`, `Unix/keycodes`, `Unix/prefs_editor_gtk3.cpp`, `Unix/tinyxml2.{h,cpp}`, `Unix/sshpty.{c,h}` and `Unix/disk_sparsebundle.cpp`. Edit only the BasiliskII copy.
- `configure` and `Makefile` are gitignored and generated. Regenerate them with `autogen.sh`.
- `g_resource.cpp` is generated by `glib-compile-resources` (`BasiliskII/src/Unix/Makefile.in:258`). Do not edit it.
- The Makefiles do not track header dependencies. Run `make clean` after header changes. An empty link log with exit code 0 can mean make skipped the relink. Check the binary's mtime.
- `./configure --with-sdl3` exits 0 when SDL3 is missing. Always set `PKG_CONFIG_PATH`, or the link fails with undefined SDL3 symbols.
- Line endings: `tinyxml2.cpp` is CRLF and `tinyxml2.h` is LF.
- `BasiliskII/README` is now UTF-8. The baseline is ISO-8859-1 (`é` is `0xE9`). The file tools cannot write latin-1, so restoring the baseline encoding needs another method.

### Mac OS 8.6 (parked)

- Media: `/root/rom-work/macos86.7z`, joined from the two downloaded WinWorld chunks. The ISO is extracted under `/root/rom-work/macos86/`.
- Old World ROM: the CD does not boot. It stops with a `?` floppy and `bootdriver -62`. Log: `/root/rom-work/oldworld-cd.log`.
- NewWorld ROM: the boot stalls at the Happy Mac. Logs: `/root/rom-work/run-newworld.log`. Screenshots: `/root/rom-work/ss-nw-86-*.png`.
- BasiliskII route (fresh HDD, install from a System 7 rescue disk): failed.
- The user suspects 8.6 needs a NewWorld ROM. This is unresolved.

## Open questions

- Confirm that Autotools is removed once CMake reaches parity. This plan assumes it is.
- Choose the Phase 2 GUI target: SDL3 or Qt6.
- Mac OS 8.6 does not boot yet. With the Old World ROM the CD fails to boot. With a NewWorld ROM boot stalls at the Happy Mac. Which ROM and media should be used?
- Performance and JIT behaviour under direct addressing have not been measured.
- `BasiliskII/README` is now UTF-8. The baseline is ISO-8859-1. Which encoding should it use?
