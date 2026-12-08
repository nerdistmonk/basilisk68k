# Debugging the Mac with gdb

Basilisk68k has a built-in gdb server (the "gdb stub"). With it, gdb can stop the emulated Mac, step through 68k code one instruction at a time, set breakpoints, and read or change the Mac's registers and memory. It is for looking at Mac code (the ROM, the System, an application). For debugging the emulator itself, run the emulator under ordinary gdb instead, with a `./build_debug` build.

There are no Mac symbols, so you work with addresses, not function names.

## What you need

A gdb that understands the 68k. The normal `gdb` on most distributions only knows the PC's own processor.

- Ubuntu and Debian: `sudo apt install gdb-multiarch`, then run `gdb-multiarch`.
- Elsewhere: start your gdb and type `set architecture m68k`. If it answers `The target architecture is set to "m68k".`, it will do. If it says `Undefined item: "m68k".`, you need a different gdb.

## Turning it on

Set a port number in one of these places (0 means off):

- Settings window, **Ports** tab, **GDB Debug Server Port**.
- The prefs file: `gdb-port 1234`.
- The command line: `--gdb-port 1234`.

With a port set, the emulator stops just before the Mac runs its first instruction and prints:

```
gdb stub: waiting for gdb on 127.0.0.1:1234
```

The Mac does not start until gdb connects and tells it to continue, so an emulator window that does nothing is normal at this point. The setting is saved like any other, so set it back to 0 when you are done, or every launch will wait for gdb.

Other things to know:

- It only listens on 127.0.0.1, so only programs on the same PC can connect.
- The JIT is turned off while a port is set, because breakpoints and stepping need the interpreter. The Mac runs slower.

## Connecting

In another terminal:

```
gdb-multiarch
(gdb) set endian big
(gdb) target remote localhost:1234
```

`set endian big` is required; type it before `target remote`. The 68k is big-endian, and gdb cannot be told that over the connection.

gdb then shows where the CPU is stopped, for example:

```
warning: No executable has been specified and target does not support
determining executable automatically.  Try using the "file" command.
0x0100002a in ?? ()
```

The warning is normal (there is no Mac program file to load), and `?? ()` just means gdb has no name for that address. Type `continue` (or `c`) to start the Mac.

## Where things are in memory

- **RAM** starts at address 0.
- **ROM** starts right after RAM, so its address is the RAM size: `0x1000000` with 16 MB, `0x4000000` with 64 MB, `0x8000000` with 128 MB. In a `banks` build (`-DADDRESSING=banks`) it is always `0x40800000`.
- The Mac starts at ROM + `0x2a`. That is the first stop gdb shows (`0x0100002a` above, with 16 MB).
- gdb can read RAM and ROM, and change RAM. Any other address (screen memory, hardware) gives `Cannot access memory at address ...`.

The Mac keeps many system values at fixed low addresses (its "low-memory globals"). For example, `Ticks` at `0x16a` counts sixtieths of a second since startup:

```
(gdb) x/wx 0x16a
0x16a:	0x00000267
```

## Registers

`d0` to `d7`, `a0` to `a5`, `fp` (a6), `sp` (a7, the stack pointer in use at that moment), `ps` (the status register; gdb calls it `ps`, not `sr`) and `pc`. The FPU and the CPU's control registers are not available.

## Useful commands

| Command | What it does |
|---|---|
| `c` (`continue`) | Let the Mac run. |
| Ctrl-C | Stop the Mac wherever it is. gdb shows `Program received signal SIGINT, Interrupt.` |
| `si` (`stepi`) | Run one instruction. |
| `break *0x100008c` | Stop when the Mac reaches that address. Note the `*`. `hbreak *...` works the same way. |
| `info breakpoints`, `delete` | List breakpoints; delete them all (`delete 1` deletes one). |
| `info registers` | Show all registers. `info registers pc ps` shows just those. |
| `p/x $d0` | Show one register in hex. |
| `set $d0 = 0x1234` | Change a register. |
| `x/4i $pc` | Disassemble 4 instructions at the PC. |
| `x/8xb 0x1000000` | Show 8 bytes in hex. `x/4wx` shows 4 long words (32-bit). |
| `set {int}0x2000 = 0x12345678` | Write a long word to RAM. |

## Finishing

- `quit` (answer `y`) or `detach`: gdb lets go and the Mac carries on running. Then shut it down from **Special > Shut Down** as usual.
- `kill`: closes the emulator immediately, which is like pulling the Mac's power cord. Mac OS gets no chance to close its disks, so this can damage a disk image. Avoid it when a disk is attached.
- Once gdb has disconnected, the emulator stops listening. To connect again, quit and restart the emulator.

## Limits

- No watchpoints (`watch`, `rwatch`, `awatch`). Only breakpoints on an address are supported.
- The Mac's windows are not redrawn while it is stopped.
- Stepping over a `STOP` instruction waits until the next interrupt arrives.
- A breakpoint on the very first instruction (ROM + `0x2a`) set before you continue shows as a plain stop instead of `Breakpoint 1, ...`. The address is still correct.
- No source-level debugging: `step`, `next`, `finish` and `bt` need symbols and do not help here. Use `si`, `break *address` and `x/i`.
