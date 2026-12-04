# Emulator: unimplemented features and quirks

## Not implemented

- **Sony and Disk driver codes.** These driver calls are not handled, so they print a warning and return an error to the guest:
  - `SonyStatus(43)` and `SonyControl(100)` come from emulops `0x710f` and `0x710e` (`SONY_STATUS` and `SONY_CONTROL`). The calls come from the ROM Sony driver near `0x0406c3fc`.
  - `DiskControl(100)` is not seen in the traced run, but comes from the same unknown-code path.
  - Source: `src/sony.cpp:486` and `:552`, `src/disk.cpp:434`.
  - The meaning of codes 43 and 100 is unknown.
  - No problems were seen in daily use. The warnings were left as-is by user choice, not silenced.

- **Accessor speed impact.** The memcpy-based accessors in `sysdeps.h` (commit `9f4f4f88`) were added to fix misaligned-access UBSan findings. Their effect on the default build's speed was never measured.

- **Predictable guest TCP ISNs.** libslirp starts the initial sequence number at a fixed value (`src/libslirp/src/tcp_subr.c:50`, marked `/* wrong */`) rather than a random one, and the shim has no RNG. A predictable ISN is weaker against off-path TCP attacks. Left as vendored by user choice. Recorded in `8f70cedb`.
- **No address error on an odd instruction fetch.** A real 68000 raises exception 3 when the PC is odd. The 68020 and later allow odd data accesses but still raise it for an odd PC. `m68k_setpc` (`src/uae_cpu/newcpu.h:178`) does no check, and the generated CPU code has no address-error checks at all: `gencpu` emits them only for the 68000 prefetch table, which is not built because `USE_PREFETCH_BUFFER` is 0 (`src/Unix/sysdeps.h:68`, `src/uae_cpu/gencpu.c:2483`). An earlier version of this entry cited a data-operand check in `newcpu.cpp`; that was `verify_ea`, used only by the dead `m68k_verify`, and removed in `e58eaa73`. Guest code that jumps to an odd address keeps running, where a real Mac would show an address-error bomb. Software that does this would crash on real hardware, so it is rare. Left as is by user choice. Reproduced at runtime on `a5e34237` with the gdb stub, JIT off. The stub set PC to odd `0x11001`, where `BRA.s *` (`60 FE`) was written. The loop kept running with PC at `0x11001` and A7 unchanged, so no exception frame was pushed. The same loop at even `0x11010` behaved the same way. This tests the fetch path, not a guest jump.
- **2 MB ROMs (Quadra 840AV).** The ROM loader accepts only 64 KB, 128 KB, 256 KB, 512 KB and 1 MB files (`src/Unix/main_unix.cpp:523`); a 2 MB ROM is refused with the ROM size error. Moved from the inherited TODO list.
- **68060.** Declined (2026-12-04): basilisk68k targets real Apple hardware, and no Mac shipped with a 68060 (it was used in Amigas and accelerator boards). The core goes up to the 68040.
- **System 6.0.x.** Declined: `readme.md` lists it under "Never to be implemented" (Mini vMac covers it, and System 7 runs most System 6 software). The `system6` branch (`origin/system6`) has the earlier attempt.
- **Classic ROM support is unverified.** Classic ROMs load only in an `ADDRESSING=banks` build: `CheckROM()` accepts only 32-bit-clean ROMs with direct or real addressing (`src/rom_patches.cpp:832-837`). The settings window offers only the IIci and Quadra 650 models, and no Classic ROM is in the test set. Two items from the inherited TODO list were never checked:
  - Mouse button and movement are said to be broken with the ROM mouse handler.
  - Sound output.
