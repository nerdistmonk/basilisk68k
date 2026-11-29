# macinemu Master Plan

Consolidate BasiliskII (68k) and SheepShaver (PPC) into one Linux-only codebase built with CMake and GCC.

This is a rough draft. The order of steps reflects revisions made during planning.

## Phase 1

1. **Drop non-Linux platforms.** Remove macOS and Windows code paths. Linux is the only supported platform. (done)
2. **Merge SheepShaver into BasiliskII.** Build one binary with both CPU cores. The ROM selects the core.
3. **Port the merged tree to CMake.** Use GCC only. Run the generator chains as CMake custom commands:
   - BasiliskII: `build68k` → `cpudefs.cpp`; `gencpu` → `cpuemu.cpp`; `gencomp` → `compemu.cpp`.
   - SheepShaver: `dyngen` and `genexec.pl` → `ppc-execute-impl.cpp`, plus the precompiled path.
4. **Make direct addressing the SheepShaver default.** Guest address 0 is mapped at a non-zero host offset, so the low-memory mapping needs neither root nor a file capability. This replaces the earlier `setcap` step. Real addressing stays available through `--enable-addressing=real`.
5. **Reach GTK3 config parity with GTK2.** Every setting in `prefs_editor_gtk.cpp` must be reachable in `prefs_editor_gtk3.cpp`. Parity tests must exist before step 7.
6. **Finish the SDL3 backend.** Complete `video_sdl3.cpp` and `audio_sdl3.cpp` and test them.
7. **Remove GTK2 and SDL2 code.** Do this only after steps 5 and 6 are done.

## Phase 2

8. **Port the config GUI from GTK3 to SDL3 or Qt6.** Start only after the step 5 parity tests exist.

## Phase 3

9. **AU/X MMU support.** Depends only on Phase 1.

## Open questions

- Confirm that Autotools is removed once CMake reaches parity. This plan assumes it is.
- Choose the Phase 2 GUI target: SDL3 or Qt6.
- Testing the PPC core needs a real PowerMac ROM, which has not been supplied yet.
- Performance and JIT behaviour under direct addressing have not been measured.
