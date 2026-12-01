# Basilisk68k - Emulator of 68k-era MacOS

## Features
- Native Linux Codebase, 64bit codebase, all old platforms/architectures cleanly sunsetted.
- SDL3/GTK3 Frontend from the cebix/kanji codebase, SDL1/2/GTK2 cleanly sunsetted.
- Uses SDL3 Audio, OSS/ESD cleanly sunsetted.
- Uses libslirp with original slirp sunsetted, libslirp is vendored in the codebase just as slirp was.
- Several old-world bugs fixed in codebase.

## Yet to be implemented features
- Port to cmake
- Update UAE 68k vendor code to 2026 standards
- Vendor a custom, cut-down version of GTK3 library so config GUI works even on systems with no GTK3
- MMU support for AU/X

## Build Requirements
- TBA

## Build Instructions
- Navigate to src/Unix folder and run ./autogen.sh, then make -j(number of cpu cores)