- **Rare CD-ROM driver requests** (`src/cdrom.cpp`). These `.AppleCD` control calls print `FATAL: ... unimplemented call` and return `controlErr`. The emulator keeps running; the Mac program just gets the error:
  - ReadHeader (102): the header of a data sector.
  - ReadMCN (110): the disc's catalogue (barcode) number.
  - ReadISRC (111): a track's recording code.
  - ReadAudio (115): raw digital audio from a music track, as used by QuickTime's CD import. Normal audio CD playback does not use it.
  - ReadAllSubcodes (116): raw subchannel data, such as CD+G graphics.
  - SetTrackList, GetTrackList and GetTrackIndex (122–124): playlists kept by the driver.
  - Audio positioning type 3 (a playlist index, `position2msf`) returns `paramErr` without a message.
  - Judged not worth implementing (2026-12-03), with the user's agreement: they are rarely used, and no CD image or program that sends them is in the test set. Data reads, ReadTOC (types 1–5), audio playback and Get/SetPlayMode work. Moved from the inherited TODO list, whose "TOC type 5" entry was out of date: type 5 (session information) is implemented.
- **Read-verify is treated as a plain read** (`src/disk.cpp:334`). A Mac program asks for a read-verify by adding `rdVerify` (64, `src/include/macos_util.h:138`) to `ioPosMode` on a normal Read. A real driver compares the disk with the caller's buffer and returns `dataVerErr` (-68) on a mismatch. `DiskPrime` ignores the flag: it reads the disk into the buffer and reports success. The inherited TODO feared a read-verify would fall into the write branch. It does not: read or write is chosen from `ioTrap` (the Read or Write trap), not `ioPosMode`. The floppy (`src/sony.cpp:348`) and CD-ROM (`src/cdrom.cpp:604`) drivers behave the same way. Judged not worth implementing (2026-12-03), with the user's agreement. The disk is a host file, and a failed host write is already returned to the guest, so a verify has nothing to catch. Found by reading the code; no guest program that issues a read-verify was run.
- **Floppy sector tags are not kept** (`src/sony.cpp`). 400K and 800K Mac floppies stored 12 hidden tag bytes per sector (file number, fork, block number, date), which the floppy driver copied to low memory (`0x2fc`–`0x307`) on each read. Floppy images here are plain 512-byte sectors, so there are no tags. On a read, the driver zeroes that 12-byte area (`src/sony.cpp:355`). Control call 8 (Set tag buffer) is accepted and ignored (`src/sony.cpp:446`). Tags the Mac supplies on a write are dropped. HFS and System 7 do not use tags. Only very old disk repair tools, tag-preserving duplicators and some copy protection relied on them. The floppy driver's rdVerify is covered by the read-verify entry above. Judged not worth implementing (2026-12-03), with the user's agreement. Moved from the inherited TODO list. Found by reading the code; not runtime-tested.

- **Guest memory is not isolated from the host when the JIT is on.** A guest address becomes a host address as `MEMBaseDiff + address`, with no range check, both in the CPU and for pointers passed to drivers. Left as is by user choice (2026-12-03). Confirmed at runtime on `9e0d5b25` (System 7.6.1, Quadra 650 ROM, 64 MB):
  - **JIT off.** The sum is 64-bit (`src/uae_cpu/memory.h:127`), so a guest reaches only the 4 GB above `MEMBaseDiff`. A gdb survey of `/proc/<pid>/maps` found only Mac RAM, ROM, scratch and the frame buffer there. A wild pointer hits unmapped memory and faults.
  - **JIT on.** Compiled loads and stores carry the `0x67` address-size prefix (`ADDR32`, `src/uae_cpu/compiler/codegen_x86.cpp:143`, 32 uses), so the sum wraps at 4 GB. Compiled guest code can read and write any host memory below 4 GB: the non-PIE binary's data and BSS (including `cache_tags` handler pointers the JIT calls), the `brk` heap and the translation cache. A test app stored `0x0B5E55ED` 5000 times to guest `(T - MEMBaseDiff) mod 2^32`. The interpreted passes faulted and were skipped (`ignoresegv true`); once the loop was compiled, the value appeared at host `T = 0xa19ff0`, past the end of `.bss`, below Mac RAM. A second app wrote one value into the 8 MB translation cache, which `vm_acquire` packs right after RAM and the frame buffer (guest `0x04243000`–`0x04a43000` with 64 MB).
  - Moving the cache below RAM would not help, because the wrap reaches there too. A fix would drop the wrap in the JIT's guest memory paths (`ADDR32`, the 32-bit `lea_l_brr` in `get_n_addr`) and audit every path for clean upper register bits.
