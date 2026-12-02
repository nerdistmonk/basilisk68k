# Basilisk68k - Emulator of 68k-era MacOS
### AI Team Member Notice: 
- Claude is my coding partner on all of my projects, use my projects or don't, that's up to you, just know this project would not of been done without Claude's help and given basiliskII's codebase is 30 years old, it's safe to say no one was going to do it otherwise. I do care immensely about the quality of my work, and a great deal of effort is put into Q/A, which is precisely why sheepshaver is not bundled in as part of this modernization effort.

## Features
- Native Linux Codebase, 64bit codebase, all old platforms/architectures cleanly sunsetted.
- SDL3 powered with imgui for the config window (vendored in src/imgui), SDL1/2 and GTK cleanly sunsetted.
- Uses SDL3 Audio, OSS/ESD cleanly sunsetted.
- Uses libslirp with original slirp sunsetted, libslirp is vendored in the codebase just as slirp was.
- Several old-world bugs fixed in codebase.
- Modern build system, ported fully to cmake.
- Support for mapping gamepads to the MacOS keyboard layout.
- Renderer chosen in the Audio/Video pane: OpenGL (default), Software or Vulkan. A change applies on the next launch.
- Focused on supporting the IICI and Quadra 900 specifically, with the correct CPU auto selected for which machine you choose. (Both systems work in 7.6.1)
- Optional CPU speed limit (System pane) that runs the Mac at the speed of a real 68020, 68030 or 68040 at the clock speeds those Macs shipped with, for software that misbehaves on an unrealistically fast CPU (e.g. Full Tilt! Pinball running in slow motion). A hotkey (Ctrl+F12 by default, configurable) toggles it while the Mac runs, and the window title shows when it is on. Prefs: `cpulimit`, `cpuspeed` (MHz), `speedhotkey`.

## Yet to be implemented features
- Update UAE 68k vendor code to 2026 standards, this one is akin to the Cubs winning a world series, it's a stretch goal/miracle given the UAE code in Basilisk68k dates from 1996, it'll be a massive undertaking to accomplish.
- MMU support for AU/X, this is mostly tied to updating UAE vendor code as the newest FS-UAE has a working MMU.

## Never to be implemented
- System 6 support, I feel minivmac covers this better than I could, and I do not have the resources to conduct proper quality assurance on such fragile code. You can find a 'system6' branch on this repo that did get Basilisk68k to the point where it can boot System 6.0.8 (assuming you have a Mac SE to get a rom copy from), however I can tell you right off the bat it will have no sound, no networking, no color, no shared folder support just for starters, it's a lot of the same things that haunted attempts at System 6 support over 20 years ago in early builds of Basilisk II that tried to do it before dropping the support altogether.
- PowerPC Support (and sheepshaver in general), I have no interest in PowerPC personally, and as such, no inspiration to work on the sheepshaver codebase, ideally, it would be beneficial to strip it down, clean it up, then merge it into Basilisk68k since both products share so much code DNA between them.

## Build Requirements
- GNU/Linux x86-64
- GCC (tested with 14.2 and 16.2)
- CMake 3.16 or newer
- SDL3 3.0 or newer, found through pkg-config. Set `PKG_CONFIG_PATH` if SDL3 is installed outside the default paths.

## Build Instructions
- `./build_release` does a clean optimised Release build in `build/release/`, with the emulator at `build/release/basilisk68k`. The Release binary has no debug info, so use `build_debug` for gdb backtraces.
- `./build_debug` does a clean unoptimised debug build (`-O0 -g`) in `build/debug/`, with the emulator at `build/debug/basilisk68k`.
- From the repository root, run `cmake -S src/Unix -B build` and then `cmake --build build -j$(nproc)`. The emulator is `build/basilisk68k`.
- Options are set with `-D`, for example `-DENABLE_STANDALONE_GUI=ON`:
  - `ENABLE_STANDALONE_GUI` (OFF): also build `basilisk68kGUI`, the settings window on its own.
  - `ENABLE_JIT_COMPILER` (ON), `ENABLE_VOSF` (OFF), `WITH_BINCUE` (OFF).
  - `ENABLE_WERROR` (OFF): stop the build on any compiler warning. The project's own code builds with `-Wall -Wextra` and no warnings; the bundled libslirp keeps its upstream settings and is not affected.
  - `FPE` (auto): `auto`, `ieee` or `uae`. The JIT always uses `ieee`.
  - `ADDRESSING` (fastest): `fastest`, `real`, `direct` or `banks`. The JIT needs direct addressing, so `banks` turns it off.
- Install with `cmake --install build`. The default prefix is `/usr/local`.

## Gamepads
- In the Input tab, **Remap Controller** assigns each button, D-pad direction, stick direction and trigger to a Mac key. Bindings are saved per controller, and a change takes effect the next time the emulator starts.
- A controller with no saved bindings uses the default layout: the D-pad sends the arrow keys, and A, B, X and Y send Space, Return, Z and X.
- A stick or trigger holds its key while it is pushed past half its travel.
- Controllers are read through SDL's controller database, `gamecontrollerdb.txt`. It is looked up in this order: the **Controller database** path in the Input tab, `$XDG_CONFIG_HOME/basilisk68k/`, the executable's directory, then the installed data directory. The build copies it beside the executables.

## Licensing and Credit
- Licensed under GPL2, some vendor code uses a compatible BSD license.
- Basilisk68k is designed by R.Shaklfrd and developed alongside Claude Haiku, I only ask that our credits be maintained alongside all of the prior credits in the credits.md file, as Basilisk68k is derived from BasiliskII, which has a 30 year development history, I tried to capture the names of every person who ever contributed to it's codebase into credits.md, forgive me if I missed anyone. (This includes contributors from the 1990's, from the original git, from the cebix branch and from the kanji branch that is currently the most popular variant of BII)
