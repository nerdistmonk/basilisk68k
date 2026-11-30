# Emulator: unimplemented features and quirks

Debugger (GDB stub) items are in `gdb-unimplemented.md`.

## Not implemented

- **Sony and Disk driver codes.** These driver calls are not handled, so they print a warning and return an error to the guest:
  - `SonyStatus(43)` and `SonyControl(100)` come from emulops `0x710f` and `0x710e` (`SONY_STATUS` and `SONY_CONTROL`). The calls come from the ROM Sony driver near `0x0406c3fc`.
  - `DiskControl(100)` is not seen in the traced run, but comes from the same unknown-code path.
  - Source: `BasiliskII/src/sony.cpp:471-472` and `:537-538`, `BasiliskII/src/disk.cpp:434-435`.
  - The meaning of codes 43 and 100 is unknown.
  - No problems were seen in daily use. The warnings were left as-is by user choice, not silenced.

- **Accessor speed impact.** The memcpy-based accessors in `sysdeps.h` (commit `9f4f4f88`) were added to fix misaligned-access UBSan findings. Their effect on the default build's speed was never measured.

## Quirks

- **`ignoresegv` defaults to true** (`BasiliskII/src/prefs_items.cpp:138`). Real emulator faults are skipped silently by default. The SIGSEGV quit path runs only with `ignoresegv false`.
