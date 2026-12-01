# Basilisk68k - Emulator of 68k-era MacOS

## Features
- Native Linux Codebase, 64bit codebase, all old platforms/architectures cleanly sunsetted.
- SDL3 frontend with a Dear ImGui settings window (vendored in src/imgui), SDL1/2 and GTK cleanly sunsetted.
- Uses SDL3 Audio, OSS/ESD cleanly sunsetted.
- Uses libslirp with original slirp sunsetted, libslirp is vendored in the codebase just as slirp was.
- Several old-world bugs fixed in codebase.

## Yet to be implemented features
- Port to cmake
- Update UAE 68k vendor code to 2026 standards
- MMU support for AU/X

## Build Requirements
- TBA

## Build Instructions
- Navigate to src/Unix folder and run ./autogen.sh, then make -j(number of cpu cores)