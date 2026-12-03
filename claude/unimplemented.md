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
- **No address error on an odd instruction fetch.** A real 68000 raises exception 3 when the PC is odd. The emulator checks odd addresses only for data operands (`src/uae_cpu/newcpu.cpp:587`), and `m68k_setpc` (`src/uae_cpu/newcpu.h:178`) does no check. Guest code that jumps to an odd address keeps running, where a real Mac would show an address-error bomb. Software that does this would crash on real hardware, so it is rare. Left as is by user choice. Reproduced at runtime on `a5e34237` with the gdb stub, JIT off. The stub set PC to odd `0x11001`, where `BRA.s *` (`60 FE`) was written. The loop kept running with PC at `0x11001` and A7 unchanged, so no exception frame was pushed. The same loop at even `0x11010` behaved the same way. This tests the fetch path, not a guest jump.
- **2 MB ROMs (Quadra 840AV).** The ROM loader accepts only 64 KB, 128 KB, 256 KB, 512 KB and 1 MB files (`src/Unix/main_unix.cpp:523`); a 2 MB ROM is refused with the ROM size error. Moved from the inherited TODO list.
- **System 6.0.x.** Declined: `readme.md` lists it under "Never to be implemented" (Mini vMac covers it, and System 7 runs most System 6 software). The `system6` branch (`origin/system6`) has the earlier attempt.
- **Classic ROM support is unverified.** Classic ROMs load only in an `ADDRESSING=banks` build: `CheckROM()` accepts only 32-bit-clean ROMs with direct or real addressing (`src/rom_patches.cpp:832-837`). The settings window offers only the IIci and Quadra 650 models, and no Classic ROM is in the test set. Two items from the inherited TODO list were never checked:
  - Mouse button and movement are said to be broken with the ROM mouse handler.
  - Sound output.

## Quirks

- **`ignoresegv` defaults to true** (`src/prefs_items.cpp:145`). Real emulator faults are skipped silently by default. The SIGSEGV quit path runs only with `ignoresegv false`.
- **The Quadra 650 reports itself as a Quadra 900.** The settings window's "Quadra 650" entry is `modelid 14`, the Quadra 900's ID, so Mac OS identifies it as a Quadra 900 (Gestalt machine type 20). Left as is for now (see `plan.md`, Open decisions).
- **RAM is capped at 1023 MB** (`src/Unix/main_unix.cpp:440`). Apple Personal Diagnostics fails above that, so a larger `ramsize` is cut to 1023 MB. Not fixed by user choice: no 68k Mac came close (a real IIci takes at most 128 MB, a Quadra 650 at most 136 MB), and System 7 and Mac OS 8.1 were not built for that much.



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
