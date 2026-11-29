# macinemu Master Plan

Consolidate BasiliskII (68k) and SheepShaver (PPC) into one Linux-only codebase built with CMake and GCC.

This is a rough draft. The order of steps reflects revisions made during planning.

## Status

`origin/master` is at `25aca163`.

- Done: steps 1 and 4.
- In progress: step 6 (SDL3 backend).
- Not started: steps 2, 3, 5, 7, 8 and 9.
- Next by plan order: step 2. Confirm its design questions (see Open questions) before writing code.
- The edits to this file are uncommitted. Commit only when asked.

## Phase 1

1. **Drop non-Linux platforms.** Remove macOS and Windows code paths. Linux is the only supported platform.
   *Done in `25aca163`. Removed macOS, Windows, BeOS, AmigaOS, BSD and other non-Linux code, build logic and docs. See Known gaps.*
2. **Merge SheepShaver into BasiliskII.** Build one binary with both CPU cores. The ROM selects the core.
   *Not started. Needs a design pass first (see Open questions).*
3. **Port the merged tree to CMake.** Use GCC only. Run the generator chains as CMake custom commands:
   - BasiliskII: `build68k` → `cpudefs.cpp`; `gencpu` → `cpuemu.cpp`; `gencomp` → `compemu.cpp`.
   - SheepShaver: `dyngen` and `genexec.pl` → `ppc-execute-impl.cpp`, plus the precompiled path.
   *Not started. No CMake files exist yet.*
4. **Make direct addressing the SheepShaver default.** Guest address 0 is mapped at a non-zero host offset, so the low-memory mapping needs neither root nor a file capability. This replaces the earlier `setcap` step. Real addressing stays available through `--enable-addressing=real`.
   *Done in `85901388`. Configure defaults to `direct`.*
5. **Reach GTK3 config parity with GTK2.** Every setting in `prefs_editor_gtk.cpp` must be reachable in `prefs_editor_gtk3.cpp`. Parity tests must exist before step 7.
   *Not started. Both `prefs_editor_gtk3.cpp` files exist, but no parity tests do.*
6. **Finish the SDL3 backend.** Complete `video_sdl3.cpp` and `audio_sdl3.cpp` and test them.
   *In progress. Both files are in `BasiliskII/src/SDL/` and build. Both emulators start under Xvfb. Key input and sound are not tested.*
7. **Remove GTK2 and SDL2 code.** Do this only after steps 5 and 6 are done.
   *Not started.*

## Phase 2

8. **Port the config GUI from GTK3 to SDL3 or Qt6.** Start only after the step 5 parity tests exist.
   *Not started.*

## Phase 3

9. **AU/X MMU support.** Depends only on Phase 1.
   *Not started.*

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
- Run tests under Xvfb. Stop emulator processes by PID.
- Test media is outside the repo. The SheepShaver ROM is `/home/macemutest/roms/mac_oldworld_rom4mb.rom`. The Mac OS 7.6.1 HDD image is `/home/macemutest/ss-hdd/macos9.img`, which boots to the desktop.

### Verified

- Both emulators build with GCC and SDL3.
- Both start under Xvfb as a non-root user. BasiliskII ran 40 s and SheepShaver ran 120 s without crashing.
- Both GTK3 config windows open under Xvfb.
- Mac OS 7.6.1 boots in SheepShaver with the Old World ROM.

### Not verified

- Key and mouse input, sound, and display output in a full run.
- Anything listed under Known gaps.

## Open questions

- Confirm that Autotools is removed once CMake reaches parity. This plan assumes it is.
- Choose the Phase 2 GUI target: SDL3 or Qt6.
- Mac OS 8.6 does not boot yet. With the Old World ROM the CD fails to boot. With a NewWorld ROM boot stalls at the Happy Mac. Which ROM and media should be used?
- Performance and JIT behaviour under direct addressing have not been measured.
- Step 2: should the PPC core stay in its own `kpx_cpu` tree, or be folded into the BasiliskII source tree?
- `BasiliskII/README` is now UTF-8. The baseline is ISO-8859-1. Which encoding should it use?
