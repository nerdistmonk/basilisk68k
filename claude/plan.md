# basilisk68k plan

This file lists open items only. Finished work is in `completed.md`. Things left out by user decision are in 'unimplemented.md'.
Basilisk68k (68k) is the only emulator in this repo. It is Linux x86_64 only, built with GCC and CMake, and uses SDL3 and Dear ImGui (vendored in `src/imgui`).

## Status

- Version 3.2.5 is released: tag `v3.2.5` at `ec55b108`, the Latest GitHub release (2026-12-28). It adds the desktop database for shared folders (`0e951a80`) among other changes. The one other GitHub release is `v3.05` (`736223a6`, 2026-12-20). Earlier tags: `v3.0` (`82c2a236`), `v2.8` (`e2dc595c`), `v2.6` (`d88a38f5`), `v2.4` (`efd71093`), `v2.2` (`5f30c44e`) and `v2.0` (`7fcf9488`).
- The last code change since the release initialises `count` in the CPU generators (`4de54d09`).
- Supported machines: the IIci ROM as `modelid 5` (68030 with FPU) and the Quadra 650 ROM as `modelid 30` (68040; Gestalt machine type 36, a Quadra 650). The settings window calls them "Mac IICI (System 7.0+)" and "Quadra 650 (System 7.5+)". Settings with `modelid 14` (the Quadra 900's ID, used for the Quadra 650 until 2026-12-08) are read as 30.

## Resume

**File Sharing failed to turn on in 3.2.5: stopgap fix in the code, not released.** Confirmed 2026-12-30.

- Cause: the shared folder reports `kHasDesktopMgr` (from `0e951a80`), so Mac OS File Sharing tries to share it and fails ("File sharing could not be enabled"). Without that flag it silently leaves the folder out, as in `v3.05`.
- Stopgap: `fs_get_vol_parms` (`src/core/extfs.cpp`) omits the flag only when `CurApName` is "File Sharing Extension". The Finder and other programs still get it, which keeps the large-copy crash fix.
- System 7.1 ignores the flag (`v3.05` fails there too), so `fs_get_vol_info` also reports no drive (`ioVDrvInfo`, `ioVDRefNum` = 0) to File Sharing, which then skips the folder. Keep both changes.
- Limits: matched by name, so English systems only. The flag change alone was confirmed by the user on 7.5.3 and 8.1 (7.6.1 here), and large copies no longer crash. With both changes: File Sharing starts on 7.1 and 7.6.1, and a 95 MiB copy to the shared folder on 7.6.1 did not crash. 7.5.3 and 8.1 not retested.
- libslirp undefined behaviour (misaligned queue access, null pointer offset) fixed 2026-12-30: the network tests run clean under ASan/UBSan. Debug builds are warning-free outside `src/imgui` too.
- Warnings fixed 2026-12-30 (`894d9b53`): GCC 16 with `CLAUDE.md`'s flags plus `-fanalyzer-assume-nothrow` (nothing throws; without it the analyzer reports false leaks) is clean outside `src/imgui`. ImGui's warnings are left alone (user), and the analyzer runs out of memory on `imgui.cpp` and `imgui_draw.cpp`. Networking then tested: 14 traffic types through `slirp_glue` under ASan/UBSan, old and new alike, and AppleBridge from a 7.6.1 guest.

## Open decisions/Planned Work

- On `dev`: make shared folders really shareable through File Sharing.
  - Fixed: File Sharing deleted its `AppleShare PDS` because the MacOS B-tree Manager lengthens it by writing the FCB directly and `fs_close` dropped that length. With the fix and both workarounds off, File Sharing starts on 7.6.1 and leaves a 96 KiB PDS in the shared folder.
  - Still failing: choosing Sharing on the shared folder gives "not all volumes are available for file sharing". Also fails with `ioVFSID` = 0 and `kHasExtFSVol` cleared. Unproven guess: File Sharing's access control only works on real HFS.
  - The workarounds are still in the code. Not tested with the fix: 7.1, reboot with File Sharing on, large copies, another Mac connecting.
- Left from serial: parity on a real wire is unverified (see `completed.md`, Serial port rework).
- Add vendored HFS Utils to allow for repair/clean of images from the config gui?
- Vendor AppleBridge and wire it into the emulator for enhanced debug work?

## Observed, not investigated

- FPU against fs-uae, op by op (2026-12-08, `claude/cputest/sanediff`, `fpulog.patch` and `replay`): of 339,457 FPU operations the IIci ROM's SANE ran in the SANE test and 172,731 the Quadra 650's, every result matches fs-uae's SoftFloat except the known odd-denormal limit (`unimplemented.md`). Left: FCMP's condition codes for special operands (fs-uae: an infinity against a finite number gives N or nothing, not I; -0 against -0 gives N and Z; a NaN is unsigned on the 68882), and FREM with a zero result from an infinite divisor or an exact zero remainder (fs-uae raises UNFL, which looks like a side effect of its SoftFloat). Branches and SANE's own answers are the same either way. Not changed.
- Gestalt `'sndf'` (sound attributes) is undefined (-5551) on the IIci and the Quadra 650, `modelid` 5, 14 and 30 (`beeptest`, 2026-12-08). Real Macs with System 7 define it; programs that check it for stereo or 16-bit output may think the Mac has neither. Probably because the emulator replaces the ROM's sound driver. Not looked into.

## Repo notes

- The toolchain consisting of GCC 16/AppleBridge can be found in 'nerdistmonk/MonkDevKit', reference materials and other copyrighted items must be acquired from the User.
- fs-uae's source code from MonkDevKit is the only reference for CPU and FPU behaviour. Don't use other emulators' code or manuals over it.
- `origin` is `nerdistmonk/basilisk68k`. The `upstream` remote is `kanjitalk755/macemu`. basilisk68k is a separate project: upstream code is never merged in wholesale. Upstream was reviewed commit by commit up to `86d7d47c` (2026-12-25, tip `10878270`) and recorded with `git merge -s ours`, which changes no files. Taken, by hand: `MOVES` (`a9bd6cc1`), the serial KillIO case (`0d5cd715`), the renderer fallback (`052ed9c0`) and file size clamping (`6ee81015`); see `completed.md`. Next time, review only `upstream/master` commits that are not in `master`.
- Use `git log --all` without a path filter. Path-filtered logs miss the history from before the flatten (`f53a9e6a`).
- `src/imgui/` is vendored Dear ImGui v1.93.1, unmodified apart from the added `imconfig.h` and `LICENSE`. Do not edit it. Replace it by re-vendoring a release.
- `src/imgui` and `src/libslirp` are upgradable vendored code: they get the warning checks only and are otherwise left as is. `src/uae_cpu` is no longer vendored and counts as part of the emulator (user, 2026-12-29).
- The standalone GUI sources are compiled with `STANDALONE_GUI` for `basilisk68kGUI` (`BII_GUI_SOURCES` in `src/Unix/CMakeLists.txt`).
- `docs/` holds the user guides (`bridging.md`, `gdb_userguide.md`) and `credits.md`. `build_release` and `build_debug` copy `docs/credits.md` beside the binary, where the About box's "See 'credits.md'" points.
