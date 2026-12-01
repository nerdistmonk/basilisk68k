# Basilisk68k - Emulator of 68k-era MacOS

## Features
- Native Linux Codebase, 64bit codebase, all old platforms/architectures cleanly sunsetted.
- SDL3 frontend with a Dear ImGui settings window (vendored in src/imgui), SDL1/2 and GTK cleanly sunsetted.
- Uses SDL3 Audio, OSS/ESD cleanly sunsetted.
- Uses libslirp with original slirp sunsetted, libslirp is vendored in the codebase just as slirp was.
- Several old-world bugs fixed in codebase.
- Modern build system, ported fully to cmake.
- Support for mapping gamepads to the MacOS keyboard layout.

## Yet to be implemented features
- Update UAE 68k vendor code to 2026 standards
- MMU support for AU/X

## Build Requirements
- GNU/Linux x86-64
- GCC (tested with 14.2 and 16.2)
- CMake 3.16 or newer
- SDL3 3.0 or newer, found through pkg-config. Set `PKG_CONFIG_PATH` if SDL3 is installed outside the default paths.

## Build Instructions
- `./build_release` does a clean Release build in `build/release/`, with the emulator at `build/release/basilisk68k`.
- `./build_debug` does a clean unoptimised debug build (`-O0 -g`) in `build/debug/`, with the emulator at `build/debug/basilisk68k`.
- From the repository root, run `cmake -S src/Unix -B build` and then `cmake --build build -j$(nproc)`. The emulator is `build/basilisk68k`.
- Options are set with `-D`, for example `-DENABLE_STANDALONE_GUI=ON`:
  - `ENABLE_STANDALONE_GUI` (OFF): also build `basilisk68kGUI`, the settings window on its own.
  - `ENABLE_JIT_COMPILER` (ON), `ENABLE_VOSF` (OFF), `WITH_BINCUE` (OFF).
  - `FPE` (auto): `auto`, `ieee` or `uae`. The JIT always uses `ieee`.
  - `ADDRESSING` (fastest): `fastest`, `real`, `direct` or `banks`. The JIT needs direct addressing.
- Install with `cmake --install build`. The default prefix is `/usr/local`.
