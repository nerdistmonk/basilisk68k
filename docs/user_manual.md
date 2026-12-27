# Basilisk68k User Manual

Basilisk68k emulates a Macintosh IIci (68030) or Quadra 650 (68040) and runs 68k-era Mac OS on Linux. This manual covers building, setting up and running it. Feature details live in the [readme](../readme.md) and the topic guides linked below.

## Contents
1. [What you need](#1-what-you-need)
2. [Building](#2-building)
3. [First start](#3-first-start)
4. [The settings window](#4-the-settings-window)
5. [Running the Mac](#5-running-the-mac)
6. [Keyboard, mouse and gamepads](#6-keyboard-mouse-and-gamepads)
7. [Command line](#7-command-line)
8. [Settings files](#8-settings-files)
9. [Troubleshooting](#9-troubleshooting)
10. [More documentation](#10-more-documentation)

## 1. What you need

### To build
- GNU/Linux on x86-64. Linux is the only supported platform.
- GCC (C and C++), tested with 14.2 and 16.2. The code uses C23 attributes such as `[[maybe_unused]]`, so an older GCC will fail to parse it.
- If you use GCC 15 or newer, your binutils must be new enough to assemble what GCC emits. An old `as` fails with ``unknown pseudo-op: `.base64` ``. Upgrade binutils (2.41 or newer has been seen to fix this) or use a GCC your binutils supports.
- CMake 3.16 or newer, pkg-config, and GNU make or ninja.
- SDL3 3.0 or newer with development files, found through pkg-config. Set `PKG_CONFIG_PATH` if it is installed outside the default paths.
- Optional: SANE development files (`sane-backends`; `libsane-dev` on Debian and Ubuntu) for the emulated scanner.

If your distribution does not ship a current toolchain and SDL3, build in a container or on a distribution that does.

### To run
- A Macintosh ROM file for a IIci or Quadra 650. Basilisk68k does not include one.
- A bootable Mac OS disk image. The IIci needs System 7.0 or newer, and the Quadra 650 needs System 7.5 or newer. System 7.6.1 is a good choice for both.
- Optional host tools for some features: the `ip` command for tap networking, CUPS for printing, SANE for scanning.

## 2. Building

From the repository root:

```
./build_release
```

This does a clean optimised build in `build/release/`. The emulator is `build/release/basilisk68k`. The release binary has no debug info; use `./build_debug` (`-O0 -g`, output in `build/debug/`) when you need gdb backtraces.

Or run CMake yourself:

```
cmake -S src/Unix -B build
cmake --build build -j$(nproc)
```

The emulator is then `build/basilisk68k`. Install with `cmake --install build` (default prefix `/usr/local`).

### Build options
Pass these with `-D`, for example `-DENABLE_SANE=OFF`.

| Option | Default | Meaning |
|---|---|---|
| `ENABLE_STANDALONE_GUI` | OFF | Also build `basilisk68kGUI`, the settings window on its own. |
| `ENABLE_JIT_COMPILER` | ON | Build the JIT compiler. |
| `ENABLE_SANE` | ON | Scanner support, if SANE is installed. |
| `ENABLE_WERROR` | OFF | Stop the build on any compiler warning. |
| `ADDRESSING` | fastest | `fastest`, `direct` or `banks`. The JIT needs direct addressing, so `banks` turns it off. |

If you change compilers, delete the build directory first so CMake does not reuse the old one.

## 3. First start

1. Put your ROM file next to the executable, or in the directory you start it from, and name it `ROM`. Otherwise choose it in the settings window (System tab).
2. Run `build/release/basilisk68k`. The settings window opens.
3. On the **Volumes** tab, click **Add...** and pick your boot disk image. To make a new blank disk, click **Create...**. To start from an install floppy or CD instead, add it, tick **Floppy** or **CD-ROM**, and tick its **Boot** box.
4. Click **Start** (or press Ctrl+S).

If the ROM is missing, the emulator asks you to find one instead of starting.

## 4. The settings window

The window has six tabs and **Start** and **Quit** buttons.

| Tab | What it holds |
|---|---|
| **Volumes** | Hard disk, floppy and CD-ROM images and drives, and shared folders. |
| **Audio/Video** | Screen size and colour depth, renderer (OpenGL, Software or Vulkan), scaling, number of monitors, sound and startup chime. |
| **Input** | Keyboard, mouse wheel and gamepad settings, including **Remap Controller...**. |
| **Ports** | Serial ports, Ethernet, scanner, printing and the gdb server port. |
| **System** | Mac model, RAM size, CPU speed limit and the ROM file. |
| **JIT** | JIT compiler options. |

Settings are stored in your settings file (see [Settings files](#8-settings-files)).

### Choosing a model and RAM
- **Mac IICI** (68030) or **Quadra 650** (68040). The correct CPU is selected for the model.
- **Mac OS RAM size** offers 16 to 512 MB, and you can type other sizes from 4 to 1024 MB. The default is 8 MB.

### Disks
- **Add...** attaches images or devices, and **Add Folder...** shares folders. In either, Ctrl+click or Shift+click picks several at once. **Remove** detaches the selected one.
- **Create...** makes a new image. Name it, then give a size in MB, or pick **1.44MB**, **800KB** or **400KB** for a formatted floppy image.
- Untick **On** to unplug a disk, floppy, CD-ROM or shared folder without removing it from the list: the Mac does not see it until you tick it again (pref `volumeoff`). An unplugged volume cannot be the startup disk.
- Tick **Boot** next to the disk, floppy or CD-ROM the Mac should start up from; only one can be ticked, and it wins over everything else. With none ticked, the Mac starts from the topmost hard disk, and never by itself from a floppy or CD-ROM: to install Mac OS from floppies or a CD, tick its Boot box, or a Mac with a blank hard disk shows a flashing question mark.
- Tick **Floppy** to present a volume as a floppy disk, or **CD-ROM** for a CD image. See the readme sections on [floppy disks](../readme.md#floppy-disks) and [CD-ROM](../readme.md#cd-rom).
- A new `.hdv` image can also be used by IIGS-Emu when formatted as HFS.

### Shared folders
**Add Folder...** shares a Linux folder with the Mac, where it appears as a disk named after the folder. Up to 8 can be shared (default `~/MacOS Shared`); the **Type** column shows which volumes are folders. Finder information is kept in a hidden `.macos` folder inside each one. Move or rename files from the Mac, not from Linux, or they lose their Finder info and resource forks. See the readme's [Shared Folders](../readme.md#shared-folders) section.

### CPU speed limit
Off by default, the emulated Mac runs as fast as your PC allows. Turn on the limit on the System tab to lock it to the speed of a real IIci or Quadra 650, which fixes software that misbehaves when too fast. Ctrl+F12 toggles it while the Mac runs (configurable with `speedhotkey`).

## 5. Running the Mac

### Always shut down from the Mac
Use **Special > Shut Down** in the Finder before closing the emulator. System 7 treats a killed emulator like a pulled power cord, which can corrupt the disk image. Do not kill the process while the Mac is running.

### Fullscreen and screenshots
- **Ctrl+Return** toggles fullscreen.
- **Ctrl+F9** saves a PNG screenshot in `~/basilisk-screenshots`.

### Multiple monitors
Set **Monitors** to 2 or 3 on the Audio/Video tab. Each extra screen opens in its own window. Arrange them to match in the Mac's Monitors control panel. Not available in `banks` builds. Details are in the readme's [Multiple Monitors](../readme.md#multiple-monitors) section.

### Networking
On the Ports tab, set **Ethernet interface** to `slirp` for built-in networking with internet access and no privileges needed. Use a `tapN` device for bridging to your LAN. See the readme's [Ethernet](../readme.md#ethernet) section and [bridging.md](bridging.md).

### Other hardware
- Serial ports and a virtual modem: [serial.md](serial.md), [virtual_modem.md](virtual_modem.md).
- CD-ROM drives and audio: [cdrom.md](cdrom.md).
- Scanner and printing: the readme's Scanner and Serial Ports sections.

## 6. Keyboard, mouse and gamepads

| Action | Key |
|---|---|
| Start the Mac (settings window) | Ctrl+S |
| Quit (settings window) | Ctrl+Q |
| Toggle fullscreen | Ctrl+Return |
| Screenshot | Ctrl+F9 |
| Toggle CPU speed limit | Ctrl+F12 (default) |
| Grab the mouse | Left click |
| Release the mouse | Middle click |
| Control-click | Right click |

Modifier keys: Ctrl is Control, Alt is Option and Super is Command. The `swap_opt_cmd` pref (on by default) swaps Option and Command; check the Input tab if the keys are not where you expect.

The **Never grab the mouse** option makes the pointer move freely, and is forced on when you use more than one monitor.

Gamepads are configured on the Input tab. **Remap Controller...** assigns each control to a Mac key, the Mac mouse button or a Control-click, and a stick or D-pad can move the pointer. See the readme's [Gamepads](../readme.md#gamepads) section.

## 7. Command line

```
basilisk68k [OPTION...]
```

| Option | Meaning |
|---|---|
| `--help` | List all options with their built-in defaults. |
| `--config FILE` | Read and write settings from FILE. |
| `--gui`, `--settings` | Show the settings window. |
| `--nogui` | Skip the settings window and start the Mac straight away. |
| `--rominfo` | Print information about the ROM. |
| `--break OFFSET` | Set a ROM breakpoint at a hexadecimal ROM offset. |
| `--<pref> VALUE` | Set any preference for this run, for example `--modelid 30`. |

Run `basilisk68k --help` for the full list of preferences.

## 8. Settings files

The settings are looked up in this order:

1. `<vmdir>/prefs`, if a VM directory is given.
2. The file given with `--config`.
3. `~/.basilisk68k_prefs`, if it exists.
4. `$XDG_CONFIG_HOME/basilisk68k/prefs`, or `~/.config/basilisk68k/prefs` if `XDG_CONFIG_HOME` is not set. A new file is created here if none exists.

The Mac's parameter RAM is stored beside it as `xpram`. Settings from older Basilisk II versions are copied the first time they are needed. Finder information saved by versions before 3.0 in `.finf` and `.rsrc` folders is not read.

## 9. Troubleshooting

| Problem | What to do |
|---|---|
| Build fails with `expected declaration specifiers or '...' before '['` | Your GCC is too old for C23 attributes. Use GCC 14 or newer. |
| Build fails with ``unknown pseudo-op: `.base64` `` | Your binutils is older than your GCC. Upgrade binutils, or use an older GCC. |
| CMake cannot find SDL3 | Install SDL3 development files, or set `PKG_CONFIG_PATH` to where `sdl3.pc` lives. |
| The emulator asks for a ROM | Name your ROM `ROM` and place it beside the executable, or browse to it on the System tab. |
| Quadra 650 will not boot | It needs System 7.5 or newer. |
| The chosen renderer does not work | The emulator prints a warning and uses another one. |
| A file in a shared folder shows as 2 GiB and will not open | MacOS cannot handle files that big. |
| Disk image damaged after a crash | The Mac was not shut down from the menu. Always use **Special > Shut Down**. |
| Serial port or CD drive will not open | Add yourself to the `dialout` or `cdrom` group, as the emulator tells you. |
| Bridged Mac has no network under Docker | Docker's firewall blocks bridges. See the readme's [Ethernet](../readme.md#ethernet) section for the fix. |
| Mac runs too fast and software misbehaves | Turn on the CPU speed limit. |
| Need a backtrace | Build with `./build_debug` and run under gdb, or use the built-in gdb server ([gdb_userguide.md](gdb_userguide.md)). |

## 10. More documentation

- [readme.md](../readme.md): feature overview and reference.
- [bridging.md](bridging.md): putting the Mac on your network.
- [cdrom.md](cdrom.md): CD images and drives.
- [serial.md](serial.md): serial ports.
- [virtual_modem.md](virtual_modem.md): terminal programs, telnet BBSes and ZMODEM.
- [gdb_userguide.md](gdb_userguide.md): debugging Mac code.
- [credits.md](credits.md): everyone who contributed to Basilisk II and Basilisk68k.

Basilisk68k is licensed under GPL2. Keep `credits.md` with any fork.
