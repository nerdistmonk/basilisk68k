# basilisk68k plan

This file lists open items only. Finished work is in `completed.md`. Things left out by user decision are in 'unimplemented.md'.
Basilisk68k (68k) is the only emulator in this repo. It is Linux x86_64 only, built with GCC and CMake, and uses SDL3 and Dear ImGui (vendored in `src/imgui`).

## Status

- Version 3.3 is released: tag `v3.3` at `65590090`, the Latest GitHub release (2026-12-30). It fixes File Sharing not turning on and adds the sound input source setting (see `completed.md`). Earlier releases: `v3.2.5` (`ec55b108`, 2026-12-28) and `v3.05` (`736223a6`, 2026-12-20). Earlier tags: `v3.0` (`82c2a236`), `v2.8` (`e2dc595c`), `v2.6` (`d88a38f5`), `v2.4` (`efd71093`), `v2.2` (`5f30c44e`) and `v2.0` (`7fcf9488`).
- Supported machines: the IIci ROM as `modelid 5` (68030 with FPU) and the Quadra 650 ROM as `modelid 30` (68040; Gestalt machine type 36, a Quadra 650). The settings window calls them "Mac IICI (System 7.0+)" and "Quadra 650 (System 7.5+)". Settings with `modelid 14` (the Quadra 900's ID, used for the Quadra 650 until 2026-12-08) are read as 30.

## Resume

Nothing in progress.

## Open decisions/Planned Work

- Floppy write-protect switch (user, 2027-01-01).
  - Already works, but only by hand: a `floppy` settings line starting with `*`, or an image file that is read-only on Linux. Checked on the IIci with a blank 1.4 MB HFS floppy: both mount as hardware-locked (`ioVAtrb` 0x0080), creating a file gives -44 (`wPrErr`) and the image stays unchanged; unprotected, the file is created.
  - Planned: a "Locked" checkbox for floppies in the settings window, using the `*` mark, applied at startup. Check what the window does now with a hand-written `*` floppy line, and that the Finder shows the lock.
  - Not planned yet: flipping it while the Mac is running, which needs the disk ejected first.
- Parked: make shared folders really shareable through File Sharing.
  - State: File Sharing starts and keeps its `AppleShare PDS` in the shared folder. On 7.6.1, choosing Sharing on a shared folder gives "not all volumes are available for file sharing". The same with `ioVFSID` = 0 and `kHasExtFSVol` cleared for all programs.
  - Not tried: `vcbFSID` in the VCB still held `MY_FSID` in that test. ExtFS answers `PBHGetVolParms` itself and never sets `bHasPersonalAccessPrivileges` or `bAccessCntl`, and does not implement the access calls (`PBHGetDirAccess`, `PBHSetDirAccess`).
  - Unproven guess: File Sharing's access control only works on real HFS, which would make this a large job.
  - References: Inside Macintosh: Files (Shared Environments) and Technical Note 301; neither says what File Sharing requires of a volume.
  - Not tested: Sharing on a shared folder on 7.1, another Mac connecting.

## Observed, not investigated

- FPU against fs-uae, op by op (2026-12-08, `claude/cputest/sanediff`, `fpulog.patch` and `replay`): of 339,457 FPU operations the IIci ROM's SANE ran in the SANE test and 172,731 the Quadra 650's, every result matches fs-uae's SoftFloat except the known odd-denormal limit (`unimplemented.md`). Left: FCMP's condition codes for special operands (fs-uae: an infinity against a finite number gives N or nothing, not I; -0 against -0 gives N and Z; a NaN is unsigned on the 68882), and FREM with a zero result from an infinite divisor or an exact zero remainder (fs-uae raises UNFL, which looks like a side effect of its SoftFloat). Branches and SANE's own answers are the same either way. Not changed.
- Gestalt `'sndf'` (sound attributes) is undefined (-5551) on the IIci and the Quadra 650, `modelid` 5, 14 and 30 (`beeptest`, 2026-12-08). Real Macs with System 7 define it; programs that check it for stereo or 16-bit output may think the Mac has neither. Probably because the emulator replaces the ROM's sound driver. Not looked into.

## Repo notes

- The Debian 12/Ubuntu 22.04 package (`release-debian12-ubuntu2204-64.tar.xz`) is built without Docker in an Ubuntu 22.04 root made with `debootstrap --variant=buildd --components=main,universe jammy`, then `jammy-updates` and `jammy-security` added and `dist-upgrade` run (GCC 11.4), and used through `chroot`.
  - Dev packages: ALSA, PulseAudio, PipeWire, JACK, X11 (Xext, Xrandr, Xcursor, Xfixes, Xi, Xss, Xtst), Wayland, wayland-protocols, xkbcommon, libdecor, DRM, GBM, GL, GLES, EGL, D-Bus, udev, libusb, Vulkan and SANE, plus `build-essential`, `cmake` and `pkg-config`.
  - SDL 3.4.22: `-DCMAKE_BUILD_TYPE=Release -DSDL_SHARED=OFF -DSDL_STATIC=ON -DSDL_TEST_LIBRARY=OFF -DCMAKE_INSTALL_PREFIX=/opt/sdl3`.
  - Emulator: `PKG_CONFIG_PATH=/opt/sdl3/lib/pkgconfig LDFLAGS="-static-libstdc++ -static-libgcc" ./build_release`, then `strip`.
  - Archive folder `basilisk68k-<version>-linux-x86_64`: the binary, `gamecontrollerdb.txt`, `COPYING`, `credits.md`, `readme.md` and SDL's `LICENSE.txt` as `SDL3-LICENSE.txt`.
  - GCC 11 gives 5 warnings in `src/libslirp` (two `-Waddress-of-packed-member`, three unknown `#pragma GCC diagnostic` options).
- The toolchain consisting of GCC 16/AppleBridge can be found in 'nerdistmonk/MonkDevKit', reference materials and other copyrighted items must be acquired from the User.
- fs-uae's source code from MonkDevKit is the only reference for CPU and FPU behaviour. Don't use other emulators' code or manuals over it.
- `origin` is `nerdistmonk/basilisk68k`. The `upstream` remote is `kanjitalk755/macemu`. basilisk68k is a separate project: upstream code is never merged in wholesale. Upstream was reviewed commit by commit up to `86d7d47c` (2026-12-25, tip `10878270`) and recorded with `git merge -s ours`, which changes no files. Taken, by hand: `MOVES` (`a9bd6cc1`), the serial KillIO case (`0d5cd715`), the renderer fallback (`052ed9c0`) and file size clamping (`6ee81015`); see `completed.md`. Next time, review only `upstream/master` commits that are not in `master`.
- Use `git log --all` without a path filter. Path-filtered logs miss the history from before the flatten (`f53a9e6a`).
- `src/imgui/` is vendored Dear ImGui v1.93.1, unmodified apart from the added `imconfig.h` and `LICENSE`. Do not edit it. Replace it by re-vendoring a release.
- `src/imgui` and `src/libslirp` are upgradable vendored code: they get the warning checks only and are otherwise left as is. `src/uae_cpu` is no longer vendored and counts as part of the emulator (user, 2026-12-29).
- The standalone GUI sources are compiled with `STANDALONE_GUI` for `basilisk68kGUI` (`BII_GUI_SOURCES` in `src/Unix/CMakeLists.txt`).
- `docs/` holds the user guides (`bridging.md`, `gdb_userguide.md`) and `credits.md`. `build_release` and `build_debug` copy `docs/credits.md` beside the binary, where the About box's "See 'credits.md'" points.