- **FPU exception traps.** The FPCR exception enable byte is dropped (`get_fpcr`/`set_fpcr`, `src/uae_cpu/fpu/impl.h`), so an enabled FPU exception (BSUN, SNAN, OPERR, OVFL, UNFL, DZ, INEX) never traps. The FPSR exception and accrued flags are still set, and the result is the IEEE default (infinity, NaN and so on), so the program carries on. Only a program that enables traps and relies on its handler running notices, for example one that wants to stop on a divide by zero. Traps would need the enable byte kept, a check after every FPU op, the 68881/68882 and 68040 trap timing, FSAVE/FRESTORE frames holding the exceptional operand, and the JIT handing FPU code to the interpreter while traps are on. fs-uae supports them only with its SoftFloat FPU; its host FPU mode and its JIT FPU do not. Kept by user choice (2026-12-04), as part of keeping the x87 FPU.
- **CPU flags the 68k manuals call undefined.** Motorola leaves some condition flags undefined after a few instructions, but real chips leave specific values that differ between the 68030 and 68040. fs-uae copies them per CPU model from hardware tests; our core does not, so those flags may not match a real Mac. The cases are DIVU and DIVS on overflow and divide by zero, CHK and CHK2, the BCD V flag on the 68030, and which half MULL writes on the 020/030 when Dh and Dl are the same register. Judged not worth implementing (2026-12-03), with the user's agreement: Mac software should not rely on undefined flags, and no real hardware is available to check fs-uae's values. Left out of the fs-uae CPU fixes.

## Untested

- **Sparse bundles in a live guest.** The error-comparison fix (`63937f5f`, `src/Unix/disk_sparsebundle.cpp`) was checked with a harness only.
- **SCSI scatter/gather.** The length check (`50203a16`) is compile-only. No SCSI device is available to test with.
- **Parallel printing (`lp`).** A serial port pref naming a Linux parallel device (`LP_MAJOR`, `src/Unix/serial_unix.cpp:250`) sends the Mac's port output as raw bytes. 68k Macs had no parallel port; this exists only to route a serial port to a host printer. It needs hardware, and the sandbox has no `lp` driver.

## Quirks

