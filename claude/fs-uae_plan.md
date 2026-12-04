# Replacing vendored uae_cpu with fs-uae's CPU core

Status: full replacement declined by the user (2026-12-03). The core is improved in place instead; see `plan.md`, Planned work. The phases below are kept for reference only. The "Cheaper alternative" section still applies to the MMU. The SoftFloat FPU was declined too (2026-12-03): the FPU keeps host long double arithmetic, with bugs fixed one at a time. Only fs-uae's packed decimal conversion was ported (`9a80759b`). The Open questions at the end are moot. Since the 68000/68010 removal (see `completed.md`), our core has no 68000, 68010, Classic ROM, 24-bit addressing or real addressing support, so the 68000, SE/Plus and 24-bit items below no longer apply.

## Why

Our `src/uae_cpu` is the old UAE 0.8-era core (`src/uae_cpu/newcpu.cpp` header). It has no 68060 support and no MMU translation. Its FPU uses host floating point, not SoftFloat, so results can differ from real hardware.

fs-uae (`nerdistmonk/fs-uae`, a fork of FrodeSolheim/fs-uae) has:
- CPU models 68000 through 68060 (`cpuemu_0` through `cpuemu_50`, 15 files).
- A real MMU translation path (`cpummu30.cpp`, `mmu030_table_search`, PMOVE/PTEST/PFLUSH).
- A SoftFloat FPU (`softfloat/`, `fpp_softfloat.cpp`).

uae4arm (`lubomyr/uae4arm`) was checked and ruled out. Its MMU ops (`mmu_op30fake_*` in `src/newcpu.cpp`) are stubs: PFLUSH clears MMUSR and PTEST only matches TTRs.

Both fs-uae and uae4arm are GPL-2.0, the same license as this project.

## Current coupling

- `src/uae_cpu`: 38 files, about 32k lines.
- Mac code outside `uae_cpu` makes 112 CPU API calls across 18 files (`m68k_*`, `SPCFLAG_*`, `Execute68k`, `Start680x0`).
- fs-uae `newcpu.cpp` includes 22 Amiga modules (`custom.h`, `blitter.h`, `audio.h`, `inputdevice.h`, `gdb_server.h`, and more) and has 113 custom, CIA, or blitter references.

## Phases

### 0. Decide scope (user)
- Which CPU models are needed. Mac targets range from 68000 (Plus, SE) to 68030 and 68040 (IIci, Quadra 650).
- Whether MMU translation is needed. Mac OS 6 and 7 are not known to need it; A/UX and some PMMU software do.
- Whether the JIT is kept. Our `fastest` build uses direct addressing with the x86 JIT (`src/uae_cpu/compiler/`).

### 1. Spike: standalone core build
- On a new branch, copy fs-uae's core (`newcpu*`, `cpustbl`, `cpudefs`, `cpuemu_*`, `cpummu*`, `fpp*`, `softfloat/`, `readcpu`, `gencpu`) into a scratch tree.
- Replace the 22 Amiga includes with stub headers that define only the symbols the core needs.
- Success: compiles with 0 warnings and runs a small 68000 and 68030 test program.
- No Mac code changes in this phase.

### 2. Glue rewrite
- Replace `src/uae_cpu/basilisk_glue.cpp` with a version built on fs-uae's memory bank API.
- Cover:
  - RAM, ROM, and frame-buffer mapping for each ROM version.
  - 24-bit masking (`TwentyFourBitAddressing`).
  - ROM emulator traps (`M68K_EMUL_OP`) used by the ROM patches.
  - ROM breakpoints.
  - The 60 Hz interrupt via the spcflags mechanism.
  - The gdb stub (`src/Unix/gdb_stub.cpp`).
  - `Execute68k` and `Start680x0`.

### 3. Build integration
- Keep our `build68k`, `gencpu`, and `gencomp` CMake targets (`src/Unix/CMakeLists.txt`).
- Generate fs-uae's `cpustbl` and `cpuemu` tables from them.
- Link SoftFloat as a library.

### 4. Validation
- Boot matrix, each compared against the current `master`:
  - SE and Plus ROMs. These boot only in banks mode today, and `CheckROM()` rejects the Plus ROM.
  - IIci and Quadra 650 ROMs in the current direct build.
  - System 6.0.8 and System 7.6.1 images.
- Run an instruction-level test suite on both cores. fs-uae's `cputest/` is a starting point.
- Measure speed, interpreter only, against the current JIT.
- Check that the gamepad, GUI, and gdb stub still work.

### 5. Cutover
- Merge only at parity on the boot matrix.
- Remove `src/uae_cpu` after the merge.
- Credit fs-uae in `credits.md` and keep `COPYING` correct.

## Risks

- JIT: fs-uae's x86-64 JIT (`jit/x86/`, about 26k lines) comes with the core, so it isn't a separate decision. It is built on fs-uae's memory interface (`memory.h`, `memory-uae.h`) and its own bus-error recovery (`exception_handler.cpp`). It needs adapting to our direct addressing and our signal handling. Our JIT (`src/uae_cpu/compiler/`, about 17k lines) comes from the same Bernd Meyer lineage. The fs-uae version is newer, but I haven't diffed the two.
- Direct addressing: our `fastest` build relies on `MEMBaseDiff` host offsets. fs-uae's memory model would need to be rebuilt around it.
- 24-bit addressing: `TwentyFourBitAddressing` is our own concept, so it would need reimplementation. The Mac II 24-bit ROM is already blocked (see `src/rom_patches.cpp` `CheckROM()`).
- Classic patches (`patch_rom_classic`) depend on fixed ROM offsets. The instruction semantics should be the same, but the trap mechanism changes.
- Amiga coupling: 113 references in `newcpu.cpp` alone. The work is mechanical but large.
- No accuracy gain has been measured yet. The instruction test in phase 4 should come before any commitment to the full port.

## Cheaper alternative

Port only fs-uae's MMU (`cpummu30.cpp`) or SoftFloat FPU into our core, keeping our glue. This is far smaller but gives one feature instead of a more accurate core.

## Open questions

1. Is MMU needed for the target systems?
2. Is the JIT adapted and kept, or is an interpreter-only start acceptable? Taking the core brings fs-uae's JIT with it.
3. Should the spike start on a new branch, leaving `master` untouched?
