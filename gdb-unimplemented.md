# GDB stub: unimplemented features and quirks

Scope: `BasiliskII/src/Unix/gdb_stub.cpp`, enabled by `--gdb-port` or the Ports pane "GDB stub port". User-facing docs are in the `gdb-port` section of `BasiliskII/README`.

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