- **`ignoresegv` defaults to true** (`src/prefs_items.cpp:144`). Real emulator faults are skipped silently by default. The SIGSEGV quit path runs only with `ignoresegv false`.
- **The Quadra 650 reports itself as a Quadra 900.** The settings window's "Quadra 650" entry is `modelid 14`, the Quadra 900's ID, so Mac OS identifies it as a Quadra 900 (Gestalt machine type 20). Kept by user choice (2026-12-03), as the safer option. Reporting a Quadra 650 would need `modelid 30` (Gestalt 36): a `case 30` in `ModelCPUType` (`src/include/mac_model.h`), the model menu and strings, and handling of saved `modelid 14` prefs.
- **RAM is capped at 1023 MB** (`src/Unix/main_unix.cpp:440`). Apple Personal Diagnostics fails above that, so a larger `ramsize` is cut to 1023 MB. Not fixed by user choice: no 68k Mac came close (a real IIci takes at most 128 MB, a Quadra 650 at most 136 MB), and System 7 and Mac OS 8.1 were not built for that much.
- **The FPU computes with host x87 long doubles, not SoftFloat.** The 64-bit mantissa matches the 68881/68882/68040 extended format, but results come from the host's x87 unit and C library, so transcendental functions (FSIN, FETOX, FLOGN and the like) can differ from real hardware in the last bits. For the same reason, at extended precision they are not rounded in the FPCR's mode: the C library computes them in round-to-nearest, while fs-uae runs Motorola's FPSP routines and rounds their last step in that mode. Matching it would mean porting those routines. Kept by user choice (2026-12-03); bugs are fixed one at a time instead. The one exception is packed decimal conversion (FMOVE.P), which uses integer code ported from fs-uae's SoftFloat (`fpu/decimal.cpp`, `9a80759b`).
- **A single-precision tiny result is stored normalized.** fs-uae keeps (1+2^-20)·2^-140 rounded to single as an unnormalized extended number with the single minimum exponent (`3f810000 00020000`); we store the same value normalized (`3f730000 80000000`). The x87 cannot hold an unnormalized number as an operand, so the value is kept in the form it can use. Only a program that saves the register with FMOVE.X or FMOVEM and compares the bits notices. `fputest5` checks 37 and 61 still fail for this reason. Kept by user choice (2026-12-03): matching it would need a per-register flag and a conversion on FMOVE.X/FMOVEM, and with the JIT on, those instructions handed to the interpreter, for a difference in form only.
- **An odd extended denormal loses its last bit.** With a zero exponent, the 68k scales the mantissa by 2^-16446, the x87 by 2^-16445, so the 68k has one more bit at the bottom of its range. Loads shift the mantissa right by one, so an odd 68k denormal loses its last bit, with ties rounded away from zero so the smallest one stays nonzero. Stores shift it back left, which is exact (`31d71e63`). This affects only extended values below about 10^-4932, and is noticed only by a program that builds such a value bit by bit or compares saved register bits. Kept by user choice (2026-12-04), as part of keeping the x87 FPU for speed.
- **With the JIT FPU compiler on, the FPSR exception and accrued bytes are not kept up to date.** Instructions the JIT compiles (FADD, FMUL, FCMP, FBcc and the like) set the condition codes and give the right values, but never set or clear the exception flags (DZ, OVFL, INEX2, BSUN and so on), as in fs-uae's JIT. Only a program that reads those flags, for example to report an overflow, notices. For exact flags, turn off "Compile FPU instructions" (`jitfpu false`); the JIT still compiles everything else. Chosen by the user (2026-12-03).



# GDB stub: unimplemented features and quirks

Scope: `src/Unix/gdb_stub.cpp`, enabled by `--gdb-port` or the Ports pane "GDB stub port". User-facing docs are the `--gdb-port` entry in `--help`.

## Declined by choice

- **Watchpoints (Z2–Z4).** Not implemented; these requests return an empty reply. A watchpoint would need a check on every memory access, which slows the interpreter, and it would miss writes made by host-side DMA (disk and ethernet) that bypass the CPU. Only Z0 and Z1 (PC matches) are supported.
- **Big-endian in the target XML.** Not implemented. gdb's m68k target description has no endianness field, so the stub cannot set it. Documented instead: gdb needs `set endian big`.

## Known limitations (not yet decided)

- Stepping over a STOP instruction blocks until the next interrupt.
- The window is not updated while the CPU is halted.
- The SIGSEGV path calls `gdb_stub_shutdown` from a signal handler. This is an accepted risk. It was runtime-tested and did not hang, but a self-deadlock on the lock window was not ruled out.

## Quirks

- **Reset-PC breakpoint label.** With a breakpoint at `0x0400002a` set before gdb connects, the stop prints as a plain stop instead of `Breakpoint 1, ...`. The PC is correct. The cause is unknown.
- **Disconnect while halted.** By design, the emulator resumes and the stub stops listening. Later connections fail until the emulator restarts.
- **Unreproduced `g` mismatch.** A `g` register read once failed to match on a first launch. It did not reproduce in six later launches.
