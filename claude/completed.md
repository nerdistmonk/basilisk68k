# basilisk68k completed work

Finished work, moved out of `plan.md`. Open items stay in `plan.md`. Commit hashes are on `origin/master`. Line numbers are as of the commit named in each entry, so they may not match the current HEAD. Entries that mention `gcc:16.2.0` containers are historical, since Docker is no longer used.

## Steps

| # | Step | Result | Commit |
|---|---|---|---|
| 1 | Drop non-Linux platforms | Done | `25aca163` |
| 2 | Merge SheepShaver into BasiliskII | Dropped. The user cancelled it. | See Step 2 notes |
| 3 | Port BasiliskII to CMake, GCC only | Done. Autotools is removed. See the CMake port section. | `9f9c3303` |
| 4 | Direct addressing as the SheepShaver default | Moot. `85901388` touched only SheepShaver, which `7f5b16f5` removed. | |
| 5 | GTK3 config parity with GTK2 | Done. The user accepted parity. No parity tests exist. The SCSI tab is merged into Ports, by the user's choice. See the User report in the Verification log. | |
| 6 | Finish the SDL3 backend | Done, by the user's decision (`--enable-vosf` and Wayland tests). Keyboard, fullscreen and audio were confirmed on the user's machine, and so was click-to-grab for `02bc9299`. On sway, that grab's relative motion made the guest cursor jump, and `6748389b` did not fix it. `6c460448` replaces relative mode with pointer confinement, which the user confirmed on sway. The VOSF build boots System 7 under Xvfb with no fallback message. | `02bc9299`, `6748389b`, `6c460448` |
| 7 | Remove GTK2 and SDL2 code | Done, at the user's direction. It went ahead before steps 5 and 6. | `7f5b16f5` |
| 8 | Port the config GUI from GTK3 to SDL3, then remove GTK3 | Done. The settings window is Dear ImGui v1.93.1 on SDL3, and GTK3 is removed. | `de9b164c` (port), `5cb62c6a` (GTK removal) |

### Step 2 notes

The user cancelled the SheepShaver merge. Old design notes are in `git show f4f9b083:plan.md`. The uncommitted PPC work is archived in the session folder (`files/step2-archive/`), not in the repo.

Kept from step 2, in `909e4c44`:
- Interrupt flags use GCC `__atomic` builtins instead of the `intflag_lock` mutex. `TakeInterruptFlag` is one atomic fetch-and. `intlev()` and `SPCFLAGS_TEST` use atomic loads.
- `tick_inhibit` is an atomic bool.

Earlier notes report ThreadSanitizer runs with no races on these, and a 68040 config with sound on (PipeWire). Those runs were not repeated.

## Shared folder desktop database (2026-12-28, `0e951a80`)

Copying many files into a shared folder crashed the Mac (bombs, illegal instructions, freezes), reported against 3.2 and present in 2.6. Cause: without the Desktop Manager the Finder keeps icons in the volume's `Desktop` resource file. A captured crash showed its resource map at 32,774 bytes with 2,698 resources; past 32 KB the Resource Manager's 16-bit offsets break, and a huge BlockMove shifted the system heap.

Fix: ExtFS reports `bHasDesktopMgr` and answers the `PBDT*` calls (`src/core/extfs.cpp`, `extfs_desktop.cpp`). The database is `<share>/.macos/DesktopDB`; files are kept by host path, as CNIDs change between runs. The FSM routes calls by `ioDTRefNum` through an FCB, as for a file.

Checked: the user saw no more crashes with their workload, and moved graphics to a share and back; 32 forks copied by the Mac matched the originals; icons came back after a restart; `DesktopDB` load and save passed an ASan/UBSan run with 20,000 damaged files (throwaway test).

Not checked: whether files copied to a share before this change get their icons back without rebuilding the desktop; comments and Option-Command rebuild on a shared volume.

## Shared volumes report 1.8 GiB (2026-12-28)

The user could not copy more than 1023.9 MB at once: ExtFS reported 65,535 blocks of 16 KiB. It now reports 58,983 blocks of 32 KiB (`NUM_AL_BLKS`, `AL_BLK_SIZE` in `src/core/extfs.cpp`), all free. Checked: a 1.5 GiB file with StuffIt copied share to share and a 1,915-file graphics folder copied disk to share matched the originals in both forks; a 1.9 GiB copy was refused with "not enough room".

## Ejected floppies come back (2027-01-01, `73e0523c`)

The user: Special > Eject Disk, then double-clicking the grey floppy icon, left the Mac at "Please insert the disk" with no way to insert it. Reproduced first (release, IIci ROM, System 7, 1.44 MB HFS floppy).

Fix (`src/core/sony.cpp`): about 5 s after an eject, the disk goes back in if the Mac still has its volume offline (a VCB with `vcbDrvNum` 0 and `vcbDRefNum` = the drive number). Drag to Trash removes the VCB, so that floppy stays out. An unreadable disk has no VCB, so its Eject button still ejects it. The user approved this over reinserting after every eject. Readme Floppy Disks section.

Checked: `build_errchk` and the ASan/UBSan build, 0 warnings. ASan/UBSan runtime, no reports: the prompt cleared and the floppy opened; a trashed floppy stayed gone; a blank image stayed ejected. Not tried: a real floppy drive, System versions other than the test disk's.

## JIT: `LINK A7` corrupted the stack pointer (2027-01-01, `a18364b1`)

Found while checking a difference from FS-UAE's `cputest`. Compiled `LINK.W`/`LINK.L A7` used register 15 as both the write address and the value, and `writelong_clobber` byte-swapped it in place. Fix (`src/uae_cpu/compiler/gencomp.c`): `writelong`, which swaps a copy.

Checked with a guest app running each form 50 times: before, the JIT gave nonsense stack pointers on the IIci and Quadra 650; after, pushed SP-4 and A7 SP-12 with the JIT off and on, on both. `build_errchk` 0 warnings.

Left as it was at first, on the agent's recommendation: FS-UAE's 68030 pushes the original SP for `LINK A7`, ours pushed SP-4 on both CPUs. Changed later the same day to match (next entry).

## "Linux Shell" in the serial port lists (2027-01-01, `2c24c936`)

The Modem and Printer port lists have a **Linux Shell** entry that fills in the `|command` for the user's login shell (`$SHELL`), started in the home folder as a vt100. A Mac terminal program is still needed (ZTerm 1.0.1 is tested).

Checked: `build_release` and `build_errchk` 0 warnings; in the settings window the entry is listed and choosing it fills the Modem port box. Not run: a shell session from inside the Mac (the user will test).

## Disk First Aid called hard disks "Internal Floppy Drive" (2027-01-01, `6b1f9e8b`)

The drive-icon control call returns an icon followed by a Pascal location string. Ours was empty. Hard disks now say "Hard Disk" and CD-ROMs "CD-ROM" (user's choice); floppy strings are still empty.

Checked in Disk First Aid on the IIci with a hard disk and a test CD image. `build_release` and `build_errchk` 0 warnings.

## `LINK A7` on the 68030 pushes the original SP (2027-01-01, `5c4c9b1b`)

The 68030 now pushes the SP from before the instruction, as FS-UAE does; the 68040 still pushes SP-4 (`src/uae_cpu/gencpu.c`, `compiler/gencomp.c`). A7 afterwards is the same on both. Not checked on real hardware.

Checked: `linktest` on the IIci and Quadra 650, JIT off and on (IIci pushed SP+0, Quadra SP-4, A7 SP-12); FS-UAE `cputest` LINK, 10,848 tests per CPU, 0 different. `build_errchk` 0 warnings.

## `PACK`/`UNPK` on A7 moved it twice as far (2027-01-01, `c790a69b`)

`PACK -(A7),-(Ay)` and `UNPK -(Ax),-(A7)` handled the two-byte side as two byte steps, each 2 on A7, so A7 moved 4 and other bytes were used. Unchanged since the 1999 import. Now one step of 2 and a word access (`src/uae_cpu/gencpu.c`), as in FS-UAE; other registers behave as before. The JIT runs both through the interpreter. The user: "match fs-uae if that's the best option". Not checked on real hardware.

Checked: guest app on the IIci and Quadra 650, A7 moved -4 before and -2 after; FS-UAE `cputest` PACK and UNPK, 146,624 tests on the 68030 and on the 68040, 0 different. `build_errchk` 0 warnings.

## `MOVES` of a register through itself (2027-01-01, `78051d87`)

`MOVES An,(An)+` and `MOVES An,-(An)` stored the old An. The 68020-68040 store the stepped value, as FS-UAE does (`src/uae_cpu/gencpu.c`). The JIT runs MOVES through the interpreter. Not checked on real hardware or against Motorola's manual here.

Checked: guest app on the IIci and Quadra 650, byte offset 0 before and +4, -4, +2, -2 after (.L and .W); FS-UAE `cputest` MOVES, 120,600 tests on the 68030 and on the 68040, 0 different. `build_errchk` 0 warnings.

## A bad `RTE` removed the frame it rejected (2027-01-01, `2352c741`)

On a format error RTE had already popped SR, PC and the format word (code from the 1999 import). The frame now stays on the stack, and the 68030 stacks its SR without the trace bits, both as in FS-UAE (`src/uae_cpu/gencpu.c`). The JIT runs RTE through the interpreter. Not checked on real hardware or against Motorola's manual here.

Checked: guest app on the IIci and Quadra 650, error frame at SP+0 before and SP-8 after; trace bits with T0 set now 0 on the IIci, still 0x4000 on the Quadra. FS-UAE `cputest` RTE, 27,648 tests per CPU: 5 differ on each, all with A7 on the master stack, apparently the tester's handling of M. `build_errchk` 0 warnings.

## Rejected 68030 MMU instructions stepped An (2027-01-01, `99027535`)

PMOVE, PTEST and the rest with `(An)+` or `-(An)` are invalid, but An was stepped before they were rejected. It is now left alone, as in FS-UAE (`src/uae_cpu/gencpu.c`). There is still no MMU emulation. Not checked on real hardware.

Checked: guest app on the IIci and Quadra 650, A0 changed by +4 and -4 before, 0 after; FS-UAE `cputest` MMUOP030, 33,472 tests on the 68030 and 64,128 on the 68040, 0 different. `build_errchk` 0 warnings.

## Floppy "Locked" checkbox (2027-01-01, `0165229f`)

The floppy driver already write-protected a floppy whose settings line starts with `*` or whose image file is read-only on Linux, but the settings window had no switch for it. The Volumes tab now has a "Locked" column for floppies that writes the `*`. A read-only file shows ticked and greyed out. Unticking Floppy clears it, as `*` on a `disk` line means CD-ROM (`src/SDL/prefs_editor_imgui.cpp`). Applied at startup only.

Checked on the IIci: a guest app got -44 (`wPrErr`) creating a file on `*` and read-only floppies and left the images unchanged, and created it on an unprotected one; in the window, ticking and unticking then Start saved the `*`, and the Finder showed the padlock. `build_errchk` 0 warnings.

## 68882 on the 68020/68030, and FCMP/FREM flags (2027-01-01, `2df173f3`)

A 68030 Mac now presents a 68882, as the IIci had, not a 68881: Gestalt `'fpu '` 2, and FSAVE writes the 60-byte idle frame, as in FS-UAE (`src/core/main.cpp`, `src/uae_cpu/fpu/fpu_ieee.cpp`). The instructions are the same on both chips in FS-UAE.

FCMP's condition codes for special operands, and UNFL from FREM/FMOD of zero by infinity, now follow FS-UAE (interpreter, and FCMP in `src/uae_cpu/compiler/codegen_x86.cpp`). These were noted in `plan.md`, "Observed, not investigated".

Checked on the IIci and Quadra 650, JIT off and on: 144 operand pairs each for FCMP, FREM and FMOD against FS-UAE's SoftFloat, 0 differ (before, 37 to 59 FCMP and 4 each of the others). `fputest2` to `fputest8` give the same results before and after. `build_errchk` 0 warnings. Not checked on real hardware.

## FPU trap finder and guest tests saved (2027-01-01, `a75ecf76`)

Test tools from earlier sessions are now in the repo: `claude/cputest/traps/` (which Mac software enables FPU traps), guest tests for the `LINK`, `PACK`, `MOVES`, `RTE`, `PMOVE`, floppy lock and FCMP/FREM fixes in `claude/cputest/` (expected results in each `.s` header), and `fcmporacle.cpp` in `claude/tools/fpu-oracle/`. All were run through `run.sh` and matched the recorded fixes. `locktest` needs a fresh floppy each run.

## Commit index (cleanup, newest first)

- `775a58bb`: the About window, startup line and credits say `nerdistmonk (R.Shaklfrd) and Claude`; the slot ROM maker name stays `R.Shaklfrd-Claude` (user's choice).

- `f2df124a`: source headers: `Basilisk68k (C) nerdistmonk (R.Shaklfrd) and Claude` added to files this project created or reworked heavily (about 30% or more of the lines), below the original notices; third-party code left alone.

- `04a31754`: FPU trap instructions (FTRAPcc) raise the error only when their condition is true, taken from the second word as in fs-uae; they trapped every time, which bombs Mac OS ("numeric overflow"); `fputest8`.
- `b51228dd`: RPC: the emulator waits the full 5 s for the standalone settings window (slept 10 µs, not 10 ms); failure-path leaks and wrong fd close fixed.
- `1b61f950`: JIT FPU: compiled ops set the FPSR exception and accrued bytes, FBcc/FScc raise BSUN; `sanediff` SANE differential test kit.
- `522e6456`: the Quadra 650 is `modelid 30` (Gestalt 36) instead of 14 (Quadra 900); saved `modelid 14` read as 30; `beeptest`.
- `67658e58`: bin/cue: cue sheets with one `.bin` per track (Redump rips, and gaps appended to the previous track's file); test kit `split.cue`, `gapsappended.cue`, `mixedtypes.cue`.
- `6393983f`: startup chime at power on and restart: the IIci ROM's ASC boot beep generated, the Quadra 650 ROM's sampled chime read from the ROM; Startup chime option (`startupchime`).
- `dc1bf5cc`: Create dialog: **1.44MB**, **800KB** and **400KB** buttons write an empty, formatted HFS floppy image and add it with Floppy ticked.
- `56105dd4`: 400K disk images (under 800K) go in after start-up, so the ROM never starts up from them; the SIGSEGV skipper decodes ALU and TEST reads (a bad read no longer kills the emulator with `ignoresegv`).
- `1f90d518`: settings window: a dialog closed with its title bar X no longer blocks every later dialog.
- `4a4e3478`: floppy: no phantom `/dev/fd0`/`/dev/fd1` drives, read-only flag no longer uninitialised, Floppy column in the volume list (and the CD-ROM checkbox clickable), Show device files in Add... (goes to `/dev/disk/by-id`).
- `f948a358`: SCSI pass-through removed (user's choice); an empty-bus SCSI Manager stays, and an unknown selector no longer quits; `scsitest`.
- `25aaa298`: CD-ROM: drives added by hand (Add CD Drive...), no automatic `/dev/cdrom`; real-drive audio read digitally through SDL; bin/cue layout and player rewritten and in every build (`WITH_BINCUE` removed); permission hint; `docs/cdrom.md`; fake drive and `cdtest`.
- `3504d21f`: JIT: compiled FBcc/FScc no longer replace the CPU's CCR with the FPU condition (Quadra 650 ROM SANE compares, StyleWriter II error type 4); `fputest7`.
- `f33c6a9b`: serial ports: parity, exact speeds (termios2), `|command` via posix_spawn with a 2 s stop on close, open-failure messages, None as the default, a port list of USB adapters (by-id) and real `ttyS` ports; `docs/serial.md`.
- `caf0f261`: up to three Mac screens, each in its own window (prefs `monitors`, `screen2`, `screen3`, `screen2pos`, `screen3pos`), on X11 and Wayland.
- `f7988399`: the version is now 2.6.
- `ebb8f78a`: the default shared folder is `~/MacOS Shared` instead of `/`.
- `2c47008b`: the Force Quit alert item is closed; MPW repaints over the alert (docs only).
- `508714f2`: readme note on Docker's bridge filtering.
- `9b904a97`: TAP MAC Address pref (`tapmac`); Ports tab labels "SLIRP Forward Address" and "GDB Debug Server Port".
- `82a18d92`: `docs/bridging.md` explains a bridge on a spare card.
- `af906cda`: `jitblacklist` applies every range after a `,`; the FLAGGEN init typo is fixed.
- `0b36facf`: MPW paranoia harness added; the 68881 paranoia review item is closed.
- `192b88ea`: the JIT keeps V when rebuilding Z on the LAHF path.
- `9ab899d2`: the JIT undoes the byte swap when reloading flags on the LAHF path.
- `0e681f80`: tap and bridge details moved from the readme to `docs/bridging.md`.
- `a1eee48d`: tap UI fixes, Ports tab notes and bridge instructions.
- `4b98cf70`: TUN/TAP review findings fixed.
- `a63929f8`: TUN/TAP reworked: `ether tapN` attaches to an existing tap without root, Create tap and Delete tap buttons (through `pkexec`), the network script runs with `posix_spawn`, and `tunconfig` uses `ip` with NAT opt-in.
- `779b6ed8`: the settings window no longer crashes when the SIGCHLD handler cannot be installed; its error message passed a number where text was expected.
- `4a4a4184`: `-Wshadow` is added to the warning flags, and every file builds without warnings with its `DEBUG` switch set to 1.
- `a658b183`: sparse bundle disk images and the vendored tinyxml2 are removed.
- `223b5ca1`: the version is now 2.4.
- `f5f4f94e`: the harmless Sony and Disk driver code 100 warnings are printed in debug builds only.
- `7a6af05e`: the CPU generators run in their own CMake targets, fixing a parallel build race.
- `2c989654`: source folders rearranged into `src/core`, `src/SDL` and `src/Unix`.
- `034b5bf1`: always-true `__linux__` and glibc checks, the type-size choices, the float-format probe, `HAVE_GET_WORD_UNSWAPPED`, the old x87 math copy and unread `config.h` lines are removed.
- `4804f787`: unused timer fallbacks and spinlock helpers are removed.
- `723a5909`: x86-64 is required; the unused FPU register formats and the checks for other processors are removed.
- `ea5c8c91`: VOSF (video on SEGV signals) is removed.
- `9377a721`: code behind preprocessor switches that no build defines is removed.
- `36942753`: prefs mismatches are fixed, and VSync and mouse grab options are added to the settings window.
- `66c6db2b`: old build checks and big-endian host support are removed.
- `f623c78d`: the one `strlcpy` call is now `snprintf`, and the `strlcpy` fallback is removed.
- `e49bbdf7`: source files that no build compiles are removed.
- `4c0abb31`: the old POSIX semaphore fallback is removed.
- `85e9096d`: Kahan's Paranoia floating-point test is added (`claude/cputest/paranoia/`, see `plan.md`): one expected flaw at extended precision and IEEE conformant at double, on the IIci and Quadra 650, JIT off and on.
- `0b59b0be`: host clipboard sharing works again, for text in both directions, on X11 and Wayland through SDL3 (`src/SDL/clip_sdl3.cpp`); `cliptest` and `cliprun.sh` added.
- `20b9019f`: the version is now 2.2 (`version.h`, `src/Unix/CMakeLists.txt`).
- `ce47217f`: the FPU oracle tools and `tree2hfs.py` are added to `claude/tools/`.
- `6435729e`: an exception whose vector holds an odd address raises an address error, as in fs-uae, instead of running at the odd address; an odd bus or address error vector (double fault) prints FATAL and quits; `cputest4` added (18 checks on the 68030, 16 on the 68040).
- `b58b0104`: the settings window's RAM size list stops at 512 MB; the "1024 MB" choice is gone.
- `ce5fb268`: `fputest6` skips its three 68040 checks on a 68030 (it crashed on the IIci); the `plan.md` test baseline is corrected, and the banks build is checked against it.
- `548f5d7a`: 68000/68010 support, Classic ROM support, 24-bit addressing and real addressing are removed; the generated 68020/030/040 code is unchanged, and the banks build compiles and boots again.
- `e7454cb1`: the Quadra 650 menu entry reads "(System 7.5+)" and the start-up line reads "by R.Shaklfrd-Claude".
- `42ea3ff9`: an odd JMP, JSR, RTS, RTD, RTR, RTE, BSR, Bcc or DBcc target raises an address error with a format B (68020/030) or format 2 (68040) frame, as in fs-uae; the JIT hands odd targets to the interpreter instead of crashing the host. `cputest3` has 70 checks.
- `be351028`: T0 traces change-of-flow instructions as in fs-uae (no more opcode guessing); the JIT interprets while T0 or T1 is set.
- `b650fdc8`: a T1 trace stays pending across exceptions 5-7 and 32-47 before the 68040, as in fs-uae.
- `909d3874`: exceptions keep the M bit; only an interrupt taken on the master stack clears it, as in fs-uae. Fixes the corrupted interrupt stack pointer after RTE.
- `471211ae`: MOVEM to -(An) with An in the list stores An minus the operand size on the 68020 and later (interpreter and JIT), as in fs-uae; `cputest3` has 23 checks.
- `9dcb3f8f`: BCHG/BCLR/BSET to a PC-relative operand and static BTST to an immediate are illegal, and BKPT, CALLM and RTM stack the instruction's address, as in fs-uae; `cputest3` added (22 checks).
- `2e610882`: JIT block-info pools are mapped below 4 GB, fixing the rare start-up segfault.
- `03c2a7d6`: an unknown 68040 MMU opcode (e.g. `F520`) stacks the instruction's address in its line F frame, not the address 2 bytes past it.
- `ab201fb7`: CPU control registers, MMU instructions and RTE frame formats match fs-uae: 68030 PMOVE/PTEST/PFLUSH/PLOAD run on placeholder registers, CACR keeps the 68030 bits, CAAR keeps all bits, the 68040 PTEST fills MMUSR and its MMU instructions are privileged, and RTE accepts only each CPU's own formats; `cputest2` added (16 checks on the 68030, 17 on the 68040).
- `9a80759b`: FPU: FMOVE.X and FMOVE.P store an SNaN quiet (interpreter and JIT), and a packed decimal operand that is not exact sets INEX1; packed decimal conversion both ways is ported from fs-uae (`fpu/decimal.cpp`); `fputest6` has 29 checks.
- `5e07ba43`: FPU condition codes: N is set for NaN results with the sign bit set, and writing the FPSR keeps N with NaN and the I bit; `fputest6` added (19 checks).
- `e0c05946`: the JIT rounds FADD, FSUB, FMUL, FDIV and FSQRT once at FPCR single or double precision, so denormal results match fs-uae; `fputest5` has 62 checks.
- `b5dd867a`: the FPU honours the FPCR rounding precision and mode in every op (interpreter and JIT); the JIT leaves the 68040 FSxxx/FDxxx ops to the interpreter.
- `c33e9687`: the interpreter FPU sets the FPSR exception status and accrued flags; fputest4 has 97 checks.
- `e9a2ad1d`: FMOVE to integer saturates, FINT keeps -0, and the basic FPU ops honour the FPCR rounding precision and mode.
- `da7b41e0`: JIT FPU arithmetic follows the 68k NaN rules; e^-inf and 2^+inf fixed.
- `31d71e63`: FPU wrong results from the bug hunt fixed (interpreter and JIT); fputest4 added.
- `e85036a6`: the `-DENABLE_VOSF=ON` build is warning-free again.
- `ef57a53b`: palette changes are applied at the Mac VBL, in the same frame as the pixels drawn for them.
- `06a9a926`: the screen is updated at the Mac VBL, so frames are no longer repeated, skipped or mixed when the redraw thread's clock drifts past the Mac's.
- `894544c7`: the standalone `basilisk68kGUI` honours `--config` and passes it to `basilisk68k`; the slot ROM vendor and part number are "R.Shaklfrd-Claude" and "basilisk68k".
- `2ce1c047`: the frame buffer is mapped once at the largest mode's size, so a colour-depth switch no longer overwrites the JIT translation cache.
- `ce01ad13`: Time Manager, `Microseconds` and the 60 Hz tick use the monotonic clock, so a host clock step no longer stalls or rushes them.
- `7b3e2691`: the `RmvTime ... Descriptor not found` warning is debug-only; System 7 removes one timer task twice at boot.
- `e50d7c01`: 2.0 audit policy fixes: extfs refuses `.` and `..`, extfs refuses over-long host paths, disk images do not grow on write, `SysGetFileSize(NULL)` is 0, dead `TM_QUEUE` code removed, the shared folder's own Finder info is kept inside it.
- `dc3eed1c`: 2.0 audit fixes: CD-ROM TOC over 99 tracks, SCSI buffer size wrap, standalone GUI path length, R15 in the instruction skipper.
- `b0da99f4`: CPU speed limit presets calibrated against MacBench 2.0 Processor scores of real Macs, one rate per speed.
- `7a523241`: model menu reads "Mac IICI (System 7.0+)" and "Quadra 650 (System 7.1+)"; readme names the Quadra 650.
- `5cf45aa7`: JIT block checksums depend on word order, so reloaded code with swapped words is recompiled (68030 crash during a desktop rebuild).
- `b5e615fa`: FPU normalizes unnormalized extended operands on load (MacBench -NAN00); JIT .X loads and FMOVEM restores go to the interpreter.
- `65c31791`: the Mac model ID decides the CPU (IIci 68030 with FPU, `modelid 14` 68040); the settings window shows the CPU type read-only.
- `c2ccd830`: FPU integer rounding and INEX2 corrected (upstream fixes); the JIT hands integer stores to the interpreter.
- `e58eaa73`: the project's own code builds warning-free with `-Wall -Wextra`; `ENABLE_WERROR` option.
- `3395fed8`: Memory/Misc tab renamed to System; `delay` pref removed.
- `84de1cb9`: 2.0 bug-sweep fixes (timer, CD-ROM, bincue, extfs, prefs, keycodes, RPC, auto-unmount, root runs).
- `76d35dda`: Ethernet TX frames over 1514 bytes return `eLenErr` instead of being sent truncated.
- `935cf427`: floppy images ejected by the Start Manager during startup are re-inserted.
- `a9a4a797`: optional CPU speed limit with a live toggle hotkey.
- `a05f11f9`: Time Manager uses a condition variable instead of the signal handshake.
- `715415d6`: reverts `8e4a9b26` (Vsync checkbox), `c10d3e3b` (Dynamic refresh) and `b7806fde` (its docs), at the user's request. The tree equals `723472d6`.
- `723472d6`: audio blocks over 1 MiB or outside Mac RAM are dropped with a one-time warning.
- `b25649f4`: `ROL.L` shift masked with `& 31`.
- `24c21a10`, `633360ea`, `2fd44bba`: documentation for 2.0, contributor emails removed, readme credits and renderer note.
- `60652178`: Release builds without the forced `-g -O2`, so `build_release` no longer includes debug info. Binary 23 MB to about 4 MB. Debug builds are unchanged.
- `e4790c09`: `rpc_message_skip_arg` rejects a negative string length (`src/Unix/rpc_unix.cpp`).
- `50203a16`: five audit fixes: audio block cap, prefs `getline`, slirp redirect `snprintf`, fstab last line, SCSI scatter/gather sum check.
- `63937f5f`: four audit fixes: Ethernet TX clamp, sparse-bundle error comparison, gdb 64 KiB packet cap, extfs path bound.
- `be3a3936`: audit fixes: SDL init check, init exit status, CD-ROM `O_NONBLOCK`.
- `03b9ae8e`: serial KillIO and close hangs fixed with a wake pipe. The parent now closes the pty slave fd.
- `f8b63ab7`: SDL renderer dropdown in the Audio/Video tab.

- `a5e34237`: unused `PACKAGE_BUGREPORT` and the unused About strings (`STR_ABOUT_COPYRIGHT`, `STR_ABOUT_LICENSE`, `STR_ABOUT_COMMENTS`, `STR_ABOUT_WEBSITE_LABEL`) removed.
- `58f36400`: version 2.0 and the About dialog text.
- `e7d8c3d8`: man page `basilisk68k.1` removed.
- `20f8b78d`: rebrand to Basilisk68k.
- `a693147c`: odd-PC limit recorded in `unimplemented.md`.
- `255e5a2b`: `build_release` and `build_debug` scripts added.
- `9b6c63f3`: VHD disk image support removed.
- `251e87bc`: unused x86 FPU core removed. `fpu_x86.cpp`, `fpu_x86.h`, `fpu_x86_asm.h` and the `FPU_X86` branches of the shared FPU code are deleted.
- `9f9c3303`: autotools replaced by the CMake build (`src/Unix/CMakeLists.txt`, `src/Unix/cmake/`). `configure.ac`, `Makefile.in` and the other autotools files are removed.
- `3f368095`: `dist/` packaging, the `APP_ID` make variable and the unused app-identity strings removed.
- `59170b6c`: deprecated autoconf macros replaced.
- `ad53edfc`: `plan.md` revised to the current state.
- `005c681f`: word accessors read through `memcpy`.
- `03212c2a`: accessor speed record.
- `8f70cedb`: guest ISN limit recorded.
- `5b27b6bf`: disabled FINIT block removed.
- `eff5ceb7`: `datarootdir` declared.
- `4bf49d92`: `HAVE_PTHREADS` guards, librt probes and GLib alias renames.
- `825ae24b`: standalone link and CRITICAL fixes.
- `cd1f310c`: no-pthread fallback removed.
- `0e28a4bb`: PowerPC, i386, dead JIT and spcflags code, `--with-sdl3` no-op, SDL version guards, `HAVE_SIGCONTEXT_SUBTERFUGE`, `USE_NEW_RTASM`, the disabled `NATMEM_OFFSET && 0` block.
- `04595a5a`: dead SPARC, MSVC and `POWERPC_ROM` code, disabled blocks, non-Linux prefs arm, always-true `USE_SDL_AUDIO` guards, About label fix, `--help` fixes, man page date, README link.
- `9e0d344a`: SDL1, X11, fbdev and `--disable-sdl-video` removed.
- `9c586a4d`: one SDL scancode to Mac keycode table.
- `f86ccd6b`: `POWERPC_ROM` arm in `src/adb.cpp` removed.
- `0293b6ff`: standalone `gtk_init()`, `xpram_unix.cpp` dead branch removed.
- `f451a745`: `redir_lan` opt-in for LAN port forwards.
- `f32f0127`: gdb stub replaces cxmon. `uae_cpu_2021` ARM selection removed.
- `873b778d`, `2d3544b4`, `7579aaf2`: gdb stub fixes (`P` packet, Z1 storage, reset-PC breakpoint).
- `9f4f4f88`: UBSan misaligned-access and negative-shift fixes.
- `909e4c44`: atomic interrupt flags (step 2).
- `7f5b16f5`: GTK2 and SDL2 removed (step 7).
- `f53a9e6a`: `BasiliskII/` flattened into the root.
- `e3699cea`: 36 build warnings fixed.
- `934a2c4c`: ROM lookup falls back to the executable's directory.
- `2975ad6d`: ROM lookup decision.
- `868ca3fc`: missing-ROM handling.
- `604d10c1`, `c06869d8`: OSS/ESD removal.
- `074c1f03`: GCC 16 build fix (`PATH_MAX`).
- `44acc71b`, `7d03e48f`: docs.
- `61865f96`: README, INSTALL and man page updates.
- `f080b489`: `unimplemented.md` and `gdb-unimplemented.md` created (later merged into one `unimplemented.md`).
- `25aca163`: non-Linux platforms dropped (step 1).

## 2.0 audit and hardening

Method: GCC 16.2.0 with `-Wall -Wextra` and `-fanalyzer`. An ASan/UBSan HEAD build (JIT off, standalone GUI on) booted System 7 to the desktop on a scratch disk copy. Each fix was checked with a harness (kept in `/tmp/audit`, not the repo). Sign-compare sites in owned code were reviewed.

Fixed (13):
- `be3a3936`: `SDL_Init` return checked as a bool. An init failure exits 1, not 0. `cdrom_open` passed `O_NONBLOCK` as the `open()` mode. A missing audio device stays non-fatal.
- `63937f5f`: Ethernet TX could write past a 1516-byte stack buffer. Sparse-bundle compared an error with an unsigned type. The gdb stub had no packet cap, now 64 KiB. extfs had a `strncat` overflow.
- `50203a16`: `slirp_add_redir` used `sprintf`, now bounded. Prefs `fgets(256)` split long lines, now `getline`. The last line of `/etc/fstab` lost a character. A guest-controlled VLA in audio is now a heap buffer capped at 1 MiB. SCSI scatter/gather had no length check.
- `e4790c09`: a negative RPC string length made the skip read until the socket errored. The harness now returns `-1000` with 8000 bytes unread, where it used to read to EOF and return `-1001`.

Retracted: the `find_hfs_partition` strcmp over-read, and the video blit fallthroughs (intentional).

Fixed (`b25649f4`): `ROL.L` with a register count of 32 shifted by 32, which is undefined in C (`src/uae_cpu/gencpu.c:1645`, generated at `cpuemu.cpp:31625`). The shift is now masked with `& 31`, and the result is unchanged. Runtime check: the gdb stub ran `ROL.L D1,D0` for nine counts and values against a bit-by-bit reference. UBSan reported the shift before the fix and nothing after, and results matched both times. The release build has 0 warnings.

Changed (`723472d6`): audio blocks are now also dropped when their source range is outside Mac RAM, and a dropped block prints a one-time warning. The copy uses the checked address, so the guest cannot change it between the check and the copy (`src/SDL/audio_sdl3.cpp`). Verified by ear by the user on their own build (2026-12-03): sound plays normally. The sandbox could not play sound (the PipeWire null sink hangs SDL's audio open without a session manager). The drop path itself only fires on blocks a normal Mac never sends, so it has not been triggered.

Fixed (`935cf427`): floppy images without boot blocks never mounted. While looking for a startup disk, the Start Manager reads the floppy's boot blocks and ejects a disk it cannot start from. An image file could not be put back, so the later mount failed with `offLinErr` (-65) and nothing showed on the desktop. Upstream `sony.cpp` has the same eject code. The removed Ctrl-F1 hotkey was the only way to re-insert one. Now a floppy ejected before the driver's first accRun is put back when accRun runs, if the media is still present (`src/sony.cpp`, `reinsert_after_boot`). An eject after startup is not undone. Runtime check (release build under gdb, IIci ROM, System 7, two floppies: the 800K game disk Quelle and a 1.44 MB scratch disk):
- Before the fix, the trace showed: boot-block read, eject (code 7), accRun (code 65), then volume-header reads on an empty drive. Neither disk mounted.
- After the fix, both disks mounted after boot and again after Special > Restart.
- Special > Eject Disk left the grey offline icon, and drag to Trash unmounted the disk. Both drives stayed empty afterwards.

Verified, no change: `SysFormat()` (`src/Unix/sys_unix.cpp`) does nothing and returns true. The Sony driver's Format (code 6) is its only caller, and an image file has no low-level format to write. Erase Disk on the 1.44 MB scratch disk called Format, Verify (code 5) and then wrote a new volume. hfsutils showed the new name, the old file gone and 1448448 bytes free. The format list offers only 1440K, so there is no size change to handle.

Changed (`76d35dda`): Ethernet TX frames longer than 1514 bytes are now rejected with `eLenErr` (-92) instead of being sent cut short. The audit fix had clamped the copy in `ether_wds_to_buffer()`, which sent a truncated frame and reported success. `kENetWrite` (`src/ether.cpp`) now sums the write data structure with `ether_wds_length()` (`src/include/ether.h`) before copying. The sum stops once it passes 1514, so a list with no terminator cannot run on. The clamp stays as a backstop. ASan/UBSan harness on the helpers: 1514 bytes and a 14+1500 split were accepted. 1515 bytes, 14+1500+1, a single 65535-byte entry and an unterminated list were rejected. No copy overran the buffer. Runtime check (release build under gdb, IIci ROM, System 7, `ether slirp`): turning on AppleTalk over Ethernet sent 16 frames through `ether_do_write`, so normal frames still pass.

Runtime results:
- The ASan/UBSan HEAD boot reached the desktop. The only report was the `ROL` shift, since fixed in `b25649f4`.
- Real hardware (user's machine): serial KillIO and close work. A StyleWriter II printed 3 pages over a USB RS-422 adapter. Cutting the printer's power raised the macOS cancel prompt, and cancel worked. Parallel printing is untested (no hardware).

Other 2.0 changes:
- Renderer dropdown (`f8b63ab7`): OpenGL (default), Software, Vulkan. Verified under Xvfb. `software`, `opengl` and `opengles2` run in the sandbox. `vulkan` and `gpu` fail here because there is no Vulkan ICD.
- Documentation review: `readme.md` (renderer, Release without debug info, JIT and `banks`), `plan.md` (status, environment without Docker, line citations, open audit items), `unimplemented.md` (one citation), `credits.md` (contributor email addresses removed).

### Pinball slowdown (Full Tilt! Space Cadet)

The release blocker: the game ran in slow motion. The user confirmed on their machine that it now works ("pinball works great now").

- **Vsync and Dynamic refresh, reverted (`715415d6`).** A Vsync checkbox (`8e4a9b26`) and a port of the old Dynamic refresh (`frameskip 0`, `c10d3e3b`, docs in `b7806fde`) were tried first. The user asked for a revert to `723472d6`. The revert also dropped a pinball note from `plan.md`, which is moot now.
- **Time Manager (`a05f11f9`, `src/timer.cpp`).** The game uses the Time Manager as a microsecond stopwatch, about 8–13k `PrimeTime`/`RmvTime` pairs per second. Every `PrimeTime`, `RmvTime` and `TimerInterrupt` sent SIGSUSPEND to the timer thread, waited on a semaphore, then sent SIGRESUME (the upstream design). That was about 313k signals per second. The timer thread now waits on a condition variable (`pthread_cond_timedwait`, CLOCK_REALTIME to match `timer_current_time`). The three calls lock, recompute the earliest wakeup and signal the condition. Shutdown sets a cancel flag and joins instead of `pthread_cancel`. Measured: 0 signals per second during play.
- **CPU speed limit (`a9a4a797`).** Unthrottled, the emulated CPU is far faster than a real 68k Mac, so the game's millisecond-rounded frame timer saw about 0 ms per frame. The user rejected a game-specific patch and chose an optional speed limit, toggleable live, with per-CPU presets, a configurable hotkey (Ctrl+F12 by default) and a title suffix. It is off by default.
  - Prefs: `cpulimit` (false), `cpuspeed` (MHz, 25, snapped to a preset), `speedhotkey` (`ctrl+f12`, `esc+f12`, `ctrl+f11`, `ctrl+f10` or `none`). GUI controls are in the Memory/Misc pane, and the hotkey is listed in Keyboard Shortcuts.
  - Presets (`src/include/cpu_speed.h`), in instructions per second per MHz, my estimates: 68000 0.10M (8, 16 MHz), 68020 0.17M (16), 68030 0.25M (16, 25, 33, 40), 68040 0.80M (25, 33, 40). The user kept the 68000 and 68020 presets, though only the IIci and Quadra 900 are offered. The 68030 and 68040 rates were later calibrated (`b0da99f4`, see "CPU speed limit calibrated against MacBench").
  - Throttle (`src/cpu_speed.cpp`): a countdown in the interpreter and in each JIT block (now always emitted) calls `cpu_do_check_ticks` about every 2 ms of instructions. When ahead, it sleeps to an absolute `CLOCK_MONOTONIC` deadline. When more than 20 ms behind, it rebases instead of catching up. Coarse slices are required: fine-grained sleeps gave the game a 0% clock.
  - The hotkey toggles the limit for the session only; it does not change saved prefs. This was my assumption, and the user did not object. The window title shows " - CPU limit: 68040 25 MHz" while on.
  - The old `delay` pref now also counts JIT blocks.
  - Measured in the sandbox: 68040 at 25 MHz gave a 96–99% game clock, and 68030 at 25 MHz gave 99%.
- **Speed calibration (`b0da99f4`).** Later, the user reported the game felt slightly slow and "warped" (68040 or 68030 at 40 MHz, 60 Hz refresh, 256 colours). The limiter turned out to run about 2.4 times too fast. After the calibration, the user reports the game is noticeably smoother on a 68040 at 40 MHz, close to the best expected. Resolved.
- **Closed (2026-12-03).** On `v2.0`, the user reports the game runs nearly as fast as a native 64-bit Linux port of it, likely better than on a real Mac. Two notes were cleared from `plan.md`. The low JIT share (about 7% of CPU time, measured on IIci + 68040, a combination `65c31791` removed) was not re-measured, by the user's choice. Smoother play in millions of colours than in 256 was already explained by the user: before the calibration (`b0da99f4`) the limiter ran too fast, and the extra work of millions slowed the Mac closer to the speed the game expects.

### 2.0 bug sweep (`84de1cb9`)

A second full audit, since the first was not trusted as complete. Each bug was confirmed at runtime first, with an ASan/UBSan harness (in `/tmp/audit`, not the repo) or the ASan emulator build. Each fix was rechecked the same way. The ASan build has no warnings on changed lines.

Fixed (17):
- Timer, use-after-free (`src/timer.cpp`, `TimerInterrupt`): a task routine that removed another task freed a descriptor still being walked. The loop now walks a snapshot of task addresses and looks each one up again before use.
- Timer, uninitialised wakeup (`InsTime`): `desc->wakeup` is now set to the current time.
- Timer, `PrimeTime` read `tmCount` as 16 bits. It now reads the 32-bit field, so a count of -500000 (500000 µs) fires at 500 ms.
- Timer, `timer_mac2host_time` (`src/Unix/timer_unix.cpp`) negated `INT32_MIN` in 32 bits. It now negates in 64 bits.
- CD-ROM ReadTOC type 3 (`src/cdrom.cpp`) read and wrote past the 804-byte TOC. Both loops are now bounded, and the fill stops when the buffer has less than 4 bytes.
- CD-ROM 'boot' status wrote through the end iterator when no drive matched. It now writes 0.
- bincue: more than 99 tracks overflowed the track array and the TOC buffer. Such a cue is now rejected. Exactly 99 tracks load (TOC 804 bytes).
- bincue: truncated cue lines (bare `TRACK`, `FILE` without a type, `INDEX 01` without a time, `PREGAP` or `POSTGAP` without a value) crashed on a NULL `strtok` result. Such a cue is now rejected.
- Ethernet GetInfo (`src/ether.cpp`): a negative size was used as a copy length. It is now treated as 0.
- extfs helper paths (`src/Unix/extfs_unix.cpp`, `make_helper_path`) overflowed a fixed buffer. A path that does not fit now fails with `ENAMETOOLONG`, and remove and rename skip that helper file. Normal paths are unchanged.
- Prefs: `PrefsRemoveItem` on the first item left the list head pointing at freed memory (`src/prefs.cpp`). Latent: no caller removes the head today.
- Keycodes (`src/SDL/video_sdl3.cpp`): a keycode file line with a Mac code outside 0–127 indexed past ADB tables. Such lines are skipped.
- Resources (`src/rsrc_patches.cpp`, `find_rsrc_data`): a resource smaller than the search pattern underflowed the search length. It is now skipped.
- RPC (`src/Unix/rpc_unix.cpp`, `rpc_message_recv_string`): a length of 0xFFFFFFFF gave `malloc(0)` and a large `recv`, a heap overflow. Negative and `INT32_MAX` lengths are now rejected. Only the opt-in standalone GUI uses RPC.
- Auto-unmount (`src/Unix/sys_unix.cpp`): the mount check matched a device by prefix, so `/dev/loop1` matched `/dev/loop10`, and the unmount ran `umount` through `system()` with the mount point unquoted, so a mount point name could run shell commands. The device must now match exactly, `\ooo` escapes in `/proc/mounts` are decoded, and `umount -- <mountpoint>` runs with `fork`/`execlp` and no shell.
- Root runs (`src/Unix/main_unix.cpp`, `Set_pthread_attr`): as root, the 60Hz, Ethernet and serial threads asked for `SCHED_FIFO`. Hosts that deny real-time scheduling (containers, cgroup v2 without an RT budget) made `pthread_create` fail with EPERM, and the emulator quit. The user chose to never request real-time scheduling, so root behaves like a normal user.
- The 60Hz thread error printed `errno`, which `pthread_create` does not set, so EPERM showed as "Resource temporarily unavailable". It now prints the return value.

Runtime checks in the emulator (ASan build, IIci ROM, System 7):
- Auto-unmount as `macemutest`: a mount at `/tmp/audit/injm/x;id>/tmp/pwned.txt` gave the mounted warning, then "could not be unmounted". No file was created. `/dev/loop1` gave no false warning.
- Auto-unmount as root: a mount at `/tmp/audit/injm/a b` showed as `a b` and was unmounted.
- Keycode file with `4 200`: the line was skipped, and typing `a` worked.
- Root boot to the desktop and shutdown via the menu, with no ASan or UBSan reports.

Checked, no bug: the gdb stub (semantic fuzz: 26 edge cases and 3000 random packets, ASan clean), extfs 31-character names, and the settings window string buffers.

## Decisions implemented

These are the user's decisions. Do not reverse them without asking.

### Platform and layout

- **Platform.** Linux only. Removed: MacOSX, Windows, BeOS, AmigaOS and BSD directories, branches, keycode sections and build logic. A non-Linux configure host gets `AC_MSG_ERROR`. Done in `25aca163`.
- **Also removed.** SPARC, ia64, alpha, mips, s390 and hppa code; native-68k everywhere; `HAVE_IPA`; `tests/`; macOS JIT variants; `powerrom_cpu/`; `freebsd-i386.ld`; `cxmon/`; `DerivedData/` and the Xcode block; the sheep_net driver (`src/Unix/Linux/NetDriver/`).
- **Kept.** The sparsebundle code, with the macOS locking stripped. `build/` in `.gitignore`. The Timothy J. Wood credit at `sigsegv.cpp:7`. The copyright headers at `prefs_unix.cpp:4` and `prefs_editor_gtk3.cpp:3`.
- **README.** Acknowledgements restored, alphabetical from Bassotto to Sliczniak. The Windows-contact paragraph stays removed. The file stays UTF-8. Its baseline was ISO-8859-1.
- **Layout.** `BasiliskII/` was flattened into the root (`f53a9e6a`). The local directory is `basilisk68k`.
- **UAE cores.** MSVC, WIN32 and AMIGA code removed. `uae_cpu_2021` was selected only for ARM hosts in `configure.ac`. That selection and its code were removed in `f32f0127`, so it was never built on x86_64.
- **Stale wording.** SDL2, X11, DGA, fbdev and SheepShaver wording is cleaned from `README`, the man page, comments and `user_strings_unix.{h,cpp}`. `STR_NO_XVISUAL_ERR` is now `STR_NO_VIDEO_MODES_ERR`. Build only.
- **Lesson.** An `#ifdef SHEEPSHAVER` block can sit next to a 68k definition. Removing the block removed the `VIDEO_DEPTH_*` enum in `src/CrossPlatform/video_blit.h`, and it was restored. Check each removed block against `git show <commit>:<file>`.

### Video, audio, network and input

- **Video.** SDL3 is the only backend. `--with-sdl1` exits with an error (configure guard kept, by the user's choice).
- **Video depth.** `VIDEO_DRV_DEPTH` uses only `SDL_GetPixelFormatDetails`. The `SDL_VERSION_ATLEAST` SDL1/SDL2 branch in `video_vosf.h` is removed.
- **Audio.** SDL3 is the only audio backend. `--enable-sdl-audio` and `--with-esd` are removed, along with `src/Unix/audio_oss_esd.cpp` and `src/Unix/m4/esd.m4`. The `dsp` and `mixer` prefs are removed. An old prefs file with these keys prints `WARNING: Unknown preferences keyword`. The dummy audio, serial and ethernet stubs are removed. The About macros in `prefs_editor_gtk3.cpp` assume SDL audio, so the `no audio` branch is removed. Committed in `c06869d8` and `604d10c1`.
- **Ethernet.** The `ether` dropdown lists `tap*` names, plus `slirp` when built with it. An unknown device prints a warning, not a dialog. sheep_net was removed rather than also listing `tun` and `vde`.
- **Port forwards.** `redir` listens on `127.0.0.1` by default. The old code bound `0.0.0.0`, so this is a behaviour change. `redir_lan` opts into the LAN: it binds to `redir_lan_addr`, which defaults to `0.0.0.0` (`src/prefs_items.cpp:52-53,109`; bind logic at `src/Unix/ether_unix.cpp:837-844`). Added in `f451a745`. `README` documents both prefs.
- **Hotkeys.** The Ctrl-Tab suspend hotkey is removed. Ctrl-Tab now sends Tab (0x30) to the guest. The suspend and resume stubs are gone. Under SDL, `frameskip 0` behaves like 1.
- **All keyboard hotkeys removed (`02bc9299`).** Hotkeys interfere with macOS. Removed: Ctrl-Esc emergency quit, Ctrl-F1 floppy mount (`SysMountFirstFloppy` and `first_floppy`), Ctrl-F5 grab toggle, the `hotkey` pref and its GTK widgets (`ctrl-hotkey`, `super-hotkey`, `alt-hotkey`). Ctrl-Return fullscreen toggle is the only exception, by the user's choice. (Later, by the user's request, the CPU speed limit added an optional toggle hotkey, Ctrl+F12 by default, in `a9a4a797`.) Left-click grabs the mouse and middle-click releases it. The grabbing press is consumed, so the guest does not see it. The grab-state title suffix is `STR_WINDOW_TITLE_GRABBED`. Help overlay gains a "Grab Mouse" entry. An old prefs file with `hotkey` prints `WARNING: Unknown preferences keyword` until the next save. The Ctrl-Esc latch from `be4fc12c` is superseded.
- **Pointer grab (`6748389b`, then `6c460448`).** Click-to-grab used SDL relative mouse mode, so ADB received host deltas. On sway, small moves jumped and large sweeps lagged. `6748389b` split large deltas across ADB packets, but a headless debug run still lost motion: the guest lost 113 of 390 px, and the first packet of each burst jumped. `6c460448` removes relative mode, `ADBSetRelMouseMode` and the delta split. Click-to-grab now calls `SDL_SetWindowMouseGrab`, which confines the pointer to the window. The guest gets absolute positions, as in the default mode. Middle-click still releases. Confirmed by the user on sway.
- **Bug pass (`02bc9299`).** Help overlay: `<alt>` is now "⌥ Option" and `<super>` is "⌘ Command", matching `event2keycode` (`video_sdl3.cpp:1583-1584`). The prefs keyboard grid has rows 0-5 with no gap or overlap, and its comment now reads `n-rows=6`. Both `.ui` files load in GTK3 under Xvfb (GtkBuilder loader check).
- **Distribution files removed (`02bc9299`).** The root `Makefile` and `BasiliskII.spec` are deleted, by the user's choice: "We don't use CVS at all, so i guess get rid of that stuff." Their `tarball` and `rpm` targets ran `cvs export`, which is not installed here, and this git repo has no CVS module. The removed spec's `%doc` also named `README`, which was renamed to `readme.md` in `4c7c8dbc`. Both files are in git history.
- **Mouse and ADB.** The `#ifdef POWERPC_ROM` arm in `src/adb.cpp` is removed (`f86ccd6b`). The header it included does not exist, and the macro was defined nowhere.
- **Keycodes.** `src/SDL/keycodes` is one SDL scancode to Mac keycode table, used by every SDL driver (`9c586a4d`). It was keyed by X11 codes before, so keys were mistranslated (f, F10 and Escape were wrong).
- **sshpty.** `openpty` is now required. The `_getpty`, `/dev/ptc`, `_CRAY` and `HAVE_NEWS4` arms are removed. Build only.
- **Version string.** "Basilisk II V1.0 SDL3" (`src/include/version.h:27`). Superseded: it is now "Basilisk68k V2.0 SDL3" (see Version 2.0).

### Settings window (step 8)

- **Dear ImGui replaces GTK3.** The user chose a port over a cut-down vendored GTK3, then said "let's remove gtk3 now". Dear ImGui v1.93.1 is vendored unmodified in `src/imgui/`, with its `LICENSE` and `imconfig.h`, which ImGui needs to build. It includes the SDL3 platform backend and the SDL_Renderer backend. The editor is `src/Unix/prefs_editor_imgui.cpp`, and the window host is `src/Unix/imgui_app.cpp`.
- **Removed.** `prefs_editor_gtk3.cpp`, `color_scheme.{cpp,h}`, `src/Unix/ui/`, `src/include/g_resource.h`, `src/dummy/prefs_editor_dummy.cpp` (the no-GUI stub, now unused), `src/Unix/m4/gtk.m4`, the `STR_*_GTK` menu label strings (no users), and the `--with-gtk` and `--enable-imgui-gui` configure options. The GTK3 pkg-config check and `glib-compile-resources` are gone too.
- **Always built.** The settings window is compiled into `BasiliskII`. `--nogui` still runs headless, and `--enable-standalone-gui` still builds `BasiliskIIGUI`.
- **`--display` removed.** It was passed to `gtk_init()` and documented only for GTK windows. Passing it now prints `Unrecognized option` and exits 1. The man page entry is removed.
- **Dark only.** The GTK editor followed the desktop's dark/light setting over D-Bus. The ImGui editor is dark-only. See Closed by decision.
- **Resolution label.** The user asked for `Resolution (0x0 = Desktop Res):`. The stored value is unchanged: `0 x 0` still means the full display size (`src/SDL/video_sdl3.cpp`, where a width or height of 0 takes the display size). `load_screen_settings()` stores 0 when the saved size matches the desktop, so the field shows `0 x 0` for those configs. The label column is 240 px (`LABEL_WIDTH`, was 190), since the longer label overlapped the field.
- **Volumes row highlight.** `Selectable` is given a frame-height size with centred text. ImGui pads it by half the item spacing above and below, so it fills the row beside the checkbox (it was 17 px in a 23 px row).
- **Alerts.** `ErrorAlert` and `WarningAlert` use the same window. Headless warnings open it too, as the GTK build did. If the window cannot be created, the text is printed.

### ROM lookup, command line and errors

- **ROM lookup.** With no `rom` line, the ROM is read from the launch directory, then from the executable's directory (`open_default_rom()`). An explicit `rom` path never falls back. The GUI Start check uses the same lookup (`cb_start`, `src/Unix/prefs_editor_gtk3.cpp:410`). Done in `934a2c4c`. The function moved to `src/Unix/prefs_unix.cpp:251-270` in `825ae24b`.
- **Missing ROM.** Two paths. In GUI mode, a missing `rom` file never reaches `ErrorAlert`. `PrefsEditor()` runs first (`src/Unix/main_unix.cpp:315`), shows the info bar "You must select a valid ROM file first.", and waits. A bad-size ROM reaches `ErrorAlert` (`src/Unix/main_unix.cpp:583`), which shows a modal dialog. When headless (`--nogui`), it prints the error and exits 1. Decided in `868ca3fc`: keep the modal in GUI mode, print when headless. The message names the file. With a `rom` line it prints the configured path (`ERROR: Cannot open ROM file: /path/to/rom`). With no `rom` line it prints the default name (`ERROR: Cannot open ROM file: ROM`). It does not list the searched directories. Built at `src/Unix/main_unix.cpp:575` from `STR_NO_ROM_FILE_ERR` (`src/user_strings.cpp:67`).
- **Unrecognized option exit status.** An unrecognized option exits 1 (it was 0), by the user's decision. `usage()` takes a status argument. `--help` still exits 0 (`usage(argv[0], 0)` at `src/Unix/main_unix.cpp:357`). Verified on the GTK3 build: `--bogus` prints `Unrecognized option '--bogus'` and exits 1; `--help` exits 0. g++-14 and GCC 16.2.0 builds have 0 warnings.
- **`--nogui` parsing.** A bare `--nogui` is headless wherever it appears. An optional `true` or `false` right after it is consumed. Any other next argument is left for the option parser (`src/Unix/main_unix.cpp:382-397`). Verified on the GTK3 build under Xvfb as `macemutest`: `--nogui --config F`, `--nogui true --config F` and `--config F --nogui` all print the ROM path error and exit 1. `--nogui --bogus` prints `Unrecognized option '--bogus'` and exits 1.
- **`--help` defaults.** `[default=...]` shows the built-in value, not the prefs file's value. `usage()` resets the prefs list and loads only the defaults. It runs before and after `PrefsInit`, so the reset covers both call sites (`src/Unix/main_unix.cpp:298-301`). In `04595a5a`.
- **`--help` `--break`.** Labelled `--break OFFSET`, with "set ROM breakpoint at hexadecimal ROM offset" (`src/Unix/main_unix.cpp:295`). The value is a ROM offset (`src/rom_patches.cpp:46`), and the man page already said `offset`. In `04595a5a`.
- **About text.** `ABOUT_VIDEO` and `ABOUT_AUDIO` were swapped in `src/Unix/prefs_editor_gtk3.cpp:105-106`, so the dialog read "Built with SDL 3 audio and video". The user chose to fix the labels, so it reads "Built with SDL 3 video and audio". In `04595a5a`.
- **Man page date and README link.** The `.TH` line in `src/Unix/BasiliskII.1:1` now reads "November, 2026" (the sandbox date), not "January, 2002". The README's Raspberry Pi link to `vaccinemedia/macemu` is removed. `gh api repos/vaccinemedia/macemu` confirms the repo exists, is a fork of `kanjitalk755/macemu`, and was last pushed on 2024-12-05. Both by the user's choice, in `04595a5a`.
- **`--with-sdl3` flag.** Removed in `0e28a4bb`. It was a no-op, since `WANT_SDL_VERSION_MAJOR=3` was hard-coded. Autoconf does not reject unknown options, so `./configure --with-sdl3` now prints `WARNING: unrecognized options: --with-sdl3` and continues.
- **Small fixes, all done.** The `--help` `--break` label, `--help` defaults, man page date, README link and About text were fixed in `04595a5a`, as listed above.

### Removals: dead code and old systems

- **PowerPC host code** (`0e28a4bb`, x86_64 only, by the user's choice: "why are we keeping powerpc for?"). The `powerpc` arms of `src/CrossPlatform/sigsegv.cpp` (decoder, `powerpc_skip_instruction`, Linux `SIGSEGV_*` defines, sigcontext subterfuge arm) are gone. The shared `transfer_type_t`/`transfer_size_t` enums stay, because the x86 decoder uses them. In `src/Unix/sysdeps.h`: `__powerpc__` is dropped from `CPU_CAN_ACCESS_UNALIGNED`, and the PowerPC `testandset` asm and its `__GNUC__` wrapper are removed. In `compemu_support.cpp`: the `TARGET_POWERPC` arm is removed, and `TARGET_X86`/`TARGET_X86_64` are renumbered to 1 and 2 (used only by name). In `configure.ac`: `HAVE_POWERPC` and the `linux*:powerpc` linker-script case are removed. `src/Unix/ldscripts/linux-ppc.ld` is deleted. The README `ignoresegv` list now reads Linux/x86.
- **i386 host code** (`0e28a4bb`, by the user's choice). The i386 assembler and codegen in `src/uae_cpu/compiler/codegen_x86.{h,cpp}`, and the i386 arms in the JIT, fpu, `sigsegv`, `sysdeps.h` and `vm_alloc.cpp`, are gone. `compemu_support.cpp` and `compemu.h` gate on `__x86_64__` only. `newcpu.h`, `spcflags.h`, `fpu/core.h`, `fpu/mathlib.h`, `fpu/types.h` and `m68k.h` lose their i386/X86 arms. `src/CrossPlatform/sigsegv.cpp` loses the ix86 decoder and its skipper gate. `src/CrossPlatform/vm_alloc.cpp` sets `MAP_BASE` to 0; its i386 condition was already false on x86_64. In `configure.ac`, `HAVE_I386`, the `linux*:i?86` linker-script block, the frame-pointer block and the i386 CPU arm are removed. `config.h.in` loses the `HAVE_LINKER_SCRIPT` stanza. `src/Unix/ldscripts/linux-i386.ld` is deleted. In `src/Unix/main_unix.cpp`, `memory_mapped_from_zero` and `can_map_all_memory` are removed. They ran only when `HAVE_LINKER_SCRIPT` was set, and x86_64 builds never set it.
- **`HAVE_SIGCONTEXT_SUBTERFUGE`** (pre-2.4 i386 sigcontext workaround), removed in `0e28a4bb`. It was undefined on this x86-64 host, so the path never ran. Removed: the i386 `struct sigcontext` arm and the duplicate `sigsegv_do_install_handler` in `src/CrossPlatform/sigsegv.cpp`; the probe, the `sigcontext` recovery branch and the `BII_CROSS_HAVE_SIGCONTEXT_SUBTERFUGE` cross-compile variable in `src/Unix/configure.ac`. The recovery mode is still `siginfo`.
- **`USE_NEW_RTASM` old JIT x86 generator** (`0e28a4bb`, by the user's choice). `codegen_x86.cpp` always defined `USE_NEW_RTASM` as 1, so the old body (about 150 `LOWFUNC`s and the `isbyte`/`isaccum`/`optimize_*` helpers) was never compiled. The `#define`, the `#if`/`#else`/`#endif` and the old body are removed. `codegen_x86.h` and `compemu*` lose the macro.
- **Disabled `#if defined(NATMEM_OFFSET) && 0` block** in `src/uae_cpu/compiler/codegen_x86.cpp` (`0e28a4bb`, by the user's choice). It used the i386-only `struct sigcontext` fields (`sc.eip`, `sc.cr2`) and the `veccode`/`in_handler` helpers, so it never compiled on x86_64. About 240 lines removed; the file is now 2509 lines.
- **`ENABLE_EXCLUSIVE_SPCFLAGS` arm and `__m68k__` guard** (`0e28a4bb`, by the user's choice). The macro is never defined, so `spcflags.h` keeps only the `__atomic` `SPCFLAGS_SET`/`SPCFLAGS_CLEAR`. The three `ENABLE_EXCLUSIVE_SPCFLAGS && !HAVE_HARDWARE_LOCKS` blocks in `newcpu.cpp` are removed. In `sysdeps.h`, `CPU_CAN_ACCESS_UNALIGNED` is gated on `__x86_64__` only, since the host never defines `__m68k__`.
- **Always-true SDL version guards** (`0e28a4bb`, by the user's choice). `src/include/my_sdl.h` includes only SDL3, so `SDL_VERSION_ATLEAST(3, 0, 0)` was always true. The wrappers are removed from `src/SDL/audio_sdl3.cpp` and `src/SDL/video_sdl3.cpp`. In `src/bincue.cpp`, the SDL3 arms are kept and the SDL2 arms are deleted. `player_lock` is now a plain `static SDL_Mutex *`.
- **Dead old-system code** (`04595a5a`, by the user's choice). The SPARC V8/V9 asm in `src/uae_cpu/m68k.h` (about 650 lines, plus the `SPARC_ASSEMBLY` define in `gencpu.c`), `MSVC_INTRINSICS` (`m68k.h:28`), the `POWERPC_ROM` guards in `serial.h` and `xpram.h` (the `dt_store` member had no users), and the unreferenced `src/Unix/Linux/runtool.c` and `src/Unix/ldscripts/linux-x86_64.ld`.
- **Disabled code blocks** (`04595a5a`, by the user's choice). `RECORD_REGISTER_USAGE` profiler and helpers in `compemu_support.cpp` (enabled only under `&& 0`), the disabled `sbrk` branch of `do_alloc_code` with `CODE_ALLOC_*`, the `#if 0` x86 `testandset` in `sysdeps.h`, and the disabled `#if 0` at `src/uae_cpu/compiler/compemu_support.cpp:5611` and `src/Unix/sysdeps.h:215`.
- **Non-Linux prefs arm** (`04595a5a`, by the user's choice). The `#else` arm of `src/Unix/prefs_unix.cpp` and its outer `#ifdef __linux__` are removed. The arm was unreachable because g++ predefines `__linux__`. Every symbol it defined is also defined in the Linux arm.
- **Always-true `USE_SDL_AUDIO` guards** (`04595a5a`, by the user's choice). Ten guard sites: six in `src/bincue.cpp`, one in `src/include/bincue.h`, one in `src/emul_op.cpp`, one in `src/Unix/main_unix.cpp`, and one `||` guard on the `my_sdl.h` include in `src/Unix/prefs_editor_gtk3.cpp`. `configure.ac:468` and `:472` always define `USE_SDL_VIDEO` and `USE_SDL_AUDIO`.
- **`xpram_unix.cpp`** dead `#else // __linux__` branch removed (`0293b6ff`).
- **No-pthread fallback** (`cd1f310c`, `4bf49d92`, by the user's choice). Configure fails without pthreads, and `src/dummy/{serial,ether,audio}_dummy.cpp` are deleted. The `HAVE_PTHREADS` guards in code are removed. The `timer_create` timer path (and its `STR_TIMER_*` strings) is removed.
- **Dead timer and shm probes** (`4bf49d92`). `shm_open` had no users, and `timer_create` was used only by the deleted arms. The librt probes for both are removed, so `-lrt` is no longer linked. `clock_gettime` and `clock_nanosleep` probes are kept, since they are used.
- **Disabled `#if 0` FINIT block** in `raw_fp_cleanup_drop()` removed (`5b27b6bf`).
- **`cxmon/`** was used only by `--enable-jit-debug`. Both were removed in `f32f0127`.
- **`dist/` packaging** (`3f368095`). The desktop entry, the SVG and PNG icons, the appstream metainfo and the screenshots are gone, with their four `${INSTALL_DATA}` lines in `src/Unix/Makefile.in`. Only the `dist/` install rules used them. The `APP_ID` make variable and the `STR_APP_NAME`, `STR_APP_DISPLAY_NAME` and `STR_APP_ID` strings (`src/include/user_strings.h`, `src/user_strings.cpp`) had no other users, so they are removed too.
- **Non-Linux `ldscripts`, `runtool.c`, `tests/`** and the other directories in "Also removed" above: build and generator diffs only.

### Build and toolchain fixes

- **GCC 16 build fix** (`074c1f03`). The `PATH_MAX` build failure at `main_unix.cpp:94` is fixed.
- **36 build warnings** fixed in `e3699cea`.
- **Deprecated GLib aliases** (`4bf49d92`). The `Deprecated pre-processor symbol` warnings at `prefs_editor_gtk3.cpp:1414, 1532, 1533, 1538` are fixed. They now call `g_main_loop_quit`, `g_main_loop_new(NULL, ...)`, `g_main_loop_is_running` and `g_main_context_iteration(NULL, ...)`. The GLib header `/usr/include/glib-2.0/glib/deprecated/gmain.h` defines each deprecated macro as exactly that call, so behaviour is unchanged.
- **`datarootdir`** declared in `src/Unix/Makefile.in`, fixing the configure warning (`eff5ceb7`).
- **Standalone link** (`825ae24b`). `934a2c4c` broke it: `PrefsEditor()` called `open_default_rom()`, which was defined only in `main_unix.cpp`, and `GUI_OBJS` does not include `main_unix.o`. Fixed by moving `open_default_rom()` and `ROM_FILE_NAME` to `prefs_unix.cpp`.
- **Standalone CRITICAL warnings** (`825ae24b`). The standalone `main()` never created a `GtkApplication`, so `g_application_get_default()` returned NULL, and the single-instance check and app menubar were inert. `main()` now calls `gtk_application_new` and `g_application_register` (`prefs_editor_gtk3.cpp:1467-1468`), the same pattern as `main_unix.cpp:495-501`.
- **Standalone `gtk_init()`** (`0293b6ff`). `main()` in `prefs_editor_gtk3.cpp` now calls `gtk_init()` after `PrefsInit`. Before, it aborted with `Gtk-ERROR: Can't create a GtkStyleContext without a display connection` (exit 133). The embedded GUI was never affected, because `main_unix.cpp:489` calls `gtk_init()`.
- **`SheepShaverGUI.app` bundle branch** removed.

### Accessors, JIT and gdb

- **32-bit JIT pointer** (`0e28a4bb`, by the user's choice). The 64-bit JIT conversion was never done. The JIT keeps its 32-bit assumption, and it is now checked. `alloc_code()` already asserts that code buffers are below 4 GB (`src/uae_cpu/compiler/compemu_support.cpp:5554`). The assert at `:5076` checks that the PC pointer passed to `set_const(PC_P, ...)` (`:5077`) fits in 32 bits. A search of `src/` found no other host pointer cast to 32 bits (the one `(int)(intptr_t)` in `src/Unix/gdb_stub.cpp:563` is a file descriptor).
- **Accessor speed** (`03212c2a`). The apparent 4% gap came from measurement order. A microbenchmark (GCC 13.3, `-O2 -fwrapv`) shows 0 mismatches over 2M random put/get cases, including misaligned offsets. The old and new loops have the same 25 instructions. About 1.93–1.97 ns/iter for both when the order is swapped. No whole-emulator timing was taken. The user closed this item.
- **Word accessors** (`005c681f`, by the user's choice). `do_get_mem_word` and `do_get_mem_word_unswapped` read through `memcpy` (`src/Unix/sysdeps.h:253-257`). Earlier UBSan misaligned-access findings were fixed in `9f4f4f88`.
- **Guest TCP ISN limit** (`8f70cedb`, left as vendored by the user's choice). The limit is listed in `unimplemented.md`.

### Autoconf (committed in `59170b6c`)

- The 31 warnings came from 9 obsolete macros: `AC_LANG_CPLUSPLUS` (11), `AC_TRY_RUN` (9), `AC_TRY_COMPILE` (5), and one each of `AC_CONFIG_HEADER`, `AC_PROG_CC_C99`, `AC_HEADER_STDC`, `AC_TYPE_SIGNAL`, `AC_HEADER_TIME` and `AC_LANG_C`. They were autoconf warnings, not compiler warnings.
- Replaced: `AC_CONFIG_HEADER` with `AC_CONFIG_HEADERS`, `AC_TRY_COMPILE` with `AC_COMPILE_IFELSE`, `AC_TRY_RUN` with `AC_RUN_IFELSE` (the cross-compile actions are kept), and `AC_LANG_SAVE`/`AC_LANG_CPLUSPLUS`/`AC_LANG_RESTORE` with `AC_LANG_PUSH`/`AC_LANG_POP`.
- Removed: `AC_PROG_CC_C99` and `AC_HEADER_STDC`, which had no effect here. `AC_TYPE_SIGNAL` and `AC_HEADER_TIME` are removed, so `RETSIGTYPE` and `TIME_WITH_SYS_TIME` are no longer defined. `src/CrossPlatform/sigsegv.cpp:49-50` already falls back to `void`. `src/Unix/sysdeps.h` now includes `<sys/time.h>` when `HAVE_SYS_TIME_H` is set, then `<time.h>`. On Linux this is the same set of headers as before.
- `AC_TRY_COMPILE` takes four arguments. The old fifth argument (`$BII_CROSS_SOCKLEN_T`) was ignored, so the removed cross branch was dead code. `BII_CROSS_SOCKLEN_T` was removed later, by the user's decision (see Closed by decision).
- Process mishap, disclosed: an early `autoupdate configure.ac` run rewrote the real file in place. `git checkout -- src/Unix/configure.ac` restored it before any edits, and the baseline was rebuilt from the restored file. The rule is recorded under Environment in `plan.md`.
- Verified: `autogen.sh` (NO_CONFIGURE=1) exits 0 with 0 warnings. The configure cache matches the baseline except the removed `ac_cv_type_signal`. `config.h` differs only by the removed `RETSIGTYPE` and `TIME_WITH_SYS_TIME`. Makefile `DEFS` and `CPUSRCS` match the baseline, so JIT stays enabled. A clean in-tree `make` gives 0 warnings, 0 errors, and no `-lrt`. Headless `--nogui` with no ROM exits 1. A JIT boot under Xvfb as `macemutest` with `--jit true --fpu true` ran 45 s with exit 124 and no crash. Its log matches the older `macemutest` binary apart from timestamps. The `gcc:16.2.0` container build was not rerun for this change.

### CMake port (step 3)

- The build is `src/Unix/CMakeLists.txt`, with `cmake/config.h.cmake`, `cmake/cmake_uninstall.cmake.in` and the probe programs in `cmake/tests/`. It replaces `configure.ac` and `Makefile.in`. Deleted: `configure.ac`, `Makefile.in`, `autogen.sh`, `config.guess`, `config.sub`, `install-sh`, `mkinstalldirs`, `m4/egrep.m4` and `m4/gettext.m4`. `tunconfig` and `BasiliskII.1` stay. `src/Unix/.gitignore` keeps only `patches/*` and `.pc*`. `readme.md` describes the CMake build.
- Options keep the autotools names, by the user's choice: `ENABLE_STANDALONE_GUI`, `ENABLE_VOSF`, `ENABLE_JIT_COMPILER`, `WITH_BINCUE`, `FPE` (`auto`, `ieee`, `uae`) and `ADDRESSING` (`fastest`, `real`, `direct`, `banks`). The defaults match configure. Without CFLAGS or CXXFLAGS, the build uses `-g -O2`, as configure does.
- `--enable-fpe=x86` is removed, by the user's choice (see Closed by decision). The x86 FPU core files and their `FPU_X86` branches were deleted in the x86 FPU removal below.
- The `BII_CROSS_*` variables are dropped, by the user's choice. Only native Linux builds are supported.
- Not carried over: `--enable-sdl-static` (configure never used it), the ICC check (GCC only), the BSD TUN/TAP branch (Linux only), `AC_SYS_LARGEFILE` (no effect on x86-64) and the `--with-sdl1` error guard (CMake has no such option). A host without IEEE 754 floats now stops with an error. The readline header checks are kept for parity, though no code reads them.
- Install and uninstall: `cmake --install` puts the same five files at the same paths as `make install`. The `uninstall` target removes them.
- A `config.h` left in `src/Unix` by an old autotools build stops configure, so it cannot shadow the generated header.

### Documentation

- `f080b489`: `unimplemented.md` (emulator) and `gdb-unimplemented.md` (debugger) created. Later merged into one `unimplemented.md`, and `gdb-unimplemented.md` was deleted.
- `61865f96`: `README` prefs lookup order, tunconfig path, ROM read from the current directory, and frameskip default 6. `INSTALL` gets the `./autogen.sh` note and the `PKG_CONFIG_PATH` note. The man page gets `--config`, `--gdb-port`, the ethernet line and the FILES entries. The CMake port replaces the `autogen.sh` steps in `readme.md`.


### Rebrand to basilisk68k

The product is now Basilisk68k. Upstream copyright lines, licence text, `credits.md` and the `rom_patches.cpp` provenance comment are unchanged. The unbuilt `src/SDL/` and `src/dummy/` prefs and XPRAM files are unchanged too. The user chose each of these options:

- **Binary names.** `basilisk68k` and `basilisk68kGUI` (`ENABLE_STANDALONE_GUI`). The install paths follow: `/usr/share/basilisk68k/`. The man page `basilisk68k.1` was removed later, by the user's choice, so `--help` is the only option reference. The GUI execs `basilisk68k` and connects on `/org/basilisk68k/GUI/<pid>`.
- **Settings and PRAM.** New names are `~/.basilisk68k_prefs`, `~/.basilisk68k_xpram` and `$XDG_CONFIG_HOME/basilisk68k/`. The user chose "read the old one if the new file is missing". `LoadPrefs` copies each old file to its new name, one file at a time, and leaves the old file as it was. The alternatives were a rename with no fallback, which drops settings and PRAM, and keeping the old names.
- **Guest-visible names.** Only display text changed: "Basilisk68k Slot ROM" and "Basilisk68k Ethernet Network Driver", which are the same byte length. Device identifiers are unchanged (`Network_Ethernet_Apple_BasiliskII`, `.Display_Video_Apple_Basilisk`, part number "BasiliskII"), so the guest's device names stay the same.
- **About website.** `https://github.com/nerdistmonk/basilisk68k`.
- **Verified.** `./build_release` and a `-DENABLE_STANDALONE_GUI=ON` build both give 0 warnings. As `macemutest` under Xvfb, `basilisk68k` boots System 7 to the desktop (screenshot checked). Legacy `.basilisk_ii_*` and `BasiliskII/` files are copied to the new names and left unchanged. A second start uses the new files without copying. A fresh HOME creates `~/.config/basilisk68k/prefs`. `basilisk68kGUI` opens "Basilisk68k Settings", and Start spawns `basilisk68k --gui-connection /org/basilisk68k/GUI/<pid>`, which connects. `DESTDIR` install puts `bin/basilisk68k`, `bin/basilisk68kGUI`, `man1/basilisk68k.1`, `share/basilisk68k/keycodes` and `tunconfig` in place.

### Version 2.0

The version is now 2.0 by the user's request. `VERSION_MAJOR` is 2 and `VERSION_MINOR` is 0 (`src/include/version.h`), and `project(basilisk68k VERSION 2.0)` is in `src/Unix/CMakeLists.txt`. The banner and About dialog show 2.0. The slot ROM board revision also reads "V2.0", which is the same length as before. `VERSION_STRING` said "V1.0" while the code said 1.1. It now matches.

- **About dialog text.** It follows the user's draft. It shows "Basilisk68k - Version 2.0", the "© 2026 R.Shaklfrd and Claude Haiku" line, the addressing mode and SDL line, the "Based on Basilisk II" line with the upstream copyright, the website, and a pointer to `credits.md`. The authors list and the "Open source" line are removed. `authors[]` in `src/Unix/prefs_editor_imgui.cpp` is removed with them.
- **Verified.** `./build_release` gives 0 warnings. `--help` prints "Basilisk68k V2.0". On Xvfb, Help > About shows the text above, with "Addressing mode: Direct" for this build. Booted after the change, the release build (JIT on) and the debug build (JIT off) both reach the System 7 desktop under Xvfb. The guest-side board revision is not checked.
- **Released (2026-12-03).** `v2.0-RC1` was tagged on 2026-12-01. `v2.0` is tagged at `7fcf9488` and published as the Latest GitHub release.

### Gamepad support (`d3d603fe`)

The user chose the options below. The A/B/X/Y order and the 50% stick threshold were my assumptions, and the user did not object to them.

- **Target.** Mac keys only, sent through the same `ADBKeyDown`/`ADBKeyUp` path as the keyboard. Mouse is not a target. Guest software that reads a real ADB joystick does not see one.
- **Sticks and triggers.** A direction past half travel holds its bound key, and each direction binds separately. The keyboard has no analog input, so there is no other mapping.
- **Bindings.** Per controller, keyed by the SDL GUID, because each controller has its own layout. Stored as `gamepad <guid> <control> <keycode>` prefs entries, one per control. A controller with any saved entry uses exactly those entries, and unlisted controls are unbound.
- **Default layout.** Applies to a controller with no saved bindings. The D-pad sends the arrow keys. A, B, X and Y send Space, Return, Z and X, in that order.
- **Database.** `gamecontrollerdb.txt` from SDL_GameControllerDB (zlib). Lookup order: the `gamecontrollerdb` prefs path, then `$XDG_CONFIG_HOME/basilisk68k/`, the executable's directory, then `DATADIR`. A custom path that cannot be read prints a warning and the search continues.
- **Timing.** Remap changes apply on the next emulator start. The GUI-to-emulator RPC carries no prefs updates, so a live update would need a new method.
- **Focus loss.** SDL does not report gamepad releases while the window is in the background, so all held gamepad keys are released on `SDL_EVENT_WINDOW_FOCUS_LOST`.
- **Mac key overlap.** Keys held by a gamepad and by the keyboard share one Mac key state. A gamepad release can end a key still held on the keyboard. Accepted as is on 2026-12-02 (see Closed by decision).
- **Verified at runtime.** Under Xvfb, with an SDL virtual gamepad driven from a FIFO in a scratch copy of the source (the harness is not in the repository). The Key Caps desk accessory confirmed each default binding, each saved binding, the axis threshold at 16000 (no key) and 17000 (key), a shared Space key held until both sources release, a held key released on hot-unplug, and a reattached pad working again. Focus loss released a held key. Remap > Save Settings wrote the changed entry and kept 36 entries. A missing custom database path printed the warning, and an existing one loaded silently.
- **User report (2026-12-03).** The user tested a real controller and the database lookup fallbacks (config directory, executable directory, `DATADIR`); both work. Bindings remapped in the GUI are written as `gamepad` lines to the active prefs file, persist across restarts and apply in the emulator.

### Settings tab rename and `delay` pref removal (`3395fed8`)

The user answered two of the open decisions from `plan.md`.

- **"Memory/Misc" tab renamed to "System".** The user chose "Rename it to System". The tab label in `src/Unix/prefs_editor_imgui.cpp`, the `STR_SYSTEM_PANE_TITLE` string (was `STR_MEMORY_MISC_PANE_TITLE`, still 3600, used by nothing else) and the readme's speed limit line changed. The pane function was already `draw_system_pane`.
- **`delay` pref removed.** The user chose "Remove it". It slept N µs every 64k instructions, and only while the CPU speed limit was off. Removed: the prefs item, `DELAY_QUANTUM`, `delay_us` and `delay_insns` in `src/cpu_speed.cpp`, and `<unistd.h>` there (only `usleep` used it). With the limit off, the quantum is always `FREE_QUANTUM`. A prefs file that still has a `delay` line prints `WARNING: Unknown preferences keyword 'delay'` and loads normally.
- **Verified.** GCC 16.2.0: `build_release`, `build_debug` and a `-DENABLE_STANDALONE_GUI=ON` build give 0 warnings at the default warning level. As `macemutest` under Xvfb, with `delay 100` in the prefs: the warning above is printed, the settings window shows the "System" tab with RAM, model ID, CPU type, speed limit, hotkey, ROM and the three checkboxes. With the speed limit checked, Start boots System 7.6.1 to the desktop with the title "Basilisk68k - CPU limit: 68040 25 MHz". Ctrl+F12 removes the limit (title "Basilisk68k"). Special > Shut Down exits with code 0.

### Warning cleanup (`-Wall -Wextra`, `e58eaa73`)

The user wants the codebase "totally warning free". A first attempt at `-Wall -Wextra -Wshadow -Wconversion` was discarded unfinished. The user then chose `-Wall -Wextra` only, started again from `580d7dd7`.

- **Flags.** `src/Unix/CMakeLists.txt` adds `-Wall -Wextra` (and `-Wshadow` since 2026-12-05, see "`-Wshadow` added") per target to `build68k`, `gencpu`, `gencomp`, the generated-CPU object libraries, `basilisk68k` and `basilisk68kGUI`. Vendored libslirp (`bii_slirp`) keeps its upstream settings. `src/imgui` is untouched and compiles clean at this level.
- **`ENABLE_WERROR` (OFF).** By the user's choice, an opt-in switch adds `-Werror` to the same targets. It is off so a newer GCC with new warnings cannot break a normal build. Documented in `readme.md`.
- **Generated CPU code.** Fixed in the generators (`gencpu.c`, `gencomp.c`), not in their output. `cpuemu.cpp` and `compemu.cpp` have 0 warnings, and every object built from them is byte-identical to before.
- **Dead code deleted** after a whole-tree search, including `#if`-disabled code and generated sources (the user's rule: "delete the unused code, but be sure it's truly unused"):
  - `compemu_support.cpp`: `ru_fill`, `ru_fill_ea`, `regusage`, the `ru_set*` helpers, `may_trap`, `nextused`, `flush_keepflags`.
  - `newcpu.cpp`: `m68k_verify`, `verify_ea`, `regs_backup`, `backup_pointer`, `n_insns`, `n_spcinsns`.
  - `video_sdl3.cpp`: `is_fullscreen`.
  - Declarations with no definition or no caller: the FPU control-register accessors in `fpu/core.h` and `fast_scale` in `fpu/fpu_ieee.h`.
  - `build68k.c` `patbits` and `readcpu.cpp` `flaglive`/`flagdead`, plus unused locals across the JIT.
- **Kept, because another configuration uses them.** `fp_do_pow`/`fp_do_log1p` in `fpu/mathlib.cpp` (used when `FPU_USE_ISO_C99` is 0, and their guard now matches), `x86_fpucw` (now inside `#if USE_X86_FPUCW`), and variables used only in DEBUG builds or kept for a side effect (`[[maybe_unused]]`).
- **Unused parameters.** The 113 parameters that callback signatures require but the bodies don't use are marked `[[maybe_unused]]`. This changes no machine code.
- **Other fixes.** `[[fallthrough]]` on intended switch fall-throughs (Duff's device in `video_blit.h`, `scsi.cpp`, `tinyxml2.cpp`, `gencomp.c`), braces and indentation that matched what the code does, explicit casts on signed/unsigned comparisons that keep the old result, and `{}` initialisers.
- **Proof of no behaviour change.** Every object was compared with a baseline build. 8 of 146 differed, and each difference was explained:
  - the three generator tools;
  - `rpc_unix` and `prefs_unix`: loop and position variables now use the matching unsigned types, with the same results for every possible input (`prefs_unix`: paths shorter than 2 GB);
  - `compemu_support`: with inlining disabled, the only differences are a removed dead comparison and an equivalent instruction order.
- **Two real bugs, confirmed at runtime and fixed by the user's choice:**
  - `compiler_use_jit` (`compemu_support.cpp`): a negative `jitcachesize` passed the "less than 1 MB" check because of a signed/unsigned comparison, so the JIT came on with a 512 MB cache. The check now compares signed values, and the JIT is off for such values. Verified: `jitcachesize -1` gave a 512 MB executable mapping before and none after.
  - FMOVEM in the JIT FPU (`comp_fpp_opp`, `compemu_fpp.cpp`): `get_fp_ad` returns -1 for addressing modes the JIT cannot handle, but the result was stored in an unsigned variable, so `if (ad < 0)` never fired and -1 would be used as a JIT register number. The check now works and hands the instruction to the interpreter (`FAIL(1)`), as the same function does for its other unsupported cases. A System 7 boot under gdb with the JIT FPU compiled no FMOVEM, so the path was not exercised at runtime.
- **Verified.** GCC 16.2.0: `build_release`, `build_debug`, a `-DENABLE_STANDALONE_GUI=ON` build and that build with `-DENABLE_WERROR=ON` all give 0 warnings and 0 errors. `-Wall -Wextra` reaches all 114 project source files (the GUI build) and none of libslirp's 32. As `macemutest` under Xvfb, the release build with `jit true` and `jitfpu true` boots System 7.6.1 to the desktop with the default 8 MB translation cache, and Special > Shut Down exits cleanly.

### Upstream FPU rounding fixes and the JIT integer-store handoff (`c2ccd830`)

- **Upstream port.** Two kanjitalk755/macemu commits, applied with the paths rewritten from `BasiliskII/src` to `src`:
  - `34303ba6` replaces the fallback `fp_round_to_zero`/`fp_round_to_nearest` in `src/uae_cpu/fpu/mathlib.h`. Our x86-64 build uses these fallbacks (`FPU_USE_ISO_C99`). They were `(int)(x)` and `(int)((x)+0.5)`, so -1.0 became 0, -3.7 became -3, 2.5 became 3 instead of 2, and anything past 2^31 became -2147483648.
  - `8aec957b`, in `src/uae_cpu/fpu/fpu_ieee.cpp`: rounding to an integer sets FPSR INEX2 and accrued INEX when the value changes, and FINT keeps the full value instead of going through a 32-bit integer.
- **JIT handoff, by the user's choice.** In `put_fp_value` (`src/uae_cpu/compiler/compemu_fpp.cpp`), FMOVE to byte, word or long returns -1, so `comp_fpp_opp` hands the instruction to the interpreter (`FAIL(1)`). The native x87 store ignored the guest FPCR rounding mode and never set INEX2, so the same instruction gave different answers before and after the JIT compiled it. The JIT already did this for FINT, FINTRZ and all FPSR access.
- **Verified at runtime** with a 68k test app (12 conversions, each run once and then 2000 times, with FPSR read after each). Before the change, the interpreter and JIT were both wrong, and the JIT's last pass differed from its first (round-to-zero 3.7 gave 3, then 4). After the change, the interpreter, Quadra 900 + 68040 + JIT and IIci + 68030 + JIT all give: -1, -4, 2, 3, 3 (round-to-zero), 2 (word), -2 (memory), FINT 5e9 = 5e9, FINT 2.5 = 2.0, FINTRZ -3.7 = -3.0, with INEX2 and accrued INEX set exactly when the value changed. GCC 16.2.0 Release and Debug with `-DENABLE_WERROR=ON`: 0 warnings.
- **Left as before:**
  - Out-of-range conversions (1e10 to long) still give -2147483648, where a real 68881 gives 0x7fffffff and sets OPERR.
  - FINT of -0.4 gives +0.0, where real hardware gives -0.0.
  - The IEEE core never clears the FPSR exception byte per instruction, so INEX2 stays set until the guest clears FPSR. Upstream does the same.

### Mac model decides the CPU (`65c31791`)

The JIT never ran with the IIci ROM on a 68040, because that ROM enables the cache with 68030-style CACR bits that a 68040 ignores. The user chose to fuse the CPU to the model ID rather than change CACR handling ("We need to stick to real 68040 behavior, just do the model id fusing").

- `src/include/mac_model.h`: `ModelCPUType(modelid)` gives 3 (68030) for `modelid 5` (Mac IIci) and 4 (68040) for `modelid 14` (Quadra 900), else -1.
- `src/main.cpp`: for 32-bit clean ROMs, a listed model sets `CPUType` from the model and always enables the FPU; `cpu` and `fpu` are ignored. Unlisted model IDs and 24-bit Mac II ROMs still use `cpu`/`fpu` as before. The model ID is only written into 32-bit clean ROMs (`src/rom_patches.cpp:1031-1032`).
- Settings window, System tab: the CPU type menu is replaced by a read-only "CPU type" line. Choosing a model writes `modelid`, `cpu`, `fpu true` and snaps `cpuspeed` to that CPU's presets. There is no FPU checkbox: the IIci ROM with a 68030 and `fpu false` sat at 100% CPU on a black screen for 80 s (no FPU warning printed), and the full 68040 has the FPU built in.
- `prefs_items.cpp`: the `cpu` and `fpu` descriptions say they are ignored for model IDs 5 and 14.
- Not handled: the ROM file is still chosen separately, so `modelid 14` with the IIci ROM still runs a 68040 with the JIT off. The user declined a CACR change for this.
- Verified: Release, Debug and `-DENABLE_STANDALONE_GUI=ON` builds with `ENABLE_WERROR=ON`, 0 warnings. As `macemutest` under Xvfb with `cpulimit true`:
  - IIci ROM, `modelid 5`, `cpu 4`, `fpu false`: title "CPU limit: 68030 25 MHz", System 7.6.1 desktop, Special > Shut Down exits.
  - Q900 ROM, `modelid 14`, `cpu 3`, `fpu false`: title "CPU limit: 68040 25 MHz", desktop, Special > Shut Down exits.
  - Settings window with `modelid 5`, `cpu 4`, `fpu false`, `cpuspeed 40`: shows "68030 with FPU" and 40 MHz. Choosing Quadra 900 shows "68040 with FPU" and the speed menu lists 25/33/40 MHz. File > Save Settings wrote `modelid 14`, `cpu 4`, `fpu true`, `cpuspeed 40`.
  - JIT activity was not re-measured; IIci + 68030 compiled about 84,000 blocks in the earlier counter run.

### FPU: unnormalized extended operands no longer become NaN (`b5e615fa`)

MacBench 2.0 showed every score, including its built-in Quadra 630 baseline of 10.00, as "-NAN00". The user confirmed the kanjitalk755 build does the same. The pre-FPU-change commit `791e06f4` did too.

- **Cause, confirmed at runtime.** An instrumented build logged every FPU instruction that left a NaN in a register. The first real one was FMOVE.X at PC `0x04071108`, which loaded 200 in unnormalized form (`403e 0000 0000 0000 0000 00c8`: exponent set, integer bit clear). The 68881/68882 accepts this and normalizes it, and the 68040 does the same through its FPSP. The long-double build copied the bits straight into an x87 register, where it is an invalid operand ("unnormal"), so the next operation gave NaN.
- **Interpreter.** `normalize_extended_bits()` in `src/uae_cpu/fpu/fpu_ieee.cpp` runs in the `USE_LONG_DOUBLE` arm of both `make_extended` and `make_extended_no_normalize` (FMOVEM restore). It shifts unnormals into normalized form, gives a denormal when the exponent runs out and a signed zero for a zero mantissa, and sets the integer bit for exponent `0x7fff` so 68k infinities and NaNs stay infinities and NaNs on the x87.
- **JIT.** `src/uae_cpu/compiler/compemu_fpp.cpp` loaded .X operands and FMOVEM memory-to-FPU with `fldt`, which has the same problem. `get_fp_value` now returns -1 for .X memory operands, and FMOVEM memory-to-FPU always calls `FAIL(1)`, so both go to the interpreter.
- **Verified.** A standalone check of the helper: unnormal 200 and -200, a normal 100, unnormal zero (±0), 68k infinity without the integer bit (±inf), NaN, and unnormals that end as denormals all match the expected x87 values. Release build: 0 warnings. MacBench under the interpreter (IIci, 68030, 25 MHz limit): the Quadra 630 row reads 10.00 in every category and the Processor test scores 5.34. With the JIT on (default `jitfpu true`), the row also reads 10.00. That run used a copy of the MacBench disk whose desktop file the interpreter run had already rebuilt, because the JIT crashed during a desktop rebuild (not investigated).
- **Not fixed, found while tracing:**
  - `fp_do_isnan` (`src/uae_cpu/fpu/mathlib.h`) needs both mantissa words non-zero, so the x87 default NaN (`c000000000000000`) is not counted as NaN and FPSR condition codes can be wrong.
  - Packed decimal (`make_packed`, `extract_packed`) ignores the k-factor, misreads NaN/Inf encodings and drops the fourth exponent digit.
  - `make_extended_no_normalize` tests `wrd1 && 0x7fff0000` (logical, not bitwise) in its zero check.
- **Follow-up:** packed decimal is fixed, and the other two were not real bugs; see the TRAPV and packed decimal entry.

### JIT: block checksums catch reordered code (`5cf45aa7`)

With the JIT on and lazy flushing on (the default), the IIci (68030) crashed while the Finder rebuilt a disk's desktop file: "Illegal instruction: 03ff at 00000378", then endless "00e0 at 03fa343a", then a segfault. The user saw it on their machine and in the kanjitalk755 build, which shares the same code. A 68040 in the kanjitalk755 build did not crash. This was not introduced here, but fusing the IIci to a 68030 (`65c31791`) made it the normal setup.

- **Isolated:** `jitlazyflush false` and the JIT off both stopped the crash. `jitfpu false` did not, and `jitinline false` still flooded illegal instructions. Setting `SPCFLAG_JIT_EXEC_RETURN` after a lazy flush did not help. Treating every checksum check as a mismatch did.
- **Cause, confirmed at runtime.** After a lazy flush, a block is reused if `calc_checksum` (`src/uae_cpu/compiler/compemu_support.cpp`) gives the same two values as when it was compiled. They were a plain sum and an XOR of the 32-bit code words, which do not depend on word order. An instrumented build that kept a copy of each block's code bytes caught block `0x03fd4ae6` passing its check although `JSR $05BA(A5)` and `JSR $05B2(A5)` had swapped places. The stale translation called the wrong routines. The 68040 uses the same lazy flush (CINV/CPUSH also call `flush_icache`); its memory layout just did not hit a collision.
- **Fix:** both values now depend on order: `k1 = (k1 ^ w) * 0x01000193` and `k2 = rol(k2, 5) + w`. The user chose this over keeping a byte copy of every block. It can still collide in theory, but not on swapped or shifted words.
- **Verified.** A standalone check with the captured bytes: the old checksum gives the same values for both versions, the new one does not. Release build: 0 warnings. As `macemutest` under Xvfb, IIci ROM, `modelid 5`, JIT on with default settings, a fresh MacBench disk copy (forces a desktop rebuild): desktop with MacBench mounted after 150 s, no illegal instructions, Special > Shut Down exits.
- **Not changed:** code ranges longer than `MAX_CHECKSUM_LEN` (2048 bytes) or with a negative length still add nothing to the checksum. The instrumented run reported none.

### Model menu names the Quadra 650 (`7a523241`)

The user moved from the Quadra 900 ROM to the Quadra 650 ROM, which runs much faster here and passes MacBench. The Quadra 900 ROM waits about 4 s at the grey screen and MacBench reports a divide-by-zero with it; the user chose to drop it rather than chase those.

- **Change:** the model menu (`src/Unix/prefs_editor_imgui.cpp`) and the matching `STR_MODELID_5_LAB`/`STR_MODELID_14_LAB` strings (`src/user_strings.cpp`) read "Mac IICI (System 7.0+)" and "Quadra 650 (System 7.1+)". The readme names the IICI and Quadra 650.
- **Not changed:** the second entry is still `modelid 14`, so saved settings keep working, the CPU is still a 68040, and Gestalt still reports a Quadra 900.
- **Verified:** Release build, 0 warnings; both new names are in the binary.

### CPU speed limit calibrated against MacBench (`b0da99f4`)

The limiter's estimated rates ran the Mac about 2.4× too fast. The user measured MacBench 2.0 Processor scores at every preset (JIT off): 68040 with the Quadra 650 ROM 25/33/40 MHz = 17.92/23.74/28.79; 68030 with the IIci ROM 16/25/33/40 MHz = 3.30/5.21/6.92/8.39. Scores scaled linearly with the instruction rate.

- **Change:** each preset now has its own instruction rate (`src/include/cpu_speed.h`), so the score matches a real Mac at that clock. The user chose real-machine matching for the 68030 over one IIci-based rate, because the IIfx scores higher per MHz than the IIci.
  - 68040: 25 MHz 8.493M/s (Quadra 700, 7.61), 33 MHz 11.276M/s (Quadra 950, 10.14), 40 MHz 13.483M/s (Quadra 840AV, 12.13).
  - 68030: 16 MHz 1.590M/s (IIci scaled to 16 MHz, 1.31; MacBench ships no 16 MHz result), 25 MHz 2.459M/s (IIci, 2.05), 33 MHz 3.565M/s (PowerBook 150, 2.99), 40 MHz 5.483M/s (IIfx, 4.60).
  - 68000 and 68020 keep their old, uncalibrated rates.
- **Verified:** Release build, 0 warnings. As `macemutest` under Xvfb, Quadra 650 ROM, `modelid 14`, 68040 33 MHz, JIT off: MacBench Processor 10.17 (target 10.14). Special > Shut Down exits.
- **JIT on:** the user reports (2026-12-03) that scores with the JIT on are only very slightly slower than with it off, and that this is fine. Closed.
- **Not measured:** the other presets on our side. The 68030 16 MHz rate stays scaled from the IIci, and the 68000 and 68020 rates stay uncalibrated estimates; accepted.

### Audit items from the 2.0 bug sweep (`dc3eed1c`)

Four suspects from the bug sweep, each confirmed with ASan/UBSan or a crash before the fix and rerun after it. The tests call the real functions from small harnesses in an ASan/UBSan build, with a faked CD drive, SCSI transfer or launch path.

- **CD-ROM TOC (`SysCDReadTOC`, `src/Unix/sys_unix.cpp`):** the drive's track range was trusted. A drive reporting tracks 1–255 wrote past the 804-byte TOC. A drive reporting more than 99 tracks now gets no TOC, as bin/cue sheets with more than 99 tracks are already refused. 99 tracks fill exactly 804 bytes; 100 and 255 are refused.
- **SCSI buffer size (`try_buffer`, `src/Unix/Linux/scsi_linux.cpp`):** a transfer of `0xFFFFFFE0` bytes wrapped the 32-bit size, so a ~4 GB copy went into a small buffer. Sizes that do not fit 32 bits with the header and command are refused, and the SCSI buffer alert shows. `0xFFFFFFCF`, the largest that fits, is accepted with no overflow. The alert printed the `size_t` length with `%d`, which shows -32 for that request; it uses `%zu` now.
- **Standalone GUI path (`src/Unix/prefs_editor_imgui.cpp`):** a 5000-byte `argv[0]` overflowed the 4096-byte `g_app_path`. A path that does not fit now shows "Could not start … (File name too long)" and quits. A full path and a bare name still give `…/basilisk68k` and `basilisk68k`.
- **R15 in the instruction skipper (`ix86_skip_instruction`, `src/CrossPlatform/sigsegv.cpp`):** the bound check had a stray `- 1`, so a faulting load into R15 crashed while the same load into R14 was skipped. Both are skipped now. This only matters with `ignoresegv` on; ROM-write faults are stores and never reached the check.
- **Verified:** ASan/UBSan build and release build, 0 warnings. No guest boot; none of these paths run in a normal boot without a real CD drive, SCSI device, the standalone GUI or `ignoresegv`.

### Audit policy items from the 2.0 bug sweep (`e50d7c01`)

Five of the six policy items, fixed on the user's word. The sixth (guest pointers passed to drivers are not range-checked against Mac RAM) is left as it is by the user's choice. Each was confirmed before the fix: the extfs one in a booted guest, the others with harnesses in the ASan/UBSan build. The `TM_QUEUE` code is dead at compile time, so it had nothing to confirm.

- **`.` and `..` in the shared folder (`get_item_and_path`, `src/extfs.cpp`):** these are legal Mac names, but the host reads them as "this folder" and "the parent folder". Renaming a folder to `..` in the Finder gave "The name '..' is already taken": the name had reached the folder holding the shared folder, so a Mac program could reach files outside it with a path such as `Unix:..:file`. Any path part that is exactly `.` or `..` is now a bad name (`bdNamErr`). In the Finder the rename to `..` is refused and the old name comes back. Names such as `../escaped` were already safe: `/` becomes `:` on the host.
- **Long host paths (`add_path_component`, `src/Unix/extfs_unix.cpp`):** a path that did not fit 1024 bytes was cut short without an error. A 1007-character folder path plus "Secret File Is Here" became `…/Secret File Is `, a different name; at 1023 characters the name was dropped, so the path named the folder itself. It now returns false with `ENAMETOOLONG` and leaves the path alone, and every caller in `src/extfs.cpp` returns a bad name (`bdNamErr`). The shared-folder root path is checked the same way. The `.finf`/`.rsrc` cleanup on folder delete skips its `rmdir` if the path does not fit.
- **Image files growing (`Sys_write`, `src/Unix/sys_unix.cpp`):** a write past the end of a disk image file grew the file. A one-block write 1000 blocks past the end of an 800K image returned success and grew it from 819200 to 1331712 bytes. Writes to image files now stop at the end of the image data, as sparse bundles already do; the past-the-end write returns 0 and the file stays 819200 bytes, and the last block still writes. A short write makes the disk and floppy drivers report a write error. Devices and the other disk formats are unchanged.
- **`SysGetFileSize(NULL)` (`src/Unix/sys_unix.cpp`):** returned true (a size of 1) for no file. It returns 0 now.
- **Dead `TM_QUEUE` code (`src/timer.cpp`):** `enqueue_tm`/`dequeue_tm` did nothing with `TM_QUEUE` set to 0, and the disabled dequeue never moved along the queue, so turning it on would have hung. Removed with their three calls.
- **Shared folder's own Finder info (`open_finf`, `src/Unix/extfs_unix.cpp`):** found while testing the `..` fix, and fixed at the user's request. Finder info for an item lives in a `.finf` folder next to it, so the shared folder's own info (its window position and view) was written to a `.finf` folder in the folder above the share: `/tmp/share/.finf/inner` for a share at `/tmp/share/inner`. With the share path ending in `/`, the info could not be saved at all. It is now kept inside the share as `<share>/.finf/.finf`. The only Mac item with that name is the hidden helper folder itself. Info saved by older builds is not read: the shared folder's window opens at its default place once, and the old `.finf` file above the share can be deleted.
- **Verified:** ASan/UBSan build and release build, 0 warnings. Harnesses: path building refuses 1007 + 19 characters and 1022 + 2, accepts 1021 + 2 (exactly 1024 bytes) and short names, and leaves the path unchanged on refusal. As `macemutest` under Xvfb, IIci ROM, System 7, JIT off, shared folder on: New Folder, rename to `..` (refused, nothing on the host), rename to `renamed ok` (renamed on the host). Special > Shut Down exits. With a fresh share: moving and closing the Unix window wrote `inner/.finf/.finf` and nothing above the share; booted again with the share path ending in `/`, the window opened where it was left.

### `RmvTime` warning made debug-only (`7b3e2691`)

`WARNING: RmvTime(...): Descriptor not found` was printed once on every boot (all models and ROMs, one in each of about 60 test logs). It seemed to appear on quitting Space Cadet or at Shut Down only because stdout to a file is buffered until exit. Temporary logging of `InsTime`/`RmvTime`/`PrimeTime` on a plain System 7 boot (IIci ROM, JIT off) showed System 7 code installing a task with `InsTime`, never priming it, then calling `RmvTime` on it twice in a row. The second call finds no descriptor and does nothing, as `RmvTime` on a task that is not queued does on a real Mac. The message now goes through `D(bug(...))` in `src/timer.cpp`, so it only prints with `DEBUG` on. `PrimeTime`'s "Descriptor not found" stays a printed error: priming a task that was never installed is a guest bug.

### Timers use the monotonic clock (`ce01ad13`)

From the inherited TODO item "More accurate Time Manager". The only fault found: Time Manager wakeups, `Microseconds` and `GetTicks_usec` read the host wall clock (`CLOCK_REALTIME`), which network time sync or a manual date change can step. Confirmed with a harness that interposes `clock_gettime` and steps the wall clock back 10 s:
- A task primed for 200 ms fired after 10.20 s.
- The 60 Hz tick loop from `tick_func` gave 1 tick in 1 s instead of 61; the cursor and screen would freeze for as long as the step. The video redraw loop uses the same timer.
- `Microseconds` went from 0 to 18446744073699551680.

`timer_current_time` and `GetTicks_usec` (`src/Unix/timer_unix.cpp`) now use `CLOCK_MONOTONIC`, and `TimerInit` sets the timer thread's condition variable to the same clock (`src/timer.cpp`). Every `GetTicks_usec` user only measures intervals. The Mac's date and time of day (`TimerDateTime`, `time()`) still follow the wall clock.

- **Verified:** the same harness after the fix: the 200 ms task fires at 0.20 s, 61 ticks in 1 s, `Microseconds` 63. ASan/UBSan build and release build, 0 warnings. Release build as `macemutest` under Xvfb, IIci ROM, System 7, JIT on: boots to the desktop, the menu-bar clock shows the correct time, Special > Shut Down exits.

### Standalone GUI `--config` and slot ROM vendor strings (`894544c7`)

- **`--config` in `basilisk68kGUI`.** The standalone GUI ignored `--config`: only `main_unix` set `UserPrefsPath`. Confirmed with strace before the fix: `basilisk68kGUI --config /tmp/guicfg.prefs` opened only `~/.basilisk68k_prefs` and `~/.config/basilisk68k/prefs`, and created the latter. Start also launched `basilisk68k` without the path. Now the GUI's `main` takes `--config <file>` off the command line before `PrefsInit`, the same way `main_unix` does, and Start passes `--config <file>` on to `basilisk68k` (`execvp`, `src/Unix/prefs_editor_imgui.cpp`).
- **Slot ROM vendor and part number** (user request). The board's vendor ID was "Christian Bauer" and its part number "BasiliskII" (`src/slot_rom.cpp`). They are now "R.Shaklfrd-Claude" and "basilisk68k". Nothing looks these strings up. The offsets and the CRC are computed when the slot ROM is built, and it grows by 2 bytes, from 1350 to 1352 of the 4096-byte buffer (each string is padded to an even length: 16 → 18 and 12 → 12; the board name moved from Mac `0x407fac2` to `0x407fac0` on the IIci). The slot ROM overwrites the end of the Mac ROM, which on both ROMs is the ROM's own declaration data (IIci: 5094 bytes, Quadra 650: about 54 KB), so the extra bytes replace nothing else. Not changed: the Ethernet sResource name `Network_Ethernet_Apple_BasiliskII` and the video name `Display_Video_Apple_Basilisk`, which Mac OS may use to match drivers.
- **Verified:** release build and a `-DENABLE_STANDALONE_GUI=ON` build, 0 warnings. As `macemutest` under Xvfb with strace: `basilisk68kGUI --config /tmp/guicfg/test.prefs` read that file, saved to it on Start, and ran `basilisk68k --gui-connection … --config /tmp/guicfg/test.prefs`, which loaded it and used the XPRAM file beside it. No default prefs file was created. Slot ROM: IIci ROM (`modelid 5`) and Quadra 650 ROM (`modelid 14`), JIT on, both booted to the desktop. The gdb stub read the ROM at the desktop: "Basilisk68k Slot ROM", "R.Shaklfrd-Claude", "V2.0", "basilisk68k" and the build date; "Christian Bauer" is gone. Special > Shut Down exits on both.

### Frame buffer kept across mode switches (`2ce1c047`)

From the inherited TODO item "Fix the video mode switch to cope with a different `mac_frame_base`". That part was already handled: `switch_mode` (`src/video.cpp`) updates the slot's `minorBase`, the DCE, `csBaseAddr` and, without the Display Manager, `ScrnBase`, `CrsrBase` and the PixMap. The switch had a different fault. Each mode switch released the frame buffer and mapped it again at the same address with `MAP_FIXED` (`vm_acquire_framebuffer`, `src/SDL/video_sdl3.cpp`), sized for the new mode. The JIT's 8 MB translation cache is mapped right after the frame buffer, so a larger mode overwrote the start of it. Confirmed as `macemutest` under Xvfb, IIci ROM, System 7, JIT on, `displaycolordepth 8`: Monitors > Thousands crashed with a segmentation fault, and gdb showed the frame buffer mapping grown into the JIT cache with the crash PC inside the overwritten part. With the JIT off, or when starting at the desktop depth (the default, `displaycolordepth 0`, where the buffer starts at its largest), the switch worked, which is why the user could not reproduce it.

The frame buffer is now mapped once, sized for the largest mode in the mode list (built in `VideoInit` before the first map), and kept at the same address until `VideoExit`. A mode switch clears the part the new mode uses and reuses it. `vm_release_framebuffer` only restores read/write access, since VOSF may leave pages read-only. Cost: the largest mode's buffer for the whole run, about 1.2 MB for a 640x480 window.

- **Verified:** ASan/UBSan build and release build, no new warnings. Release build, JIT on, `displaycolordepth 8`: 256 → Thousands → Millions → 256, each redrawn, with the frame buffer and JIT cache mappings unchanged in `/proc/<pid>/maps`. ASan/UBSan build, JIT off, `displaycolordepth 8`: 256 → Thousands → Black & White → Thousands, no reports up to exit. Release build, JIT on, `displaycolordepth 0`: six boots, one of them switched to Thousands. Special > Shut Down exits on every run. A rare start-up crash seen during this testing also happens without the fix (see `plan.md`, "Observed, not investigated").

### Screen updated at the Mac VBL (`06a9a926`)

Suggested by the user as a video timing check.

- **Fault.** The Mac's 60 Hz interrupt comes from the tick thread every 16625 µs (60.15 Hz), and the emulation thread presents the screen inside it (`VideoInterrupt` → `present_sdl_video`). The check for changed 64×64 blocks (`update_display_static_bbox` / `update_display_static`) ran in the redraw thread every 16667 µs (60.00 Hz). In 256 colours and millions, the present copies the live Mac buffer, but only inside the rectangle from that thread's last check. In other depths, the pixels were converted at the check. A VBL with no check since the previous one presented nothing, so the frame repeated and the next jumped two. Changes made after the last check, outside its rectangle, appeared a frame late, mixing two frames. The clocks cross every 6.6 s, and timing jitter (including the speed limiter's 2 ms sleeps) gave bursts of about 30 bad VBLs at each crossing.
- **Confirmed** with a guest test app and a probe build. The app redraws on every Ticks change: 30 s of full-screen fills, then 30 s of a 32×32 square moving 4 px per tick. The probe compares a shadow of the host texture with the live Mac buffer at each present. Settings match the user's: Q650 ROM, `modelid 14`, 68040, `cpulimit` 40 MHz, JIT off, `frameskip 1`, 640×480.
  - 256 colours: in the full-screen phase, 75 of 1790 frames repeated, 75 skipped and 41 mixed. In the square phase, 163 of 1791 VBLs presented nothing.
  - Millions: 482 presents in the full-screen phase differed from the Mac buffer. In the square phase, 159 of 1791 VBLs presented nothing.
- **Fix.** `update_display_at_vbl` (`src/SDL/video_sdl3.cpp`) runs the check on the emulation thread in `VideoInterrupt`, just before the present, still honouring `frameskip`. The redraw thread keeps event handling, mouse ungrab, the full-screen quit and palette changes. A window expose now sets `force_full_update` for the next VBL instead of writing `the_buffer_copy` from the redraw thread. VOSF builds with VOSF in use are unchanged.
- **Cost.** The check now runs on the emulation thread. Per VBL (host microbenchmark of the same loop): 15–37 µs at 640×480, about 140 µs at 1152×870×32, and about 0.4 ms at 1920×1080×32 (2.4% of a frame). With the speed limit on it falls in the limiter's idle time.
- **Verified:** release build, 0 warnings. VOSF build: only its two known warnings. Probe build of this change, same test and settings:
  - 256 colours and millions: 0 empty presents, 0 presents differing from the Mac buffer, and every VBL showed the next frame in both phases. In millions the guest is still mid-fill at most VBLs, as on real hardware.
  - Thousands: 0 differing presents and an even frame step during the test.
  - A `displaycolordepth 1` boot ran and shut down cleanly.
  - Release build, 256 colours, Monitors control panel: Thousands → Black & White → 256, each redrawn correctly.
  - After covering the window with another X window and removing it, the screen was repainted; it differed from before only in the menu-bar clock.
  - Special > Shut Down exits on every run.

### Palette applied at the Mac VBL (`ef57a53b`)

Found while fixing `06a9a926`; fixed at the user's request.

- **Fault.** In 256 colours and fewer, the Mac sets colours with `set_palette` on the emulation thread, which edits `sdl_palette` in place. SDL 3.4 caches the colour table in the surface's blit map and rebuilds it only when `SDL_SetSurfacePalette` is called. That call (`update_palette`, via `handle_palette_changes`) ran in the redraw thread on its own 60.00 Hz clock, while the pixels go out at the Mac's 60.15 Hz VBL since `06a9a926`. So a VBL could show new pixels with the old colours.
- **Confirmed** with a guest app calling `SetEntries` every tick and a probe that logs, at each VBL after the present, the colour the Mac set for the pixel at (320,240) and the colour on screen there. Same settings as `06a9a926` (Q650 ROM, `modelid 14`, 68040, `cpulimit` 40 MHz, JIT off, `frameskip 1`, 640×480, 256 colours).
  - Palette only (one index's colour changed each tick): 111 of 1797 VBLs showed the previous colour.
  - Pixels and palette (fill with one of two indexes, then set its colour, each tick): 93 of 1796 VBLs showed a stale colour.
  - Both in bursts about every 400 ticks (6.6 s).
- **Fix.** Without VOSF, `update_display_at_vbl` calls `handle_palette_changes` before the changed-block check, inside the same `frameskip` gate, so colours and pixels go out together. The redraw thread still applies the palette when VOSF is in use. Gamma is a no-op under SDL3, so it is not involved.
- **Verified:** release build, 0 warnings. VOSF build: only its two known warnings. Probe build of this change, same test: 0 of 1797 and 0 of 1796 VBLs wrong, with the palette applied once per tick (3600 times). The end screenshot differs from the baseline run only in the menu-bar clock. Special > Shut Down exits on both runs. Lower depths use the same palette path; not run separately.

### VOSF build warnings (`e85036a6`)

The user pointed out that the code is meant to be warning-free. The `-DENABLE_VOSF=ON` build had 2 warnings since its re-run on 2026-12-03, which I recorded as "known" instead of fixing.

- `vosf_set_dirty_area` (`src/CrossPlatform/video_vosf.h`) lost its last callers when the SheepShaver code went in `7f5b16f5`. Removed with its prototype. `vosf_do_set_dirty_area` is still used and kept.
- `init_sdl_video`'s `pitch` is used only without VOSF, so it is marked `[[maybe_unused]]`.
- **Verified:** clean VOSF build with the standalone GUI (146 files), 0 warnings. Release build, 0 warnings. The VOSF `video_sdl3.cpp.o` disassembly is identical to the build before the change.

### CPU core fixes from fs-uae (`28d08822`)

The user asked me to compare our UAE 0.8 interpreter with the WinUAE-derived core in their fs-uae repo (`nerdistmonk/fs-uae`, `63151cf`) and port its fixes. Shifts, rotates, BCD and `get_disp_ea_020` already matched. The JIT runs all the instructions below through the interpreter (MULL is compiled only when no flags are needed), so the fixes cover it too.

- **DIVS.W and DIVS.L crash.** `0x80000000 / -1` (DIVS.W) and the 64-bit dividend `0x8000000000000000 / -1` (DIVS.L) divided on the host, which raised SIGFPE and killed the emulator. The quotient is now left as the dividend, so the existing overflow check sets V and the registers are unchanged (`gencpu.c` `i_DIVS`, `newcpu.cpp` `m68k_divl`).
- **CHK, CHK2 and TRAPcc stacked the wrong PC.** The frame's PC was the trapping instruction itself, so a handler that returns with RTE ran it again. They now advance the PC before the exception, as DIVU and TRAPV do. The format 2 frame's address field stays the instruction's address.
- **CHK2/CMP2 with wrapping bounds** (lower above upper) set C for values outside the wrapped range. Now only values between upper and lower are out of range, as in fs-uae. C uses `SET_CFLG_ALWAYS`, so the trap still works in the no-flags variants.
- **CAS2.** On success both values were stored at the first address; the second now goes to the second address. On failure the loaded values went to the update registers (Du1, Du2) instead of the compare registers (Dc1, Dc2). Dc1 is written first on the 68040, Dc2 first on the 020/030, which matters when they are the same register (separate generated functions per CPU level).
- **CAS.B and CAS.W** on failure replaced all of Dc with the sign-extended value; now only the low byte or word changes.
- **Bit fields on a data register** whose field runs past bit 0 lost the bits that wrap round to bit 31 (BFEXTU, BFEXTS, BFINS, BFCHG, BFCLR, BFSET, BFTST, BFFFO). The register is now rotated, as in fs-uae.
- **BFINS** set N and Z from the whole source register instead of the inserted field.
- **MULU.L and MULS.L** with a 32-bit result set N and Z from the 64-bit product; now from the 32 bits stored (both the 64-bit and the fallback paths of `m68k_mull`).
- **ROR by a register count of 32** shifted a 32-bit value by 32 (undefined behaviour; x86 happened to give the right answer). Masked as `ROL` was in `b25649f4`.
- **FRESTORE of a NULL frame** did nothing; on the chip it resets the FPU. It now calls `fpu_reset` in both FPU backends. The IEEE backend's reset sets FP0–FP7 to NaN; the UAE backend's reset never has, so it only clears FPCR, FPSR and FPIAR.
- **Build warnings** found while checking every configuration, not from this change: with `ENABLE_JIT_COMPILER=OFF`, unused `FlushCodeCache` parameters (`src/Unix/main_unix.cpp`) and an unused `m68k_execute_depth` (`newcpu.cpp`); with `FPE=uae`, four `-Wparentheses` warnings in `fpu_uae.cpp` (parentheses added, same meaning). With `WITH_BINCUE=ON`, `bincue.cpp` had two signed/unsigned comparisons (`skip` is now unsigned like `prestart`, and was already compared as unsigned), an unused `cur_track` that only debug output reads, and an empty `else` body when debug output is off. The last one, the "Binary file too short" check, is fixed in the next entry.
- **Not ported**, offered to the user: fs-uae's per-model values for flags the manuals call undefined (declined 2026-12-03, see `unimplemented.md`).
- **Confirmed and verified** with a guest test app run from Startup Items on a copy of `system7-fresh.img`. It checks 50 results, stores them in its A5 world, and the host reads them through `/proc/<pid>/mem`. The baseline (HEAD `efe43fda`) failed every item above: CHK, TRAPcc and CHK2 stacked the instruction's own address, CAS2 stored `0x22` at the first address and left the second unchanged, CAS.B gave `0xffffff99` for `0x12345699`, BFEXTU `{31:2}` of `0x80000001` gave 2 for 3, MULU.L `0x10000 * 0x10000` left Z clear, FRESTORE left FPCR at `0x30`, UBSan (`-fsanitize=shift-exponent`) reported the ROR shift, and DIVS.W and DIVS.L each ended the emulator with "Floating point exception" (separate runs). With the fixes, all 50 pass on the IIci (`modelid 5`, 68030), the Quadra 650 (`modelid 14`, 68040) with the JIT on and off, and, except the NaN check above, the `FPE=uae` build. No UBSan reports. Special > Shut Down exits on every run that did not crash. 0 warnings in the release, debug (`-O0`), JIT off, `FPE=uae` with JIT off, and VOSF + standalone GUI builds; the BIN/CUE build has only the warning fixed in the next entry.

### BIN/CUE short image check (`cc3a4e0c`)

- **Fault.** `LoadCueSheet` (`src/bincue.cpp`) works out the last track's length as the .bin file's frames minus the track's start. The result went into the unsigned `length` field before the "Binary file too short" check, so a negative length became about 4 billion and the check (`length < 0`) could never be true. The compiler removed it, with a `-Wtype-limits` warning. A cue sheet whose last track starts past the end of its .bin loaded as a valid CD.
- **Confirmed** under gdb (debug build, `WITH_BINCUE=ON`, no disks attached) with a 100-frame .bin whose second track starts at 00:10:00 (frame 750): the stored length was 4294966646, and `open_bincue` returned a handle.
- **Fix.** The length is computed in a signed `off_t` and checked before it is stored. A short image is now rejected like any other bad cue sheet.
- **Verified** under gdb: the short image's `open_bincue` returns NULL; a 1000-frame .bin with the same cue sheet loads, with a last-track length of 250.
- **Also fixed:** two `-Wsign-compare` warnings in `assert`s in `src/CrossPlatform/video_vosf.h` (`update_display_dga_vosf`), seen in a VOSF build with no build type (asserts are compiled out in Release). The comparisons were already unsigned; the cast makes it explicit. 0 warnings with `WITH_BINCUE`, `ENABLE_VOSF` and `ENABLE_STANDALONE_GUI` on, with no build type and with Release.

### TRAPV frame address and packed decimal (`94a14c5c`)

The user asked me to take the CPU leftovers (TRAPV, ROXR) and the three known FPU bugs from the FPU unnormal entry.

- **TRAPV** stacked the next instruction's address in the format 2 frame's address field; the 68020 manual gives the TRAPV itself. `gencpu.c` `i_TRAPV` now keeps the old PC, as TRAPcc does. The stacked PC is still the next instruction. The JIT runs TRAPV through the interpreter.
- **ROXR/ROXL**: no fault. The count is reduced before the shift, so the shift is always 0 to 31; a count of 32 gives the right value and flags, with no UBSan report.
- **`fp_do_isnan`**: no fault. `BRANCHES_ARE_EXPENSIVE` is always defined (`mathlib.h`), so the active code is the branchless test, which counts the x87 default NaN as NaN. The "both mantissa words" test is in the unused branch. 0/0 and an FMOVEM load of `7fff0000 c0000000 00000000` both set the FPSR NaN bit.
- **`wrd1 && 0x7fff0000`** in `make_extended_no_normalize` (FMOVEM loads): no visible fault. As written, the shortcut only caught `wrd1 == 0`; every other zero fell through to the bit copy, which gives the right signed zero. A plain `&` would have turned -0 into +0. The test is now `&`, and the shortcut keeps the sign, so results are unchanged.
- **Later:** the `snprintf` and `strtold` conversions below were replaced by a port of fs-uae's packed decimal code, which also sets INEX1/INEX2 and uses the FPCR rounding mode. See "FPU: SNaN stores, INEX1 and packed decimal" (`9a80759b`).
- **Packed decimal, FMOVE.P out** (`extract_packed`), now following Motorola's FPSP (`bindec.S`):
  - The k-factor was ignored (always 17 digits). k > 0 now gives k significant digits (17 and OPERR for k > 17); k <= 0 gives -k digits after the point, 1 to 17 digits. The digits come from glibc `snprintf`, which rounds exactly; `floor(log10 x)` for k <= 0 comes from the same with rounding toward zero.
  - Dynamic k-factor (`FMOVE.P FPn,<ea>{Dn}`, size 7) took an F-line trap. It now works, including `(An)+` and `-(An)`.
  - Exponents over 999 lost their fourth digit. It now goes in bits 15-12, with OPERR, as on the chip.
  - Inf and NaN gave garbage digits. They now give `7fff0000` with a zero mantissa (Inf) or the NaN's mantissa.
  - OPERR also sets the accrued IOP bit. INEX2 is not set for an inexact conversion, and the FPCR rounding mode is not used (always round to nearest), like the rest of this FPU.
- **Packed decimal, FMOVE.P in** (`make_packed`):
  - It read through a 64-bit `double`, so 17-digit values lost their last bits. It now uses `strtold`, rounded to nearest.
  - Inf, NaN and signed zero encodings were read as digits (Inf and NaN became 0). They are now handled as in the FPSP (`get_op.S`): exponent field `7fff` with a zero mantissa is Inf, otherwise a quiet NaN; a zero mantissa is a signed zero.
- **Confirmed and verified** with a second guest test app (72 results, same method as the CPU core fixes). The baseline (HEAD `090ea9d5`, UBSan `shift-exponent`) failed TRAPV's address, the FMOVE.X/FMOVEM.X -0 stores (fixed in the next entry) and 20 packed decimal checks: k = 3, -2 and 0, the dynamic k-factor (F-line trap), 2^4000 (exponent 1204 written as 204, no OPERR), Inf, NaN, OPERR for k = 20, 999.75 at k = 3 (`9.99E2` instead of `1.00E3`), the 17-digit and `1.5E-123` inputs (last 11 bits lost), and Inf, -Inf and NaN inputs. ROXR, ROXL and the NaN and zero checks passed. With the fix, everything passes except the two -0 stores, on the IIci (`modelid 5`) and on the Quadra 650 (`modelid 14`) with the JIT on and off. No UBSan reports. Special > Shut Down exits on every run.
- **Builds:** 0 warnings with VOSF + standalone GUI + BIN/CUE (no build type and Release), JIT off, `FPE=uae`, and `FPE=uae` with JIT off.
- **Not changed:** the `FPE=uae` core (used only with `FPE=uae` and the JIT off) has its own packed decimal code with the same faults and more (for example, -0 written as +0). The test fails 28 checks on it. It is not the default core.

### FPU signed zero and infinity results (`a222c0cf`)

Both found while testing packed decimal; the user asked me to fix them.

- **Signed zero.** The 68881 keeps the sign of zero, and its FPSR sets N with Z for -0.
  - `extract_extended` (`src/uae_cpu/fpu/fpu_ieee.cpp`) wrote every zero as +0, so FMOVE.X and FMOVEM.X stores of -0 lost the sign. It now writes `80000000 00000000 00000000`.
  - `make_extended` returned +0 for every zero, so FMOVE.X loads (and FMUL.X and the like from memory) of -0 became +0. It now keeps the sign. FMOVEM.X loads already did.
  - `get_fpccr` (`src/uae_cpu/fpu/flags.h`) never set N for a zero, so FTST, FMOVE and FNEG of -0 gave Z alone. It now sets N and Z.
  - `set_fpccr` turned an FPSR written with N and Z into a plain +0, so reading the FPSR back lost N. It now keeps -0.
  - Branch conditions (`fpp_cond`) treat Z as overriding N, as on the chip, so no FBcc, FScc, FDBcc or FTRAPcc result changes. NaN results still do not set N: the x87 default NaN is negative, where the 68881's is positive.
- **Infinity results.** `make_inf_positive` and `make_inf_negative` (`src/uae_cpu/fpu/mathlib.h`) set the exponent and mantissa fields but not the x87 integer bit, which kept whatever the register held before. FMUL, FSMUL and FDMUL of a denormal by an infinity write the infinity over the denormal, whose integer bit is clear, giving an x87 pseudo-infinity: FTST lost N for -Inf, and the next arithmetic gave NaN. The helpers now assign `HUGE_VALL`. In this (long-double) build they are used by FMUL, FSMUL and FDMUL only.
- **Confirmed and verified** with a third guest test app (27 results, same method). The baseline (HEAD `18c30cb9`, UBSan `shift-exponent`) failed 9 signed-zero checks (FMOVE.X and FMOVEM.X stores, FTST, FMOVE.X load, FNEG, FPSR read-back, packed and FMOVEM loads followed by an .X store) and 3 infinity checks (denormal times -Inf lost N; adding 1 to either product gave NaN). FMOVE.D of -0, FMOVE.X of +0 and FTST of +0 passed. With the fix, all of them pass, and so does the packed decimal app (72 of 72), on the IIci, on the Quadra 650 with the JIT on and off, and on the Release build. No UBSan reports. Special > Shut Down exits on every run. 0 warnings with VOSF + standalone GUI + BIN/CUE (no build type and Release), JIT off, and `FPE=uae` with JIT off.
- **Not changed:** FMOVE.X stored an infinity with the integer bit set (fixed in the next entry). The `FPE=uae` core is not changed.

### FPU infinity store (`85011018`)

Found while fixing the infinity helpers; the user asked me to fix it.

- **Bug.** FMOVE.X and FMOVEM.X stored an infinity as `7fff0000 80000000 00000000`, the x87 bits with the integer bit set. The 68881 stores `7fff0000 00000000 00000000`, as Motorola's FPSP does (`util.S`, `EXT_PINF`). Loads accept either form.
- **Fix.** `extract_extended` (`src/uae_cpu/fpu/fpu_ieee.cpp`) clears the mantissa of an infinity; the packed decimal store's own clearing is removed as redundant. The JIT's FMOVE.X store and both FMOVEM.X store loops (`src/uae_cpu/compiler/compemu_fpp.cpp`) write the x87 bits themselves, so `clear_ext_inf_integer_bit` clears the integer bit in the generated code (compare and `cmov`, no branch) when the exponent is `7fff` and the fraction is zero. NaNs are not touched.
- **Test method.** The JIT translates a block only after it has run 10 times (`optcount[0]`), so a guest test that runs once is interpreted even with the JIT on. The signed-zero test app now runs its checks 20 times and keeps the last pass. Earlier "JIT on" runs of the one-shot test apps therefore tested the interpreter; the paths they covered (TRAPV, packed decimal, .X and FMOVEM loads) fall back to the interpreter under the JIT anyway, and the looped signed-zero checks pass with the JIT too.
- **Confirmed and verified.** Four new checks: FMOVEM.X `(An)` store of +Inf, FMOVEM.X `-(An)` store of -Inf, and an FMOVE.X store of a quiet NaN that must keep its mantissa. The baseline (HEAD `b6ea094c`) failed all four infinity stores on the Quadra 650 with the JIT on (looped). With the fix, all infinity and NaN checks pass on the IIci, on the Quadra 650 with the JIT on and off (UBSan `shift-exponent` build), and on the Release build with the JIT on; the packed decimal app passes 72 of 72. No UBSan reports. Special > Shut Down exits on every run. 0 warnings with VOSF + standalone GUI + BIN/CUE (no build type and Release), JIT off, and `FPE=uae` with JIT off.
- **Not changed:** the JIT .X store padding word and the VOSF colour bug found during these runs (both fixed in the next entry). The looped JIT run still failed the FMOVE.X +0 padding check because of the first.

### JIT extended store padding and VOSF millions colours (`9b0546eb`)

Both found while testing the infinity store fix; the user asked me to fix them.

- **JIT padding bug.** An extended value in memory is 96 bits: 16 bits of sign and exponent, 16 bits of padding, then the 64-bit mantissa. The JIT's FMOVE.X store and both FMOVEM.X store loops (`src/uae_cpu/compiler/compemu_fpp.cpp`) wrote only the first 16 bits and left the padding as it was in memory; the interpreter writes zeros there. A store over `deadbeef` left `0000beef`. Present before this session's changes.
- **JIT padding fix.** The three paths now write the sign and exponent as the top half of a 32-bit value with the low 16 bits zero.
- **VOSF colour bug.** With `ENABLE_VOSF=ON` and the guest in millions of colours (the Quadra 650 default when the desktop is 24 or 32-bit), the screen lost blue and swapped red and green: white showed as yellow. The VOSF blitter (`Blit_RGB888_NBO`) already turns the Mac's big-endian pixels into host order, and `present_sdl_video` (`src/SDL/video_sdl3.cpp`) byte-swapped them again because `host_surface == guest_surface`, which is meant for the non-VOSF case, where the guest surface is the Mac's frame buffer. Upstream code, present since before the repository flatten. Builds without VOSF (the default) and lower depths were not affected.
- **VOSF colour fix.** The swap is skipped when VOSF is in use.
- **Confirmed and verified.** Two new checks in the looped signed-zero test app: FMOVEM.X `(An)` and `-(An)` stores of -0 over `deadbeef`. The baseline (HEAD `ab8fe194`) failed three padding checks on the Quadra 650 with the JIT on (FMOVE.X +0 gave `0000beef`, both FMOVEM stores `8000beef`). With the fix, the app passes every check on the IIci and on the Quadra 650 with the JIT on and off (UBSan `shift-exponent` build), and on the VOSF build on the Quadra 650 with the JIT on; the packed decimal app passes 72 of 72. No UBSan reports. The VOSF build in millions now shows a white menu bar and the grey desktop, and its screen matches the non-VOSF build pixel for pixel except the clock. Before the fix the menu bar was yellow (`255,255,0`). Special > Shut Down exits on every run. 0 warnings with VOSF + standalone GUI + BIN/CUE (no build type and Release), JIT off, and `FPE=uae` with JIT off.

### Old UAE FPU core removal (`c0f9dcc4`)

The user chose to remove it.

- **Why.** `fpu_uae.cpp` was used only when built with `FPE=uae` and the JIT off; the default and the JIT always used the IEEE core. It had none of this session's FPU fixes: it failed 28 packed decimal checks and lacked the signed zero and infinity fixes.
- **Removed.** `src/uae_cpu/fpu/fpu_uae.cpp` and `fpu_uae.h`; the `FPE` CMake option; the `FPU_UAE` branches in `core.h`, `flags.h`, `impl.h` and `types.h`; and the flag code only the old core used: the x86 native flags (`flags.cpp`, deleted, and its block in `flags.h`) and the generic flags. The IEEE core always uses lazy flags, as before. The float format probe still stops on non-IEEE hosts. A leftover `-DFPE=...` now only gets CMake's "Manually-specified variables were not used" warning. Also corrected the `fpu_ieee.h` header comments, which named `fpu_uae.h` and `fpu_uae.cpp`.
- **Verified.** Built the JIT on and JIT off configurations before and after: `config.h` is identical, and all 129 (JIT on) and 106 (JIT off) object files disassemble identically. The signed-zero app passes every check (38 of 38) on the IIci and on the Quadra 650 with the JIT on and off, and the packed decimal app passes 72 of 72 on the IIci and on the Quadra 650 with the JIT on. Special > Shut Down exits on every run. 0 warnings with JIT on, JIT off, and VOSF + standalone GUI + BIN/CUE (no build type and Release).

### FPU wrong-answer fixes from the bug hunt (`31d71e63`)

From the FPU bug hunt (`plan.md`). The user chose to fix the wrong results first and the FPSR status flags later. The CPU-core additions came from the user's fs-uae fork, so fs-uae is the reference where Motorola is vague. The FPU keeps host long double arithmetic.

- **Interpreter** (`src/uae_cpu/fpu/fpu_ieee.cpp`, `mathlib.h`, `fpu_ieee.h`):
  - **NaNs.** The default NaN is the 68k's positive `7fff0000 ffffffff ffffffff` (`make_nan`), not the x87's negative one. A NaN operand now passes through, quieted: the destination's NaN first, then the source's. Any other NaN result becomes the default NaN. FMOVEM.X loads keep NaN payloads.
  - **Denormals.** A 68k exponent of 0 scales the mantissa by 2^-16446, an x87 one by 2^-16445. Stores shift the mantissa left by one, which is exact. Loads shift it right, so an odd 68k denormal loses its last bit; ties round away from zero, so the smallest denormal stays nonzero (`fputest3` relies on that: denormal times -Inf must give -Inf).
  - **FMOD and FREM** compute the remainder with `fmodl`/`remainderl` and the low 7 quotient bits and sign exactly; 2^80 by 3 gives 1 with quotient 0x55. Invalid operands give the default NaN and quotient 0, as fs-uae does.
  - **FSGLMUL and FSGLDIV** round to a 24-bit significand but keep the full exponent range (2^100 * 2^100 no longer overflows). FSGLMUL first truncates both operands to 24 bits, as fs-uae does. Both round to nearest, like the other arithmetic, which ignores the FPCR mode for now.
  - **FMOVECR** uses fs-uae's 64-bit constant table with its per-mode rounding offsets, then rounds to single or double precision when the FPCR asks.
  - **FGETEXP and FGETMAN** of ±0 return ±0; of an infinity, the default NaN.
  - **FSCALE** of 2^16000 by 1000 gives infinity, and of 1 by -16500 gives zero, instead of wrapping the exponent.
  - **FCMP** of two infinities of the same sign gives Z (and N for -Inf), not NaN.
  - The 68040-only opcodes on a 68881/68882 still go to `op_illg`.
- **JIT** (`src/uae_cpu/compiler/compemu_fpp.cpp`, `codegen_x86.cpp`, `compemu_support.cpp`, `compemu.h`):
  - FMOVECR, FMOD, FSGLDIV and FSGLMUL go to the interpreter (`FAIL(1)`), like FREM and FSCALE already did. The JIT's own FMOVECR constants are removed.
  - The extended store fix-up (renamed `fix_ext_store_bits`) also shifts a denormal's mantissa left by one, without a branch (`cmov`).
  - FCMP uses a new native routine, `fcmp_result_rr`: it subtracts as before, and only when the result is a NaN from two equal operands (same-sign infinities) does it replace it with 1/src, a zero with the source's sign. It uses `fucomi`, which every x86-64 processor has; the JIT is built only for x86-64.
  - **Not changed then:** JIT arithmetic still gave the x87 default NaN and did not propagate the destination NaN (fixed in the next entry).
- **Confirmed and verified.**
  - Before changing code, every bug was confirmed in the guest with `fputest4`. Host checks matched every expected value; FMOD and FREM matched exact rational arithmetic on 3000 random cases.
  - `fputest4` gained three FCMP checks (-Inf with -Inf, a single-precision memory operand, and FP0 with itself) to cover the JIT routine's paths. Now 82 checks: 43 failures with the JIT off and 44 with it on, all in the deferred groups (status flags, integer conversion, rounding mode and precision, FINT -0.4, and JIT NaNs). Against the baseline no check went from pass to fail. IIci and Quadra 650 give identical results.
  - `cputest` 0 failures, the packed decimal app 72 of 72, and `fputest3` 0 failures, on the IIci with the JIT off and the Quadra 650 with the JIT on. The first `fputest3` run failed 10 checks because loads rounded the smallest denormal to zero; that was fixed by rounding ties away from zero.
  - Special > Shut Down exits on every run. One Quadra 650 JIT start-up crashed before the ROM loaded (the known start-up crash in `plan.md`); the retry passed.
  - 0 warnings with Release (JIT on), JIT off, and VOSF + standalone GUI + BIN/CUE (no build type and Release).

### JIT NaN handling (`da7b41e0`)

The user asked for it after the bug-hunt commit. The JIT does its FPU arithmetic natively on the x87, which picks a different default NaN and NaN operand from the 68k.

- **Bugs, confirmed in the guest first.** Six new `fputest4` checks, with expected values from the fs-uae SoftFloat oracle. With the JIT on (Quadra 650, before the fix) all six failed, and 50 checks failed against the interpreter's 45:
  - An invalid operation (0/0, sqrt(-1), inf-inf, 0*inf, sin(+inf)) gave the x87 default NaN `ffff0000 c0000000 0`, not the 68k's `7fff0000 ffffffff ffffffff`.
  - With two NaN operands (FADD, FMUL and the like) the x87 keeps the one with the larger mantissa; the 68k keeps the destination's.
  - FMOVE FPm,FPn of a signalling NaN did not quiet it.
  - FNEG (and FABS) changed a NaN's sign; the 68k and fs-uae leave a NaN alone.
  - e^-inf and 2^+inf gave a NaN instead of +0 and +inf: the JIT's 2^x sequence subtracts the rounded exponent from itself, which is inf-inf for an infinite source. Present before this session's changes.
- **Fix** (`src/uae_cpu/compiler/codegen_x86.cpp`, `compemu_support.cpp`, `compemu.h`, `compemu_fpp.cpp`). Native, in the generated code, using `fucomi` (every x86-64 processor has it):
  - FADD, FSUB, FMUL and FDIV first check whether either operand is a NaN. If so the result is the destination's NaN if it is one, else the source's, quieted. Otherwise they compute as before, and a NaN result is replaced with the 68k default NaN.
  - FSQRT, FSIN, FCOS, FLOG2, FETOX and FTWOTOX return a NaN source quieted, and replace any other NaN result with the default NaN. For FETOX and FTWOTOX a NaN result from a non-NaN source comes from an infinite source (or one that scales to infinity), so it becomes +inf for a positive source and +0 for a negative one.
  - FABS and FNEG return a NaN source quieted, sign unchanged. FMOVE from an FP register does the same (new `fmov_nan_rr`); memory sources were already right (the x87 quiets single and double NaNs on load; extended loads go to the interpreter).
  - FINTRZ is unchanged: `frndint` already keeps NaNs and cannot make one.
  - The non-NaN path costs one compare and a branch before the op and one after.
- **Verified.**
  - `fputest4`, now 88 checks: 45 failures with the JIT on (Quadra 650) and 45 with it off (IIci). The failing checks and their values are identical, except two status-only checks (76, 77) that already differed; all are in the deferred groups.
  - `cputest` 50 of 50, the packed decimal app 72 of 72, and `fputest3` 0 failures, on the Quadra 650 with the JIT on and the IIci with the JIT off.
  - Special > Shut Down exits on every run. 0 warnings with Release (JIT on), JIT off, and VOSF + standalone GUI + BIN/CUE (no build type and Release).
- **Found, not changed:** the x87 `fsin` and `fcos` leave arguments of 2^63 or more unreduced (already noted). fs-uae sets N for a negative NaN result (for example FABS of a negative NaN); our interpreter and JIT never did. Fixed later; see "FPU condition codes: N for negative NaNs".

### FPU wrong numbers: integer conversion, FINT -0, FPCR rounding (`e9a2ad1d`)

The user asked for the 12 `fputest4` checks that still gave a wrong number. Expected values are from the fs-uae SoftFloat oracle.

- **Bugs, confirmed in the guest** (`fputest4`, IIci JIT off and Quadra 650 JIT on, same values):
  - FMOVE to an integer did not saturate: 3e9 and +inf to .L gave `80000000`, 40000 to .W gave `9c40`, ±200 to .B gave `c8`/`38`. A quiet NaN to .L gave `80000000`, not the NaN's top mantissa bits `c1234567`.
  - FINT -0.4 (round to nearest) gave +0. The build uses mathlib.h's ISO C99 branch, so round-to-nearest is the generic `floor`-based one, which turns -1 + 1 into +0 (-0.5 too).
  - FADD, FSUB, FMUL, FDIV, FSQRT, FMOVE, FABS and FNEG ignored the FPCR rounding precision and mode: single and double precision kept 64 bits, 1/3 in RZ and -1/3 in RP rounded to nearest, and 1-1 in RM gave +0.
- **Fix:**
  - `fpu_ieee.cpp` `toint` takes the width: NaN gives the top bits of the quiet significand; out of range values and infinities saturate by sign (`7fffffff`/`80000000`, `7fff`/`8000`, `7f`/`80`).
  - `mathlib.h` generic round-to-nearest returns -0 for a negative value that rounds to zero.
  - `set_fpcr` (`rounding.h`) keeps `fpu.x87_cw_fpcr`: the x87 control word for the FPCR's precision and mode, or 0 for the default. `fpu_init` records the default in `fpu.x87_cw_default` (`core.h`).
  - Interpreter: those eight ops run under that control word when it is not 0 (`fpcr_rounded`; empty asm statements keep the op between the two `fldcw`s, checked in the disassembly). The x87 rounds the significand and keeps the extended exponent range, as the 68881 does. FMOVE, FABS and FNEG round by a multiply by 1.
  - JIT (`codegen_x86.cpp`): FADD, FSUB, FMUL, FDIV and FSQRT load the FPCR control word around the op if it is not 0; FMOVE, FABS and FNEG multiply by 1 under it. FMOVE from memory uses the new `fmov_round_rr`. In the default mode each costs a compare and a branch.
- **Verified.**
  - `fputest4`: 43 failures with the JIT off (IIci) and 43 with it on (Quadra 650), down from 45. All 12 values are right; checks 34 and 44 now pass. All 43 remaining failures have the right value and wrong status flags only (deferred group: OPERR for the integer cases, INEX2 for the rounding cases). The interpreter and JIT agree except checks 76 and 77, which already differed.
  - `cputest` 50 of 50, the packed decimal app 72 of 72, and `fputest3` 0 failures, on both configurations.
  - 0 warnings with Release (JIT on), JIT off, and VOSF + standalone GUI + BIN/CUE (no build type and Release).
- **Not changed (same bug class, outside the 12):** the transcendentals, FMOD, FREM, FSCALE, FGETEXP and FGETMAN still ignore FPCR precision and mode; FSGLMUL and FSGLDIV still round to nearest; the JIT's FSMOVE/FDMOVE still act as FMOVE. Hosts other than x86-64 still ignore the FPCR for arithmetic. Later: see "FPU rounding precision and mode" (`b5dd867a`), which fixed these apart from the extended-precision transcendentals (`unimplemented.md`, Quirks).

### FPU status flags (`c33e9687`)

The user approved fixing the 43 `fputest4` failures left after the wrong numbers, all right values with wrong FPSR exception flags. The rules follow fs-uae (`fpp.cpp`, its 68k SoftFloat), the source of the core's recent additions. Interpreter only (`fpu_ieee.cpp`, `fpu_ieee.h`).

- **Bugs, confirmed in the guest** (`fputest4`, IIci JIT off): no DZ, OPERR, OVFL, UNFL, SNAN or INEX2 on arithmetic, stores or FMOVECR; the exception byte never cleared; FMOVE to integer out of range or of a NaN without OPERR; FCMP/FTST wiped the quotient and accrued bytes; FBcc/FScc with a NaN never set BSUN. Found by the new checks: FLOGN 0 gave -inf without DZ, because glibc's `logl` raises it in the SSE MXCSR, not the x87 status word (confirmed with a host test).
- **Fix:**
  - Each FPU op clears the exception byte (not an illegal one) and sets it from the host's x87 status word and MXCSR, read after the op; the accrued byte is updated from it (IOP from BSUN, SNAN or OPERR; UNFL only with INEX2; INEX from OVFL or INEX2).
  - UNFL is raised for any result below 2^-16383, exact or not. OVFL gets INEX2 only if significand bits are lost, found by redoing the op on scaled operands (`overflow_exceptions`).
  - SNAN comes from the operands' raw bits, since loading a single or double through the host quiets the NaN. FMOVE.S/.D/.X/.P to memory raise SNAN, and .S/.D raise OVFL, UNFL and INEX2.
  - FMOVE to integer: NaN and out of range give OPERR only. FMOD/FREM: OPERR for an infinite dividend or zero divisor (quotient 0). FMOVECR: INEX2 for the constants fs-uae marks inexact, or when the precision rounds them. FSGLMUL/FSGLDIV: INEX2 when the 24-bit rounding changes the value. FCMP/FTST change only the condition codes. FBcc/FScc set BSUN and IOP for predicates 0x10-0x1f with a NaN.
- **Tests:** 9 new `fputest4` checks (97 in all), expected values from the oracle: FMOVE.S 1/3, FMOVE.S 2^200 (exact overflow), FMOVE.D 2^-1050 (exact tiny), FMOVE.S of a signalling NaN, FMOD 1,0, FLOGN 0, FCMP 1,2^-70, FMOVE.X of an exact denormal, and an FMUL overflow that loses bits.
- **Verified.**
  - `fputest4`: 0 failures with the JIT off (IIci). With the JIT on (Quadra 650), 30: checks 0-9, 13, 15, 17, 39-43, 76-78, 82, 83, 85, 88-91, 95 and 96, all ops the JIT compiles, which do not track flags.
  - `cputest` 50 of 50, the packed decimal app 72 of 72, and `fputest3` 0 failures, on both configurations.
  - 0 warnings with Release (JIT on), JIT off, and VOSF + standalone GUI + BIN/CUE (no build type and Release). The non-SSE i386 form of the flag helpers compiles warning-free with `-m32 -mno-sse`.
- **Not changed:** the JIT's flags (a question for the user; left as is, see `unimplemented.md`, Quirks); FPU exception traps (`get_fpcr`/`set_fpcr` drop the enable byte); FMOVE.S/.D to memory ignore the FPCR mode (fixed in `b5dd867a`); FMOVE.X to memory does not quiet an SNaN and INEX1 (both fixed later, see "FPU: SNaN stores, INEX1 and packed decimal"); FSGLMUL/FSGLDIV round to nearest (fixed in `b5dd867a`); exact tiny results of the 68040 FSxxx/FDxxx ops do not set UNFL (right since `b5dd867a`); the 68k denormal's extra low bit is lost on the host.

### FPU rounding precision and mode (`b5dd867a`)

The user chose "Do it the right way" for the rounding gaps found by `fputest5` (see `plan.md`). The rules follow fs-uae's 68k SoftFloat, the source of truth, checked with a host harness built against it.

- **Bugs, confirmed in the guest** (`fputest5`): 32 failures on the IIci, 46 on the Quadra 650 with the JIT off, 50 wrong values with the JIT on. The transcendentals, FMOD, FREM and FSCALE ignored the FPCR precision; FSGLMUL/FSGLDIV and FMOVE.S/.D to memory ignored the mode; single and double precision did not limit the exponent; the 68040 FSxxx/FDxxx ops rounded twice and ignored the mode, and the JIT compiled them as the extended ops.
- **Interpreter fix** (`fpu_ieee.cpp`):
  - New helpers round a long double to single or double in any mode, with the format's exponent range: overflow to infinity or the largest number by mode, and denormals rounded once. An op whose exact result a long double cannot hold is done twice, round-to-odd, so the final rounding is right (`odd_rounded`).
  - Every op uses them at FPCR single or double precision, the 68040 FSxxx/FDxxx ops at their own precision. The transcendentals round the library result to the FPCR format. FSGLMUL/FSGLDIV round to 24 bits in the FPCR mode with the extended exponent range; below 2^-16383 they round at a fixed scale and set UNFL, as fs-uae does. FMOVE.S/.D to memory convert in the FPCR mode.
  - The undefined FPCR precision (3) now means double, as in fs-uae (it meant extended) (`rounding.h`).
  - Checked against fs-uae's SoftFloat on 3,000,000 random cases (add, sub, mul, div, sqrt and move at single and double, FSGLMUL, FSGLDIV, all four modes): 0 differences in value or flags.
- **Aliasing fix found on the way** (`mathlib.h`): `fputest4`'s 0/0 and inf-inf gave the host's NaN instead of the 68k default NaN once the new code was in. GCC reordered a read of the register through the type-punned `fpu_*_shape` unions (`isnan`) past the store of the result, which strict aliasing allows; confirmed by `-fno-strict-aliasing` making it go away. The unions are now `__may_alias__`.
- **JIT fix** (`codegen_x86.cpp`, `compemu_fpp.cpp`, `compemu_support.cpp`, `compemu.h`):
  - The 68040 FSxxx/FDxxx ops are left to the interpreter (`FAIL(1)`), as they round to their own precision whatever the FPCR.
  - FMOVE.S/.D to memory store with the FPCR mode loaded (`fmovs_fpcr_mr`, `fmov_fpcr_mr`); register spills keep the plain store.
  - Results rounded under the FPCR control word (and the compiled FSIN, FCOS, FETOX, FTWOTOX, FLOG2) are stored to a float or double and reloaded at single or double precision, which limits the exponent range.
  - The jump over a compiled op to its NaN path is now a 32-bit jump. It measured 122 bytes with the new code, close to the 8-bit jump's 127-byte limit, which aborts the emulator when exceeded.
- **Verified** (Quadra 650 is `modelid 14`, `cpu 4`):
  - `fputest5`: IIci 1 failure, Quadra 650 JIT off 2, JIT on 21. The wrong values left are checks 37 and 55, the 2^-140 storage form (`unimplemented.md`, Quirks); the other 19 JIT failures are flags only. Same result on 5 JIT runs.
  - `cputest`, `fputest2`, `fputest3`, `fputest4`: 0 failures on the IIci and on the Quadra 650 with the JIT off; with the JIT on, 0 except `fputest4`'s 30 flag-only failures, identical to before.
  - 0 warnings with Release (JIT on), JIT off, and VOSF + standalone GUI + BIN/CUE (no build type and Release). The `-m32 -mno-sse` check was not rerun: the sandbox has no 32-bit headers, and the non-SSE code it covers is unchanged.
  - Harness flake, not from this change: in 3 of about 25 JIT runs the emulator segfaulted before reading the ROM (twice) or reached the desktop without starting the test app (once). The early segfault happened once before this work too (`fputest2`, JIT on). A rerun passes.

### JIT FPU: one rounding for single and double denormals (`e0c05946`)

`b5dd867a` left a JIT residual in `unimplemented.md`: at FPCR single or double precision, a denormal result could be rounded twice. The user asked why it was filed as unimplemented, and approved confirming it in the guest and fixing it.

- **Bug, confirmed in the guest:** 6 new `fputest5` checks (62 in all). FMUL, FDIV and FADD give an exact result just below a tie in the single or double denormal range; the result is stored with FMOVE.S/.D (exact) so the value is compared, not the register form. One rounding goes down (`00400001`, `00080000 00000001`, as fs-uae); the JIT gave `00400002` and `00080000 00000002`, rounding to 24 or 53 bits first and then to the denormal. The interpreter was already right.
- **Fix** (`codegen_x86.cpp`): at single or double precision FADD, FSUB, FMUL, FDIV and FSQRT run toward zero at extended precision; an inexact result (the x87 PE flag) gets its lowest bit set, then it is rounded once to the format in the FPCR's mode by storing it as a float or double. This is round-to-odd, the method the interpreter uses (`odd_rounded`). Extended precision is unchanged. The jump over a compiled binary op to its NaN path is now 32-bit, as the op grew.
- **Moved:** the extended-precision transcendentals not rounded in the FPCR mode were in the same `unimplemented.md` entry; they belong to the host long double quirk and are now part of it.
- **Verified:**
  - `fputest5` (Quadra 650, JIT on): the 6 new checks give the right values; the only wrong values left are checks 37 and 61 (the 2^-140 storage form); the other 25 failures are flags only. JIT off: Quadra 650 2, IIci 1 (the same storage form).
  - `cputest`, `fputest2`, `fputest3`: 0 failures in all three configurations. `fputest4`: 0 with the JIT off; with the JIT on, 30 flag-only failures, identical to before.
  - 0 warnings with Release (JIT on), JIT off, and VOSF + standalone GUI + BIN/CUE (no build type and Release).

### FPU condition codes: N for negative NaNs, FPSR write keeps N and I (`5e07ba43`)

fs-uae sets N from the sign of every result, NaNs included, and keeps the condition codes as written to the FPSR (with its JIT on, it rebuilds a signed NaN, zero or infinity, as we do). The user approved confirming the N item in the guest and fixing it, and then the infinity bit found on the way.

- **Bug, confirmed in the guest:** new app `fputest6` (19 checks; expected values from the fs-uae SoftFloat oracle). On the unchanged build (IIci), 12 failed, all in the condition codes; every value was right. 8 NaN results with the sign bit set (FMOVE, FADD, FNEG, FABS, FSIN, FSQRT, FTST, and an SNaN quieted by FMOVE) gave NaN without N; writing N+NaN to the FPSR read back without N (2); writing I or N+I read back without I (2).
- **Fix** (`fpu/flags.h`): `get_fpccr` adds N for a NaN with the sign bit set. `set_fpccr` makes a negative NaN for N+NaN, and an infinity of the right sign for I, which it used to leave out ("where is Infinity ?"). Branch conditions never use N when the NaN bit is set, so FBcc, FScc and FTRAPcc are unchanged. The JIT hands FPSR moves to the interpreter and stores every result where `get_fpccr` reads it, so it is fixed too.
- **Verified:**
  - `fputest6` with the N fix: IIci and Quadra 650 with the JIT off, only the 2 I checks failed. With the I fix too (Quadra 650, JIT on, which leaves FPSR moves to the interpreter): 1 failure, check 2 (FMOVE of an SNaN: the SNaN and IOP flags, which the JIT does not track; flags only).
  - Quadra 650, JIT off and on, with the N fix: `cputest`, `fputest2`, `fputest3` 0; `fputest4` 0 off, 30 flag-only on; `fputest5` 2 off, 27 on (the 2^-140 storage form plus 25 flag-only), all as before.
  - 0 warnings with Release (JIT on), JIT off, and VOSF + standalone GUI + BIN/CUE (no build type and Release).

### FPU: SNaN stores, INEX1 and packed decimal (`9a80759b`)

The user approved the batch of small FPU items: quieting an SNaN stored by FMOVE.X, UNFL for exact tiny FSxxx/FDxxx results, and INEX1. fs-uae stores a NaN quiet with FMOVE.X and FMOVE.P (`floatx80_to_floatx80`, `floatx80_to_floatdecimal`) and sets INEX1 when a packed decimal operand is not exact in extended precision (`floatdecimal_to_floatx80`); the packed conversion sets INEX1 alone, not INEX2.

- **Bugs, confirmed in the guest:** 10 new `fputest6` checks (29 in all; expected values from the fs-uae SoftFloat oracle, with `softfloat_decimal.cpp` added). On the unchanged build (Quadra 650, JIT off), 6 failed: FMOVE.X of two SNaNs and FMOVE.P of an SNaN stored them unquieted (3); FMOVE.P 0.1, FADD.P 0.1 and FMOVE.P 0.1 rounding toward zero did not set INEX1 (3).
- **Already right:** FSMUL, FDDIV and FSMOVE with an exact tiny result set UNFL alone, as fs-uae does; this came with the rounding work (`b5dd867a`). The checks compare the FPSR only, since fs-uae holds such a result in its unnormalized storage form (see `unimplemented.md`, Quirks).
- **Fix** (`fpu/fpu_ieee.cpp`, `fpu/fpu_ieee.h`): FMOVE.X and FMOVE.P to memory set the quiet bit of a NaN they store. `make_packed` clears the host's flags before `strtold` and reports whether it was inexact; `get_fp_value` passes that on, and the operation starts its exception byte with INEX1, so the accrued INEX follows. JIT (`compiler/compemu_fpp.cpp`): new `quiet_ext_store_nan`, after `fix_ext_store_bits` in the FMOVE.X store only (FMOVEM keeps NaNs as they are). The JIT already hands packed operands to the interpreter.
- **Packed rounding** (found on the way, fixed with the user's approval): the packed conversion rounded to nearest whatever the FPCR mode; fs-uae rounds in the FPCR mode. Check 25 (FMOVE.P 0.1 rounding toward zero) failed by its last bit. `make_packed` now sets the host's rounding to the FPCR mode around `strtold`.
- **Found:** fs-uae's packed conversion is not correctly rounded; it multiplies or divides by a rounded power of ten. A host comparison of 20000 random packed values in each mode, `strtold` against fs-uae's `floatdecimal_to_floatx80`: rounding to nearest, they differ in about 8% of the values with a decimal exponent up to 27 and 40% of the larger ones. In 400 sampled differences, `strtold` was the correctly rounded one every time. The real 68040 converts in Motorola's FPSP (`decbin.S`, `bindec.S`), also with rounded power-of-ten tables.
- **Port** (the user chose to match fs-uae): new `fpu/decimal.cpp`, included by `fpu_ieee.cpp`, ports fs-uae's `softfloat_decimal.cpp` (from the Previous emulator) with the SoftFloat 2a helpers it needs; it keeps SoftFloat's notice. `make_packed` and `extract_packed` call it in place of `strtold` and `snprintf`, in the FPCR rounding mode. Packed output now also sets INEX2 when inexact, as fs-uae does. Inf, NaN and zero are handled as before.
- **Port checked on the host** against fs-uae's own code: 9 million random packed inputs and 9 million random outputs (denormals and every k-factor included), all four rounding modes: 0 differences in the result, INEX1, INEX2 or OPERR.
- **`fputest2` expectations changed to fs-uae's:** FMOVE.P 0.125,{#0} is 0E0 (k <= 0 below the k-th place: `bindec.S` A7 sets ILOG to k), and 1.5E-123 in is 1 ulp below the exact value.
- **Departure from fs-uae (user approved):** fs-uae's output estimates the decimal exponent rounding to nearest (`getDecimalExponent`), and an estimate one too high is not caught when only one digit is wanted, so `FMOVE.P 0.6,{#1}` gave 1E0 instead of 6E-1 (and 6E5 gave 1E6). Of 200000 random values and k-factors, 2245 with k > 0 were wrong this way. Now as in `bindec.S`: A3 rounds the estimate down (`LOG2`, `LOG2UP1` for negatives, toward minus), A13 divides a result equal to 10^k by 10 and adds 1 to the exponent, and A8 clears INEX2 before each try. Host check, 3 x 3 million random values, k-factors and modes against an exact rational model: packed input matches fs-uae exactly; every output value that differs from fs-uae (about 10400 per 3 million, k = 1 to 3) is exactly rounded here and wrong in fs-uae. About 1100 more differ only in INEX2: fs-uae keeps it from a discarded try when the final result is exact.
- **`fputest2` slots 74-79:** `FMOVE.P 0.6,{#1}` is 6E-1 and 6E5 is 6E5. Before the fix the guest gave 1E0 and 1E6 (2 failures).
- **Verified** (Quadra 650):
  - Before the packed rounding fix: `fputest6` JIT off 1 failure (check 25); JIT on 4, check 25 and the SNAN flag of checks 2, 19 and 20 (the JIT does not track flags); the values of 19 and 20 are right, so the JIT store is quiet. JIT off and on: `cputest`, `fputest2`, `fputest3` 0; `fputest4` 0 off, 30 flag-only on; `fputest5` 2 off, 27 on. The failing checks are the same, line for line, as in the previous regression.
  - With the packed rounding fix: `fputest6` JIT off 0 failures, JIT on 3 (the flags of checks 2, 19 and 20); `fputest2` (packed decimal) JIT off 0. The other apps were not rerun for this one change to packed input.
  - With the port: JIT off and on, `fputest2` 0, `fputest3` 0; `fputest6` 0 off, 3 on (the flags of checks 2, 19 and 20, as before). These are the apps with packed operands; the others were not rerun for this change.
  - With the exponent fix: JIT off and on, `fputest2` 0, `fputest3` 0; `fputest6` 0 off, 3 on (the same flags).
  - 0 warnings with Release (JIT on), JIT off, and VOSF + standalone GUI + BIN/CUE (no build type and Release).

### CPU control registers, MMU instructions and RTE frames (`ab201fb7`)

A second comparison of our CPU core with fs-uae (`nerdistmonk/fs-uae`), covering exception frames, MOVEC, MOVES, MOVE16, CINV, CPUSH and the MMU instructions. Exception frames, trace, MOVE16, CINV and CPUSH already matched. The user approved fixing all seven differences found ("yes fix all 7").

- **68030 MMU instructions** (opcodes `F000`-`F03F`) were missing from `table68k`, so PMOVE, PTEST, PFLUSH and PLOAD raised a line F exception. They now follow fs-uae's non-MMU path (`mmu_op30` in `newcpu.cpp`): PMOVE reads and writes TC, SRP, CRP, MMUSR, TT0 and TT1, which are kept but not used, PTEST clears MMUSR, and invalid forms raise line F. The table entry is at our CPU level 2, so `mmu_op30` raises line F on the 68020 and 68040 and does the privilege check itself on the 68030. `m68k_reset` clears these registers. The JIT leaves the instruction to the interpreter (`gencomp.c`).
- **CACR** kept only the two instruction cache bits on the 68020 and 68030. It now uses fs-uae's masks: written with `0xf` (68020) or `0x3f1f` (68030), read back with `0x3` or `0x3313`, since the cache clear bits read as zero. The 68040 is unchanged.
- **CAAR** kept only its low byte; it now keeps all 32 bits, as fs-uae does.
- **RTE** accepted every frame format on every CPU. The 68020/030 now accept formats 0, 1, 2, 9, A and B and the 68040 formats 0, 1, 2, 3, 4 and 7; any other gives a format error. The 68040 gained format 4. RTE is now generated separately for the 68040 and the 68020/030 (`next_cpu_level`). The 68010 handler is unchanged.
- **68040 PTEST** left MMUSR at 0. It now sets the page address of the tested address, plus T and R when a transparent translation register matches (fs-uae's `fake_mmu_match_ttr`).
- **68040 MMU instructions** (PFLUSH, PTEST, `F500`-`F5FF`) ran in user mode; they are now privileged in `table68k`.
- **Confirmed and verified** with a new guest test app, `claude/cputest/cputest2.s` and `.py` (16 checks on the 68030, 17 on the 68040, built by `build.sh`). The baseline failed 5 checks on the IIci (`modelid 5`, 68030, JIT off) and 4 on the Quadra 650 (`modelid 14`, 68040) with the JIT on and off. With the fixes, all pass except one older bug found by the new checks: an unknown 68040 MMU opcode such as `F520` stacks its PC 2 bytes too far (fixed in the next entry). `cputest` (50) passes on the IIci and on the Quadra 650 with the JIT on and off, and `fputest2` (78) passes on the Quadra 650 with the JIT on. 0 warnings in the release and the three warning builds.

### Line F frame PC for unknown 68040 MMU opcodes (`03c2a7d6`)

- **Bug:** found by `cputest2`. `mmu_op` (`newcpu.cpp`) handles every `F5xx` opcode and runs after the PC has moved past the opcode word. For an opcode that is not PFLUSH or PTEST it called `op_illg`, so the line F frame held the address 2 bytes past the instruction, and a handler that returns would skip it. It now steps the PC back 2 bytes first, as fs-uae's `mmu_op` does.
- **Verified:** `cputest2` passes in full on the Quadra 650 with the JIT on and off (17 checks) and on the IIci (16). `cputest` passes on the Quadra 650 with the JIT on. 0 warnings in the release and the three warning builds.

### JIT start-up crash: block-info pools below 4 GB (`2e610882`)

- **Bug:** the rare start-up segfault (formerly in `plan.md`, "Observed, not investigated"). The JIT keeps a `blockinfo` per translated block in pools from `LazyBlockAllocator` (`src/uae_cpu/compiler/compemu_support.cpp`), which used `malloc`. Translated code addresses blockinfo fields with 32-bit absolute operands (`MEMRW` is `uae_u32`, `compemu.h:278`): the countdown `raw_sub_l_mi(&bi->count)` (line 6215) and the checksum stubs' `raw_mov_l_rm(&bi->pc_p)` (lines 5722 and 5728). glibc normally serves the pools from the `brk` heap, which sits below 4 GB in this non-PIE binary. When the heap cannot grow, because a 32-bit mapping (Mac RAM, JIT cache) lies right after it under address randomisation, glibc falls back to `mmap` above 4 GB. The address is then truncated and the code writes to or jumps through the wrong place. A core dump caught it: `subl $1` aimed at `0x06262710` while the pool was at `0x7f5806262710`. The pools now come from `vm_acquire(..., VM_MAP_DEFAULT | VM_MAP_32BIT)` (line 568) and are freed with `vm_release` (line 556), as fs-uae's ARM JIT does. fs-uae's x86-64 JIT allocates them without the flag because its `MEMRW` is pointer-sized.
- **Verified:** with `GLIBC_TUNABLES=glibc.malloc.mmap_threshold=4000`, which puts every pool above 4 GB, the old binary crashed in 3 of 3 JIT boots (Quadra 650, disk) and the new one in 0 of 5. Normal JIT boots: old 1 crash in 8, new 0 in 30. `cputest` (50) passes on the Quadra 650 with the JIT on. 0 warnings in the release and the three warning builds.
- **Not this bug:** a guest jump to an odd address crashes the JIT. `cache_tags` stores each line as a handler slot plus a blockinfo slot and assumes an even PC, so an odd PC jumps into blockinfo data. Found by the new `cputest3`; it goes away once odd jump targets raise an address error, as on real chips and in fs-uae.

### Illegal bit-op forms; BKPT, CALLM and RTM frame PC (`9dcb3f8f`)

- **Bugs** (third CPU comparison with fs-uae, confirmed by `cputest3`):
  - `src/uae_cpu/table68k` let BCHG, BCLR and BSET (immediate and register forms) take a PC-relative destination, and static BTST take an immediate operand. They now exclude PC16 and PC8r, and BTST `#n,#imm` excludes Immd. fs-uae's table has the same exclusions. BTST `Dn,(d16,PC)` and BTST `Dn,#imm` stay legal.
  - `src/uae_cpu/gencpu.c` stacked the address 2 bytes past BKPT, CALLM and RTM. BKPT now stacks its own address, as fs-uae does. fs-uae has CALLM and RTM only on the 68020, where its handler stacks PC+2; from the 68030 on they are not in its table, so the frame holds the instruction's address. The generated handler checks `CPUType` to do the same. The generated files now include `main.h` for `CPUType`.
- **New test:** `claude/cputest/cputest3` (built by `build.sh`, read by `cputest3.py`) checks the master stack bit, MOVEM pre-decrement with the base register in the list, trace across TRAP, T0 trace, odd JMP, and these illegal forms. MOVEC PCR is checked to stay illegal.
- **Verified:** `cputest3` on the IIci went from 15 bad to 9, and on the Quadra 650 (JIT off) from 14 to 8. The remaining failures are the five open CPU differences. With the JIT on, a copy with the odd JMP removed gives the same 8 on the Quadra 650. `cputest` and `cputest2` still pass on the IIci (JIT off) and the Quadra 650 (JIT on). 0 warnings in the release and the three warning builds. The 68020 CALLM/RTM path was checked in the generated code only: the test image runs Mac OS 7.6.1, which does not support the 68020, so it bombs at boot ("unimplemented trap") as a 68020 Mac II (model 6), with the old build too.

### MOVEM to -(An) with An in the list (`471211ae`)

- **Bug** (third CPU comparison, confirmed by `cputest3` slots 5 and 6): MOVEM to -(An) with An in the register list stored the initial An. On the 68020 and later it stores the initial An minus the operand size, and fs-uae's interpreter (`genmovemle`) does that from cpu level 2 on. The 68000 and 68010 store the initial An.
- **Fix:** `src/uae_cpu/gencpu.c` `genmovemle` stores `An - size` for An at cpu level 2 and up, and generates the old handler for levels 0 and 1. `src/uae_cpu/compiler/gencomp.c` `genmovemle` loads `srca - size` for An instead of the register; the JIT only runs on the 68020 and later. fs-uae's x86 JIT takes a separate path for this case that subtracts the size once per stored register, so with other address registers above An it stores less than its own interpreter does. We follow the interpreter.
- **New check:** slot 24, MOVEM.L A0-A2,-(A0), where A0 is stored after A2 and A1.
- **Verified:** all three MOVEM checks pass on the IIci and the Quadra 650 (JIT off) and on the Quadra 650 with the JIT on. `cputest3` is now at 7 bad (IIci) and 6 (Quadra 650); the JIT run uses a copy without the odd JMP and also gives 6. A build with only the interpreter change failed all three checks under the JIT, so the JIT really translates these MOVEMs. `cputest` and `cputest2` still pass on the IIci (JIT off) and the Quadra 650 (JIT on). 0 warnings in the release and the three warning builds.

### M bit kept across exceptions (`909d3874`)

- **Bug** (third CPU comparison, confirmed by `cputest3` slots 1 and 4): `Exception()` in `src/uae_cpu/newcpu.cpp` ended with `regs.t1 = regs.t0 = regs.m = 0`, so every exception cleared M while A7 still held the master stack pointer. The handler saw M clear, and the RTE back to M set made `MakeFromSR` save A7, the master stack pointer, as the interrupt stack pointer. fs-uae (`Exception_normal`) clears M only for an interrupt taken with M set, after it builds the frame on the master stack and before it switches to the interrupt stack for the throwaway frame. The 68020, 68030 and 68040 manuals describe the same.
- **Fix:** the end of `Exception()` clears only T1 and T0; the interrupt-with-M path clears M itself.
- **Verified:** the four master stack checks pass on the IIci and the Quadra 650 (JIT off), and on the Quadra 650 with the JIT on (copy without the odd JMP). `cputest3` is now at 5 bad (IIci) and 4 (Quadra 650, both modes), all from the three open items. `cputest` and `cputest2` still pass on the IIci (JIT off) and the Quadra 650 (JIT on). 0 warnings in the release and the three warning builds. The interrupt-with-M path is not exercised by a test; its end state is the same as before (M clear, A7 on the interrupt stack).

### Trace kept pending across TRAP before the 68040 (`b650fdc8`)

- **Bug** (third CPU comparison, confirmed by `cputest3` slot 7 on the IIci): `Exception()` in `src/uae_cpu/newcpu.cpp` always cleared `SPCFLAG_DOTRACE`, so with T1 set the trace pending from the TRAP itself was lost on the 68030, and the first trace came after the handler's first instruction. fs-uae (`exception_check_trace`) keeps the trace pending for exceptions 5, 6, 7 and 32-47 (divide by zero, CHK/CHK2, TRAPV/TRAPcc, TRAP #n) when T1 was set, below the 68040. The trace exception is then taken before the handler's first instruction, with the handler's address stacked.
- **Fix:** after clearing the trace flags, `Exception()` sets `SPCFLAG_DOTRACE` again in that case (`CPUType < 4`).
- **Verified:** slot 7 passes on the IIci with the JIT off and on (JIT on: copy without the odd JMP). The Quadra 650 is unchanged (the 68040 clears the trace) and still passes. `cputest3` is now at 4 bad on both, from the two open items. `cputest` and `cputest2` still pass on the IIci (JIT off) and the Quadra 650 (JIT on). 0 warnings in the release and the three warning builds.

### T0 trace as in fs-uae; the JIT interprets while tracing (`be351028`)

- **Bugs** (third CPU comparison, confirmed by `cputest3`):
  - `do_trace` in `src/uae_cpu/newcpu.cpp` guessed from the next opcode whether T0 should trace it. Its DBcc mask (`0xf0f0`/`0x5050`) also matched `SUBQ.W #8,(A0)`, which was traced (slot 9), and SR writes were missing, so ANDI to SR was not traced (slot 10).
  - New slots 25 and 26 count the traces over a subroutine run 50 times first. The interpreter gave 5 under T0, missing the ANDI to SR (fs-uae: 6). With the JIT on, compiled code was not traced at all: 2 under T0 and 7 under T1 (fs-uae: 6 and 11).
- **Fix**, following fs-uae:
  - `check_t0_trace()` arms the trace when T0 is set without T1 (68020 and later). The generated code (`gencpu.c`) calls it after taken JMP, JSR, RTS, RTD, RTR, BSR, Bcc and DBcc, before ORI, ANDI and EORI to SR and MOVE to SR, before ORI, ANDI and EORI to CCR on the 68020/030, and after NOP, MOVE to USP, MOVEC, CAS, CAS2, MOVES, PFLUSH, PTEST, CINV and CPUSH on the 68040 only. `fpuop_bcc` and `fpuop_dbcc` call it when they branch.
  - `MakeFromSR_T0()` (RTE, STOP and the word SR writes) arms the trace when T0 was set before and the SR write changes T1, T0, S, M or the mask.
  - `Exception()` keeps a T0 trace pending across exceptions 5-7 and 32-47 below the 68040, as for T1.
  - `do_trace` only records the traced instruction's address, and arms the trace for T1.
  - `m68k_do_compile_execute` (`compemu_support.cpp`) runs the interpreter while T0 or T1 is set. fs-uae also does this while M is set; we don't, since that is not part of this fix.
- **Verified:** slots 9, 10, 25 and 26 pass on the IIci and the Quadra 650 with the JIT off and on (JIT on: copy without the odd JMP). `cputest3` is now at 2 bad on both, both from the odd jump item. `cputest`, `cputest2`, `fputest2` and `fputest3` still pass on the IIci (JIT off) and the Quadra 650 (JIT on), and the Quadra 650 JIT counts for `fputest4`-`6` are unchanged (30, 27, 3). The generated handlers were checked: ORI to CCR has the check in the 68020/030 handler only. 0 warnings in the release and the three warning builds.

### Odd jump targets raise an address error (`42ea3ff9`)

- **Bug** (third CPU comparison, confirmed by `cputest3` slots 11 and 12): a jump to an odd address ran on, because `gencpu.c` never checked the target, and the address error frames `Exception()` built on the 68020 and later were a bogus format A. Under the JIT an odd target crashed the host, because the `cache_tags` lookup assumes an even PC.
- **Fix**, following fs-uae (68020 and later; the 68000 tables are not changed):
  - `Exception()` (`src/uae_cpu/newcpu.cpp`) builds a format 2 frame on the 68040 (fault address with bit 0 cleared) and a format B frame on the 68020/030 (SSW, fault address). New helpers `exception3_read_prefetch()` and `exception3_read_prefetch_68040bug()` raise it; the second stacks the SR from before the instruction, for RTR and RTE on the 68040.
  - `gencpu.c` checks the target of JMP, JSR, RTS, RTD, RTR, RTE, BSR, Bcc and DBcc, with fs-uae's per-CPU details: what is popped or pushed before the fault, which PC is stacked, and on the 68040 Bcc and DBcc check the displacement even when the branch is not taken. A separate 68040 handler is generated where they differ.
  - One deliberate difference: the 68040 RTE updates SR before saving the old SR for the frame. fs-uae reads `regs.sr` there, which may be stale.
  - JIT (`gencomp.c`, `compemu_support.cpp`; fs-uae has no JIT equivalent, so this design is ours): an odd constant displacement or target fails at compile time, so the interpreter runs that instruction. For dynamic targets (JMP, JSR, RTS, RTD) the compiled code changes nothing when the target is odd and leaves the PC one past the instruction. The end-of-block dispatch sees the odd PC and returns to `m68k_do_compile_execute`, which interprets the instruction to raise the error.
- **New tests:** `cputest3` checks JSR, RTS, RTD, RTR, RTE, BSR, BNE taken, BEQ not taken, DBF and JMP (d8,A0,D0) to odd targets, each run 20 times so the JIT compiles it: frame format, stacked PC, A7 change, fault address, and the stacked SR for RTR and RTE. A temporary trace confirmed the compiled path for JSR, RTS, RTD and JMP on both machines.
- **Verified:** `cputest3` 0 bad (64 checks on the IIci, 67 on the Quadra 650) with the JIT off and on. `cputest`, `cputest2`, `fputest2` and `fputest3` 0 bad on both machines with the JIT off and on; the Quadra 650 JIT counts for `fputest4`-`6` are unchanged (30, 27, 3). The user booted System 7.1 (IIci) and 7.5.3, 7.6.1 and 8.1 (Quadra 650) with QuickTime playback on the build before this change. 0 warnings in the release and the three warning builds.

### Quadra 650 label and start-up credit line (`e7454cb1`)

- **Change** (user request, 2026-12-04): the model menu (`src/Unix/prefs_editor_imgui.cpp`) and `STR_MODELID_14_LAB` (`src/user_strings.cpp`) read "Quadra 650 (System 7.5+)" instead of "(System 7.1+)". `STR_ABOUT_TEXT2`, printed only by the start-up line in `main_unix.cpp`, reads "by R.Shaklfrd-Claude" instead of "by Christian Bauer et al.". The About dialog's "© 1997-2008 Christian Bauer et al." copyright notice is unchanged.
- **Verified:** the release build prints "Basilisk68k V2.0 by R.Shaklfrd-Claude"; the release binary and `basilisk68kGUI` contain the new label. 0 warnings in the release and the three warning builds.

### 68000/68010 and real addressing removed (`548f5d7a`)

- **Decision** (user, 2026-12-04): drop the 68000/68010 and real addressing, keep banks addressing (the future MMU needs per-access translation, and fs-uae does not allow the JIT with the MMU). The user warned that this code has fooled earlier sessions into calling live code dead, so every removal below was traced first.
- **Why each part was dead or unwanted:**
  - Real addressing could never start: it maps Mac low memory at host address 0, and Linux refuses that for a normal user (`mmap_min_addr` 4096). Confirmed at runtime: `mmap(0, 0x2000, MAP_FIXED)` returned EPERM and the emulator crashed on the way out (`vm_release` in `QuitEmulator`).
  - CPUType 0 (68000) was set only for a Classic or Plus ROM, which `CheckROM()` accepted only in banks builds. CPUType 1 (68010) was never set. The Mac II (non-32-bit-clean) ROM case was already rejected by `CheckROM()`.
  - With the Classic ROM gone, `TwentyFourBitAddressing` was always false, so the 24-bit memory banks, the classic 512x342 video mode and the Classic 60 Hz start-up guard went too.
  - `USE_PREFETCH_BUFFER` was always 0; it only made `gencpu` emit an unused 68000 table.
- **Removed:**
  - `gencpu.c`: the 68000/68010 tables (`_3`, `_4`) and the prefetch table (`_5`), `using_prefetch`, `using_exception_3` and the `cpu_level` 0/1 branches. `gencomp.c`: the matching statics. table68k is unchanged: its level 0/1 annotations say when an instruction appeared, so base instructions, MOVEC and RTD keep them.
  - `newcpu.cpp`: table selection now picks 68040, 68020/030 with FPU, or 68020/030 without; `get_disp_ea_000`; the 68000 exception frame (`kludge_me_do`); the 68000 SR stack switch; the `CPUType >= 2` trace checks; MOVEC's 68010 case. `newcpu.h`: the prefetch buffer helpers and `fill_prefetch_*` (also their calls in `basilisk_glue.cpp` and `gdb_stub.cpp`).
  - `compemu_support.cpp`: the `_3`/`_4`/`_5` externs, the `CPUType < 2` JIT check, the 68000 table choice and real addressing's `get_n_addr` branch. The brief extension word code that was labelled "68000 version" is kept; every 68020+ uses it.
  - `rom_patches.cpp`: `patch_rom_classic`, the Classic case in `CheckROM()` and `PatchROM()`, and the two real addressing ROM patches. `rom_patches.h`: the 64K, Plus, Classic and II ROM version constants. The Gestalt model names and the `rsrc_patches.cpp` "Classic ROM, 6.0.x" patches are kept: one is data, the other is matched by byte pattern.
  - `main.cpp`: the per-ROM CPU switch; `VideoInit()` takes no argument. `memory.cpp`: `ram24`, `rom24` and `fram24` banks; `map_banks` no longer mirrors 24-bit addresses. `video_sdl3.cpp`: classic mode.
  - Real addressing everywhere: the CMake `real` option, the low-memory mapping and scratch memory in `main_unix.cpp`, `STR_LOW_MEM_MMAP_ERR`, the 32-bit `EthernetPacket` variant, and `REAL_ADDRESSING` from every `#if`.
  - `cpu_speed.h`: the 68000 speed entry. `prefs_items.cpp`: the `cpu` description reads "2 = 68020, 3 = 68030, 4 = 68040". In the settings window, an unlisted model with an old `cpu 0` or `cpu 1` now shows "68020", which is what already ran.
- **Banks build fixed:** it had not compiled since before the flatten (`ScratchMem` used without `USE_SCRATCHMEM_SUBTERFUGE`, a missing `rom_patches.h` include in `basilisk_glue.cpp`, and unused-parameter warnings in `memory.cpp`).
- **Size:** 29 source files, 266 lines added and 1136 removed. The generated `cpuemu.cpp` drops from 45662 to 39120 lines (250 functions).
- **Verified:**
  - Generated code against a snapshot taken before the change: `compemu.cpp`, `compstbl.cpp`, `comptbl.h`, `cpudefs.cpp`, `cpuemu_nf.cpp` and `cpustbl_nf.cpp` are byte-identical; in `cpuemu.cpp`, `cpustbl.cpp` and `cputbl.h` only lines were removed, tables 0-2 are identical, and every removed function ends in `_3` or `_4`.
  - `cputest` (50 checks), `cputest2` (16/17), `cputest3` (64/67), `fputest2` (78) and `fputest3` (38): 0 bad on the IIci and the Quadra 650 with the JIT off and on. `fputest4`-`6` on the Quadra 650 with the JIT: 30, 27 and 3 bad, unchanged. All guests shut down cleanly.
  - Banks build (`-DADDRESSING=banks`, JIT off): boots System 7, `cputest` 0 bad on the IIci and `cputest3` 0 bad on the Quadra 650.
  - 0 warnings in the release, the three warning builds and the banks build.

### FPU oracles and `tree2hfs.py` added to `claude/tools/` (`ce47217f`)

- These host tools were kept only in the session folder until now. The user said to add them (2026-12-04). Usage is in `plan.md`, Environment.
- `claude/tools/fpu-oracle/`: the sources of `oracle`, `oracle5`, `oracle6`, `oracle7`, `dh` and `rtest`, and `build.sh`, which builds fs-uae's SoftFloat objects and then the tools. Binaries and objects are not in the repo. Helpers that each tool copied but never called were removed, so the tools build with `-Wall -Wextra` and 0 warnings; fs-uae's own files are built with `-w`. `dh` now includes `decimal.cpp` from the repo instead of an absolute path, prints its usage when run without arguments, and its header explains that its `bad_out` count is the approved ILOG departure, not a fault.
- `claude/tools/tree2hfs.py`: unchanged.
- Verified: a clean build gives 0 warnings. `oracle`, `oracle5`, `oracle6`, `oracle7` and `rtest` print exactly what the session binaries printed; `dh` matches the original source on two seeds (300k each: `bad_in 0`, `bad_out` 1058 and 1041). `tree2hfs.py` copied a test tree with a folder, a plain file and a file with type, creator and resource fork; `hls` showed them right.

### Odd exception vectors raise an address error (`6435729e`)

- **Bug, confirmed in the guest:** `Exception()` (`src/uae_cpu/newcpu.cpp`) jumped to whatever address the vector held. With the TRAP #9 and divide-by-zero vectors pointing at an odd address, the code there ran, on the IIci and the Quadra 650. A first try of the test looked like an address error, but that came from the odd-offset branch the test had put at the odd address, which the odd-jump check from `42ea3ff9` caught. The landing was changed to a JMP with an even target, and then the odd address plainly ran. fs-uae (`Exception_normal`, 68020 and later) raises an address error instead.
- **Fix, as in fs-uae:** after the frame is built, an odd vector clears T1 and T0, sets an interrupt's new mask, and raises an address error on top of the first frame. The stacked PC is the same as the first frame's. The fault address is the vector's value, with bit 0 cleared on the 68040. On the 68020/030 the format B SSW gives function code 1 (data) instead of 2 (program), so it is 0x65 in supervisor mode; the odd-jump frames keep 2. Every exception reads its vector in this one place, the JIT included.
- **Double fault:** when the exception is itself a bus or address error (vector 2 or 3), fs-uae halts the CPU (`cpu_halt(CPU_HALT_DOUBLE_FAULT)`). A real 68k stops until reset. The user's choice (2026-12-04): print an error to the terminal and quit. The emulator prints `FATAL: CPU halted (double fault): the … vector holds the odd address …` and the register dump (`m68k_dumpstate`), then calls `QuitEmulator()`, like the other FATAL paths (exit status 0).
- **New test:** `claude/cputest/cputest4` (built by `build.sh`, read by `cputest4.py`) points the TRAP #9 and divide-by-zero vectors at an odd address. It checks the address error frame format, stacked PC, A7 change, fault address, stacked SR and (68030) SSW, and the format and PC of the frame underneath. The interrupt case is not tested.
- **Verified:** `cputest4` went from 18 bad (IIci) and 16 (Quadra 650) to 0 bad, with the JIT off and on, in the banks build (JIT off) and in the release build (Quadra 650, JIT on). `cputest3` 0 bad on both machines with the JIT off and on. `cputest` and `cputest2` 0 bad on both machines (JIT off), and `fputest6` 0 bad on the IIci (3 skipped). 0 warnings in the release, the banks build and the three warning builds. All guests shut down from the menu.
- **Double fault verified** with two throwaway apps, not kept in the repo because the emulator quits: an odd JMP with an odd address error vector, and an odd TRAP #9 vector with an odd address error vector. Each printed the FATAL line and the registers, and the emulator quit by itself, on the IIci (JIT off and on) and the Quadra 650 (JIT off and on). After this change, `cputest4` is still 0 bad on the IIci and the Quadra 650 (JIT on), `cputest3` 0 bad on the IIci, and the release and three warning builds give 0 warnings. `run.sh` cannot run these apps: it expects the emulator to keep running and waits out its timeouts.

### RAM size list stops at 512 MB (`b58b0104`)

- The "Mac OS RAM size" list in the settings window (`draw_system_pane`, `src/Unix/prefs_editor_imgui.cpp`) now offers 16 to 512 MB. The user's choice (2026-12-04): 512 MB is already far more than any 1994 Mac had. The "1024 MB" choice also gave only 1023 MB, because of the cap in `main_unix.cpp`.
- Typing a size into the box still works as before (4 to 1024 MB), and so does `ramsize` in the prefs file. A larger size is the user's own choice.
- Verified: the three warning-check builds give 0 warnings. Under Xvfb, the settings window's list shows 16, 32, 64, 128, 256 and 512 MB.

### `fputest6` on the 68030, and the banks build checked (`ce5fb268`)

- **Test app bug, confirmed in the guest:** `fputest6` crashed on the IIci (error type 3) with both the direct and the banks build. Its last three checks (FSMUL, FDDIV, FSMOVE) are 68040-only. On the 68882 they raise an F-line exception, as in fs-uae; the app's handler then returned to its continue address, which `fputest6` never sets, so it jumped to 0. The checks have run only on the Quadra 650 since `fputest6` grew to 29 checks (`9a80759b`). Like `fputest5`, they now run only when CPUFlag ($12F) is 4, and record 'SKIP' otherwise; `fputest6.py` reports them as skipped.
- **Baseline corrected:** the `plan.md` line said every app gives `bad 0` with the JIT off, but `fputest5` gives 1 on the IIci and 2 on the Quadra 650 (the 2^-140 storage form, see Closed by decision). With the JIT on, the IIci gives 30, 26 and 3 for `fputest4`, `5` and `6`, measured now for the first time; the values are right apart from check 37, and the rest are flags the JIT does not track.
- **Banks build:** with VOSF, the settings window and BINCUE on, it builds with 0 warnings. Every app, run one at a time, gives the same result as the direct build with the JIT off, on the IIci and the Quadra 650. Speed, sound, network and CD-ROM were not checked.
- Verified: `fputest6` IIci 0 bad (3 skipped) with the direct and banks builds; Quadra 650 JIT off 0, JIT on 3, none skipped. All guests shut down from the menu.

### Version 2.2 (`20b9019f`)

- The version is now 2.2 by the user's request (2026-12-04), for the CPU and FPU work since `v2.0`. `VERSION_MINOR` is 2 and `VERSION_STRING` reads "Basilisk68k V2.2 SDL3" (`src/include/version.h`; the string is not used by the code). `project(basilisk68k VERSION 2.2)` is in `src/Unix/CMakeLists.txt`.
- The banner, the About dialog and the slot ROM board revision ("V2.2", the same length as before) take the version from `VERSION_MAJOR` and `VERSION_MINOR`.
- Verified: `./build_release` and the three warning-check builds give 0 warnings; `--help` prints "Basilisk68k V2.2". The About dialog and the guest-side board revision are not checked.
- **Released (2026-12-04).** `v2.2` is tagged at `5f30c44e` and published as the Latest GitHub release.

### Host clipboard sharing restored (`0b59b0be`)

- **Bug, confirmed at runtime:** copy and paste between the Mac and Linux did nothing. The X11 `clip_unix.cpp` was deleted with the other X11 code in `9e0d344a`, and CMake built the stub `src/dummy/clip_dummy.cpp`. The Mac-side PutScrap and GetScrap patches (`rom_patches.cpp`, `emul_op.cpp`) were intact. Before the fix, `cliptest` gave GetScrap -102 (noScrapErr) and the Linux clipboard did not change, on Xorg and Wayland.
- **Fix:** the new `src/SDL/clip_sdl3.cpp` replaces the stub. SDL3 drives the X11 and Wayland clipboards. Text only, by the user's choice (2026-12-04), in both directions:
  - Mac to Linux: PutScrap 'TEXT' sets the host clipboard. Mac Roman becomes UTF-8 (Apple's ROMAN.TXT table, as Python's `mac_roman`) and CR becomes LF.
  - Linux to Mac: GetScrap 'TEXT' puts the host text on the Mac clipboard with ZeroScrap and PutScrap, run as a small 68k routine, as in the old X11 code. UTF-8 becomes Mac Roman, characters Mac Roman lacks become '?', LF becomes CR and CR LF one CR.
  - Change from the old X11 code: the host text is put on the Mac clipboard only when it differs from the last host text seen. A Mac copy, even a picture, is no longer overwritten by older host text at the next paste. The user approved this (2026-12-04): the most recent copy on either side wins.
  - `noclipconversion` maps characters 0x80-0xff as Latin-1 instead of Mac Roman, which matches the old X11 behaviour.
- **Verified:** `cliptest` 0 bad and the Linux clipboard check 0 bad on the IIci (JIT off) and the Quadra 650 (JIT on), each on Xvfb and headless sway. The release build and the three warning builds give 0 warnings. All guests shut down from the menu. Copy and paste by hand in real applications was not tested.

### Old semaphore fallback removed (`4c0abb31`)

- **Problem, confirmed with the real compile commands (`-H`):** `src/Unix/semaphore.h`, BasiliskII's fallback for systems without POSIX semaphores, sat on the include path ahead of glibc's, so `ether_unix.cpp` and `serial_unix.cpp` compiled against its 48-byte `sem_t` (a mutex and two counters) while calling glibc's `sem_init`, `sem_wait` and `sem_post`, which use a 32-byte `sem_t`. Its own code, `posix_sem.cpp`, was only built when `sem_init` was missing, which glibc never is. It worked only because 48 > 32 and nothing read the fields. No failure was seen; this was a latent fault. `timer_unix.cpp` was not affected (it idles on a condition variable).
- **Fix:** deleted `src/Unix/semaphore.h` and `src/Unix/posix_sem.cpp`, and the `BII_SEM_SOURCES` fallback in `src/Unix/CMakeLists.txt`. The `HAVE_SEM_INIT` and `posix4` checks were left for later; both are removed since (see "Old build checks removed" and "Unused timer fallbacks removed").
- **Verified:** both files now include `/usr/include/semaphore.h` (`-H`). The release build and the three warning builds give 0 warnings. IIci with `ether slirp`, under gdb with `dprintf` on glibc's semaphore calls: `sem_init` runs on `int_ack` (the Ethernet thread's semaphore) and succeeds, the Mac boots to the Finder and shuts down from the menu, and the process exits normally. `cputest` gives `bad 0`. Ethernet traffic (the `int_ack` post and wait) and the serial port's semaphores were not exercised: the serial ones are created only when a Mac program opens a port.

### Unbuilt source files removed (`e49bbdf7`)

- **Deleted:** `src/dummy/` (`clip_dummy.cpp`, `prefs_dummy.cpp`, `scsi_dummy.cpp`, `user_strings_dummy.cpp`, `xpram_dummy.cpp`), `src/SDL/xpram_sdl.cpp`, `src/SDL/prefs_sdl.cpp`, `src/pict.c`, `src/include/pict.h` and `src/uae_cpu/cpuopti.c`, about 1,150 lines. They were leftovers from BasiliskII's other platforms. Every function in the dummy files is also in a built file (`clip_sdl3.cpp`, `prefs_unix.cpp`, `scsi_linux.cpp`, `xpram_unix.cpp`, `user_strings_unix.cpp`). `clip_dummy.cpp` was the last one built, until `0b59b0be`. The comments in `gencpu.c`, `gencomp.c` and `codegen_x86.cpp` that name `cpuopti` are unchanged.
- **Verified before deleting:** `compile_commands.json` from six configurations (Release, Debug, JIT off, standalone GUI with VOSF and BIN/CUE, banks addressing with the standalone GUI, direct addressing) lists none of them, and no file, script or CMake list names or includes them.
- **Verified after deleting:** the release build, the three warning builds and a banks build give 0 warnings, and the release binary is byte-identical to the one built before the deletion (`cmp`).

### `strlcpy` fallback removed (`f623c78d`)

- **Change:** the one `strlcpy` call in the project (`src/Unix/sshpty.c`, copying the serial pty's device name in `pty_allocate`) is now `snprintf(namebuf, namebuflen, "%s", name)`, which every glibc has. Deleted `src/Unix/strlcpy.c` and `strlcpy.h`, the `strlcpy` function check in `src/Unix/CMakeLists.txt` and `HAVE_STRLCPY` in `config.h.cmake`. Deleting the fallback alone would have broken the build on glibc older than 2.38 (Debian 12, Ubuntu 22.04). The user's glibc is 2.44 (2026-12-04). libslirp's own `g_strlcpy` is separate and unchanged.
- **Verified:** the release build and the three warning builds give 0 warnings. A test program linked with the real `sshpty.c` (ASan and UBSan, 0 errors) calls `pty_allocate` with a 128-byte buffer, which gives the full name and matches `ttyname`, and with a 6-byte buffer, which gives `/dev/`, the same as `strlcpy`. The emulator's pty serial path (`seriala |command`) was not run: it opens only when a Mac program opens the serial port.

### Old build checks removed (`66c6db2b`)

- **Removed from `src/Unix/CMakeLists.txt` and `config.h.cmake`:** the `posix4` library check (Solaris), the `/dev/ptc` check (AIX; `HAVE_DEV_PTS_AND_PTC` was never read), the `socklen_t` check (glibc always has it), `HAVE_GCC30` (now `HAVE_X86_64 AND HAVE_GAS` for the JIT and the x86-64 defines), and the `SIGNAL_NEED_REINSTALL` and `SIGACTION_NEED_REINSTALL` probes with their test program `cmake/tests/signal_probe.cpp`. The reinstall call in `sigsegv.cpp`'s `sigsegv_handler` is gone: the handler is installed with `sigaction` and `SA_SIGINFO` only, and Linux resets a handler only with `SA_RESETHAND`. CMake already refuses non-Linux systems.
- **Kept after checking:** `loff_t` and `caddr_t` (used widely; `sysdeps.h` supplies them when the C library hides them). The big-endian checks were removed separately (see "Big-endian host support removed").
- **Verified:** before the change, the binaries and `config.h` of the release build and the three warning builds were saved. After it, all four builds give 0 warnings, and every binary (release; wb-1; wb-2 and its `basilisk68kGUI`; wb-3 and its GUI, compared after `strip`) is byte-identical to the saved one. `config.h` lost only lines that were `#undef`.

### Big-endian host support removed (`66c6db2b`)

- **Why:** CMake refused non-Linux systems but not big-endian Linux hosts (s390x, ppc64), so that code was reachable in theory but never built or tested. The readme already requires x86-64.
- **Code:** the `WORDS_BIGENDIAN` and `HOST_FLOAT_WORDS_BIG_ENDIAN` branches were removed with `unifdef -UWORDS_BIGENDIAN -UHOST_FLOAT_WORDS_BIG_ENDIAN`, which keeps exactly the branch the compiler already used, in `uae_cpu/fpu/mathlib.h` (IEEE bitfield layouts), `uae_cpu/fpu/fpu_ieee.cpp` (`extract_extended`, `make_double`, `extract_double`), `uae_cpu/memory.cpp` (`swap_words`), `Unix/sysdeps.h` (big-endian `do_get_mem_*`/`do_put_mem_*`) and `CrossPlatform/video_blit.cpp` (big-endian blitter variants and table entries). `unifdef` also removed the unrelated `#if 0 && defined(HAVE_ISNANL)`/`HAVE_ISINFL` blocks in `mathlib.h`; those were put back unchanged. The leftover `[BE]`/`[LE]` comments in `video_blit.cpp` were rewritten for a little-endian host.
- **CMake:** `test_big_endian` now only guards: configure stops with "Big-endian hosts are not supported." The float format probe must exit 0 (little-endian IEEE 754), otherwise configure stops; `FLOAT_BIG_ENDIAN` and `HOST_FLOAT_WORDS_BIG_ENDIAN` are gone, and so are both lines in `config.h.cmake`.
- **Verified:** all four builds give 0 warnings, and every binary (release; wb-1; wb-2 and its GUI; wb-3 and its GUI, compared after `strip`) is byte-identical to the one saved before the old-build-checks step, so the compiled program is unchanged. `config.h` lost only `#undef` lines. Configuring with an s390x cross compiler (temporarily installed, then removed) stops at the new guard; the x86-64 configure of the same tree succeeds. No source file mentions `WORDS_BIGENDIAN`, `HOST_FLOAT_WORDS_BIG_ENDIAN` or `FLOAT_BIG_ENDIAN` any more.

### Prefs mismatches fixed (`36942753`)

- **Removed from `prefs_items.cpp`:** `gammaramp`, `name_encoding` and `xpram`. Nothing read them (the old X11/SDL1 video, the macOS shared-folder code and the deleted `xpram_sdl.cpp` did). A prefs file that still has these lines prints "WARNING: Unknown preferences keyword" for each when loaded, and works otherwise; the lines are gone once the prefs are saved again. `name_encoding` is an integer, so every saved prefs file has it.
- **Added:** `hardcursor` (common list, after `init_grab`: never grab the mouse, overriding `init_grab` and click to grab) and `sdl_vsync` (platform list, after `sdlrender`: sets `SDL_HINT_RENDER_VSYNC` before the renderer is created). `video_sdl3.cpp` already read both, but they were not on any list, so a prefs line was rejected and they were always false. Both default to false, so behaviour is unchanged unless they are set. The prefs editor has a "VSync" checkbox on the Renderer row of the Audio/Video tab (it shares that row's "(next launch)" note, since the hint is read when the renderer is created) and "Never grab the mouse" at the top of the Mouse section of the Input tab.
- **Verified:** all four builds give 0 warnings. Runtime (System 7.6.1, IIci) with `init_grab true`, `hardcursor true`, `sdl_vsync true` and the three removed names: only the three removed names gave the unknown warning, gdb showed `SDL_SetHint(SDL_RENDER_VSYNC, 1)`, the window title had no "mouse grabbed" at start-up or after a left click in the window, and the click reached the Finder. Control run with `hardcursor false`: the title showed "mouse grabbed, middle-click to release" at start-up and middle-click released it. Both runs reached the Finder and shut down cleanly with Special > Shut Down. GUI (Xvfb): both checkboxes are shown where described; ticking them and choosing File > Save Settings wrote `sdl_vsync true` and `hardcursor true`, and dropped the old `name_encoding` line.

### Never-defined switches removed (`9377a721`)

- **Removed:** code behind switches that no build defines, checked with the compiler's own macro list (`-E -dM`) for every source file of the release build and the three warning builds. `USE_CPU_EMUL_SERVICES` (`main_unix.cpp`, `sysdeps.h`, `video_sdl3.cpp`, `cpu_speed.cpp`): the old ticks-from-the-CPU-loop mode; the 60Hz tick and XPRAM watchdog run on POSIX threads, as before. `VIDEO_CHROMAKEY` (`video_sdl3.cpp`): a transparent borderless window mode, with its `DISPLAY_CHROMAKEY` display type and the declarations of `make_window_transparent` and `set_mouse_ignore`, which were defined nowhere. `USE_VHANGUP` (`sshpty.c`). `HAVE_VM_WRITE_WATCH` (`vm_alloc.cpp`; the guards only, the code under `#ifndef` stays). `NO_STD_NAMESPACE` (`ether_unix.cpp`, `disk.cpp`, `ether.cpp`, `sigsegv.cpp`, `cdrom.cpp`, `sony.cpp`, `audio.h`, `video.h`; the guards only, the `using std::` lines stay).
- **Kept after checking:** `CDROM_LOCKDOOR`. The survey listed it as never defined, but it is a real Linux ioctl from `<linux/cdrom.h>`, and `sys_unix.cpp` uses it to lock and unlock the CD drive door. `TEST_VOSF_PERFORMANCE` is only in `video_vosf.h` and goes with the VOSF removal.
- **Verified:** all four builds give 0 warnings. Before the `video_sdl3.cpp` leftovers were removed, every binary was byte-identical to the saved one, apart from two `assert()` line numbers in the wb-3 (`-g -O2`) build, whose asserts are live: removing the two `NO_STD_NAMESPACE` lines moved the asserts in `ether.cpp` and `cdrom.cpp` up by two lines (traced with `addr2line` and `objdump`). Removing `DISPLAY_CHROMAKEY` changed one test in `VideoInit` from "fullscreen or chromakey" to "fullscreen"; a disassembly diff of `video_sdl3.o` against the last commit showed no other instruction change, only the same code reordered. Runtime (System 7.6.1, IIci): windowed (`win/640/480`) and fullscreen (`dga/640/480`) both reached the Finder with a correct screen and shut down cleanly with Special > Shut Down. `cputest`: `bad 0`.

### VOSF removed (`ea5c8c91`)

- **Why:** VOSF ("video on SEGV signals") was an optional way to track screen changes by write-protecting the frame buffer and catching the faults. It was off by default and the user does not build with it (2026-12-04).
- **Removed:** `src/CrossPlatform/video_vosf.h`; the `ENABLE_VOSF` code in `video_sdl3.cpp`, `main_unix.cpp` (the screen-fault call in `sigsegv_handler`) and `video_blit.cpp` (its 32-bit blitter table entry), removed with `unifdef -UENABLE_VOSF`, which keeps the branch normal builds already used; `video_sdl3.cpp`'s `use_vosf`, which was always false without VOSF, with its `if (!use_vosf)` wrappers, the empty `SDL_VIDEO_LOCK_VOSF_SURFACE` macro and the VOSF comments; the `ENABLE_VOSF` CMake option, `ENABLE_VOSF_ACTIVE` and the `config.h` line; the `STR_VOSF_INIT_ERR` message; and the readme mention. The never-defined `TEST_VOSF_PERFORMANCE` went with `video_vosf.h`. A configure that still passes `-DENABLE_VOSF=ON` works; CMake notes that the variable is unused.
- **Kept and renamed:** CMake's `CAN_VOSF` is now `CAN_SIGSEGV_RECOVERY`. It is set when the SIGSEGV recovery probe passes, and `fastest` addressing still needs it to choose direct addressing. `vm_release_framebuffer` still makes the frame buffer mapping readable and writable, as before.
- **Verified:** wb-2 and wb-3 now build without VOSF (the warning-build notes are updated). Baselines were built from the previous commit: the release, wb-1, and copies of wb-2 and wb-3 with `ENABLE_VOSF=OFF`. With the code removed but the message kept, all six binaries were byte-identical to them (wb-3 after `strip`), and `config.h` lost only `/* #undef ENABLE_VOSF */`. Removing the message renumbers the Unix messages after it by one; a disassembly diff of every changed object showed only those numbers changing by one. A test program built with ASan and UBSan against the real string files found every message number unique, with the right text (0 errors). All four builds give 0 warnings. Runtime (System 7.6.1, IIci): reached the Finder and shut down cleanly with Special > Shut Down. `cputest`: `bad 0`.

### x86-64 required, unused FPU formats removed (`723a5909`)

- **Why:** the user asked to make x86-64 a hard requirement (2026-12-04). The FPU keeps 68881/68882 values in the host `long double`, which holds the same 80-bit extended format only on x86. Other hosts would have fallen back to the 12-byte (32-bit x86), 128-bit quad or plain `double` forms, none of which were built or tested.
- **Added:** `src/Unix/CMakeLists.txt` stops at configure time unless the processor is x86_64 (or amd64) and pointers are 8 bytes. `fpu/types.h` has an `#error` if `long double` is not the 16-byte x86-64 form, so a build with a hand-made toolchain also stops.
- **Removed:** the 12-byte, quad and plain-double register types in `fpu/types.h`, and the `USE_LONG_DOUBLE` and `USE_QUAD_DOUBLE` switches, with `unifdef -DUSE_LONG_DOUBLE=1 -UUSE_QUAD_DOUBLE` on `fpu/mathlib.h`, `fpu/fpu_ieee.cpp` and `compiler/compemu_support.cpp`; the unrelated `#if 0 && defined(HAVE_ISNANL)` and `HAVE_ISINFL` blocks that `unifdef` also strips were put back. `fpu/core.h` now tests only `X86_64_ASSEMBLY`. The long double code that every build used is unchanged.
- **Verified:** against binaries built from `ea5c8c91`, the release, wb-1, both wb-2 binaries and the stripped wb-3 GUI binary are byte-identical. The stripped wb-3 `basilisk68k` differs in 2 bytes, the `__LINE__` of two `assert()` calls in `compemu_support.cpp` (`init_comp` and `alloc_code`), each 12 lower, the 12 lines removed above them (checked with `addr2line`). `config.h` is unchanged. All four builds give 0 warnings. Configuring with `gcc -m32` stops with "Only x86-64 hosts are supported (… x86_64, pointer size 4 bytes)", and an aarch64 cross toolchain with "(… aarch64, pointer size 8 bytes)"; the native configure works. Runtime (System 7.6.1, IIci): reached the Finder and shut down cleanly with Special > Shut Down. `cputest`, `fputest2`, `3`, `4` and `6`: `bad 0`; `fputest5`: 1 (check 37, the known 2^-140 storage form), the same as the previous commit's binary.

### Other-processor checks removed (`723a5909`)

- **Why:** with x86-64 required, the user agreed to remove the checks for other processors (2026-12-04).
- **Removed:** with `unifdef -D__x86_64__ -DSIZEOF_VOID_P=8`: the `x86_64`/`__x86_64__` tests in `sigsegv.cpp` (the Linux context registers, the instruction skipper and its self-test; the skipper's no-REX fallback for 32-bit x86), `codegen_x86.cpp` (R8-R15, the NOP filler, the LAHF flag method, the CMOV check), `compemu.h` and `compemu_support.cpp` (two "x86-64 only" `#error`s; a non-x86-64 build already stops in CMake and `fpu/types.h`, which every build compiles), and `sysdeps.h`; the 32-bit `uintptr` choice in `sysdeps.h` and the `SIZEOF_VOID_P == 8` wrapper around `sign_extend_32_rr`. In `sysdeps.h`, the two generic byte-order fallbacks and the plain C byteswaps, and with them `CPU_CAN_ACCESS_UNALIGNED` and `HAVE_OPTIMIZED_BYTESWAP_16`/`_32`, which nothing else read. In CMake, `HAVE_X86_64`: the JIT and `X86_64_ASSEMBLY`/`OPTIMIZED_FLAGS` now need only `HAVE_GAS`, and `UNALIGNED_PROFITABLE` is gone with the alignment code it skipped in `video_blit.h`. The now unreachable `return true;` after the skipper self-test is removed too.
- **Kept:** the guards in CMake and `fpu/types.h`; `X86_64_ASSEMBLY` and `HAVE_GAS` (an assembler check, not a processor one); `HAVE_GET_WORD_UNSWAPPED`, which is always defined but is also written into the generated CPU code by `gencpu.c` and `gencomp.c`; the `SIZEOF_INT`/`SIZEOF_LONG` type choices in `sysdeps.h`.
- **Verified:** against binaries built from the previous step, wb-1 (JIT off) and both GUI binaries are byte-identical, and `config.h` is unchanged. The JIT builds differ only in source line numbers: release and wb-2 in 29 bytes, the `__LINE__` of `jit_fail` in 15 `codegen_x86.cpp` instruction functions (599-787, each 2 lower, the `R8_INDEX` `#if`/`#endif` above them); the stripped wb-3 in 34 bytes, the same plus `assert` lines (`codegen_x86.cpp` 351, 357 by 2 and 1425 by 5; `compemu_support.cpp` 4879 and 5300 by 5). Each new line number was checked to hold the same statement. All four builds give 0 warnings. Runtime (System 7.6.1, IIci): reached the Finder and shut down cleanly with Special > Shut Down. IIci, JIT off: `cputest`, `fputest2`, `3`, `4`, `6` `bad 0`, `fputest5` 1. Quadra 650, JIT on: `cputest`, `fputest2`, `3` `bad 0`; `fputest4`, `5`, `6` 30, 27, 3, the known baseline.

### Unused timer fallbacks removed (`4804f787`)

- **Why:** the user agreed to remove the idle fallbacks in `timer_unix.cpp` that were never built, and the `HAVE_CLOCK_GETTIME` alternatives, which glibc always makes unnecessary (2026-12-04).
- **Removed:** with `unifdef -DHAVE_CLOCK_GETTIME -DHAVE_PTHREAD_COND_INIT`: in `timer_unix.cpp`, the semaphore idle wait (`sem_init`/`sem_wait`, with its lock macros and `<semaphore.h>`) and the 10 ms sleep fallback, so `idle_wait`/`idle_resume` keep only the condition variable they already used, and the `gettimeofday`/`timeval` alternative in eight `HAVE_CLOCK_GETTIME` blocks; in `sysdeps.h`, the `timeval` form of `tm_time_t`. The leftover `IDLE_USES_COND_WAIT` define is gone too. The `clock_gettime`, `pthread_cond_init` and `sem_init` function checks are removed from CMake and their three lines from `config.h.cmake`. Other files (`slirp_glue.cpp`, `cpu_speed.cpp`, `ether_unix.cpp`, `serial_unix.cpp`, `timer.cpp`) already called these functions without a check.
- **Also removed, by the user's choice:** the spinlock helpers in `sysdeps.h` (`spinlock_t`, `SPIN_LOCK_UNLOCKED`, `spin_lock`, `spin_unlock`, `spin_trylock`, `HAVE_SPINLOCKS`). The never-built semaphore branch was their only user, and `HAVE_TEST_AND_SET` is never defined, so only the empty versions were ever compiled.
- **Verified:** against binaries built from `723a5909`, with the timer fallbacks removed, all six binaries were byte-identical (wb-3 after `strip`); `config.h` lost only `HAVE_CLOCK_GETTIME`, `HAVE_PTHREAD_COND_INIT` and `HAVE_SEM_INIT`. Removing the spinlocks does change the binaries: `SPIN_LOCK_UNLOCKED` is a `const volatile int`, so GCC kept a 4-byte copy in `.rodata` in each file that includes `sysdeps.h` (78 copies in the release build, which is now 544 bytes smaller). Nothing read them. Every file of wb-1 and wb-2 was compiled to assembly before and after; with the `sysdeps.h` line markers dropped and GCC's local labels renumbered, the only differences are the removed constant (62 files in wb-1, 98 in wb-2). All four builds give 0 warnings. Runtime (System 7.6.1, IIci): reached the Finder and shut down cleanly with Special > Shut Down. `cputest`: `bad 0` on the IIci and on the Quadra 650 with the JIT on.

### `__linux__` checks removed (`034b5bf1`)

- **Why:** Linux is the only supported platform, so every `__linux__` test in a built file was always true. The user approved removing them (2026-12-04).
- **Removed:** with `unifdef -D__linux__`, the `__linux__` `#if`/`#ifdef`/`#endif` wrappers in `sys_unix.cpp` (the Linux includes, the floppy, disk, CD-ROM and serial device lists, mount check, open, size, eject, read-only, disk-inserted and the CD audio functions), `serial_unix.cpp`, `xpram_unix.cpp`, `rpc_unix.cpp` and `sigsegv.cpp` (the Linux signal context). No `#else` branch existed, so only the wrappers went; the code inside them is unchanged. The two `defined(__linux__) && defined(CDROM_LOCKDOOR)` tests are now `#ifdef CDROM_LOCKDOOR`. The commented-out `//#ifdef __linux__` pair in `prefs_unix.cpp` is gone, and so is the `OS_linux` compile definition in `src/Unix/CMakeLists.txt`, which nothing read.
- **Verified:** against binaries built from `4804f787`, the release, wb-1 and both wb-2 binaries are byte-identical, and `config.h` is unchanged. Both stripped wb-3 binaries differ in 3 bytes, the `__LINE__` of the three `assert(!xpram_name.empty())` calls in `xpram_unix.cpp` (`LoadXPRAM`, `SaveXPRAM`, `ZapPRAM`), each 3 lower (41, 59, 83 to 38, 56, 80; checked with `addr2line`). All four builds give 0 warnings. Runtime (System 7.6.1, IIci): reached the Finder and shut down cleanly with Special > Shut Down. `cputest`: `bad 0`.

### Type-size choices removed (`034b5bf1`)

- **Why:** with x86-64 Linux required (8-byte pointers, so the LP64 model), `short`, `int`, `long`, `long long`, `float` and `double` always have the same sizes, so the alternatives for other sizes were never built. The user approved removing them (2026-12-04).
- **Removed:** with `unifdef -DSIZEOF_SHORT=2 -DSIZEOF_INT=4 -DSIZEOF_LONG=8 -DSIZEOF_LONG_LONG=8 -DSIZEOF_FLOAT=4 -DSIZEOF_DOUBLE=8`: the `int`/`long`/`long long` alternatives and "No N byte type" errors for `uint16`, `uint32` and `uint64` in `sysdeps.h`, and the `double`/`long double` alternatives for `uae_f32` and `uae_f64` in `fpu/types.h`. The types every build used are unchanged. The `_UINT64` guard around the `uint64` typedef is gone too; nothing else defines or reads `_UINT64`. The six `check_type_size` calls and their `config.h.cmake` lines are removed; nothing else read them.
- **Kept:** `SIZEOF_LONG_DOUBLE` (the x86-64 `long double` check in `fpu/types.h`) and `SIZEOF_VOID_P` (the JIT's cache tag table).
- **Verified:** against binaries built from the previous step, all six binaries are byte-identical (wb-3 after `strip`), and `config.h` lost only the six `SIZEOF_` lines. All four builds give 0 warnings.

### Float-format probe removed (`034b5bf1`)

- **Why:** the CMake probe only checked that `double` is little-endian IEEE 754, which every x86-64 host is. The user approved removing it (2026-12-04).
- **Removed:** `src/Unix/cmake/tests/float_format.c` and its `bii_run_probe` call and error in `src/Unix/CMakeLists.txt`; `HOST_FLOAT_FORMAT`, which `config.h` defined twice (a fixed line in `config.h.cmake` and a second one written by `bii_define_line`, whose only use it was, so that function is gone too); the `UNKNOWN`/`IEEE`/`VAX`/`IBM`/`C4X_FLOAT_FORMAT` codes in `sysdeps.h`; and the "No IEEE float format" check in `fpu/types.h`, their only reader.
- **Verified:** against binaries built from the previous step, all six binaries are byte-identical (wb-3 after `strip`), and `config.h` lost only the two `HOST_FLOAT_FORMAT` lines. All four builds give 0 warnings.

### `HAVE_GET_WORD_UNSWAPPED` removed (`034b5bf1`)

- **Why:** `sysdeps.h` always defined it (x86-64 is little-endian, so the CPU reads each opcode as stored and the generated code swaps the register fields instead), so the alternatives for big-endian or byte-swapping hosts were never built. The user approved removing it (2026-12-04).
- **Removed:** the define in `sysdeps.h`; with `unifdef -DHAVE_GET_WORD_UNSWAPPED`, the unused alternatives of `cft_map` in `newcpu.cpp` and `compemu_support.cpp`, `GET_OPCODE` in `newcpu.h` and `DO_GET_OPCODE` in `compemu_support.cpp`. The generators `gencpu.c` and `compiler/gencomp.c` no longer write `#ifdef HAVE_GET_WORD_UNSWAPPED` / `#else` / `#endif` into the generated code: `swap_opcode` and the `srcreg`/`dstreg` setup now print only the branch every build used, and the code that printed the other branch is gone.
- **Kept:** the `#if 0` "little endian optimization" self-checks in `gencpu.c`, which are not part of this switch.
- **Verified:** against binaries built from the previous step, the release, wb-1, both wb-2 binaries and the stripped wb-3 GUI binary are byte-identical, and `config.h` is unchanged. Each new generated file (`cpuemu.cpp`, `cpuemu_nf.cpp`, `cpustbl.cpp`, `cpustbl_nf.cpp`, `cputbl.h`, `cpudefs.cpp`, and with the JIT `compemu.cpp`, `compstbl.cpp`, `comptbl.h`) in wb-1, wb-2 and wb-3 equals the old one after `unifdef -DHAVE_GET_WORD_UNSWAPPED` (the old `cpuemu.cpp` had 2141 of these blocks and `compemu.cpp` 3386). The stripped wb-3 `basilisk68k` differs in 3 bytes, the `__LINE__` of three `assert()` calls, each 4 lower, the 4 lines removed above them (`newcpu.cpp` 710 to 706 in `Interrupt`; `compemu_support.cpp` 4874 to 4870 in `init_comp` and 5295 to 5291 in `alloc_code`; checked with `addr2line`). All four builds give 0 warnings.

### Glibc `HAVE_*` checks removed (`034b5bf1`)

- **Why:** most of the CMake header and function checks tested things glibc always has, or headers from other systems (BSD, IRIX, Solaris, Minix) that Linux never has; many had no reader at all. The user approved removing them (2026-12-04).
- **Removed from CMake:** the 38-header check list, the 26-function check list and the 22 long-double math function checks, with the `bii_have_macro` helper they used; the `net/if.h` and `net/if_tun.h` checks; the `mmap`/`munmap`/`mprotect` gate in front of the mmap probes, which now always run (they still decide `HAVE_MMAP_VM`, `HAVE_MMAP_ANON` and `HAVE_MMAP_ANONYMOUS`); and from `bii_confdefs`, the `HAVE_UNISTD_H`, `HAVE_FCNTL_H`, `HAVE_SYS_MMAN_H`, `HAVE_MMAP`, `HAVE_MUNMAP`, `HAVE_MPROTECT`, `HAVE_SIGACTION` and `HAVE_SIGNAL` it passed to the probes, which no longer read them. `config.h.cmake` loses those 86 `#cmakedefine` lines (also the unread `HAVE_LIBM` and `HAVE_OPENPTY` lines).
- **Removed from the code:** the tests for those macros, with `unifdef`, keeping the side glibc builds always used. In `sysdeps.h`, `sigsegv.cpp`, `vm_alloc.h`, `vm_alloc.cpp`, `sshpty.c`, `ether_unix.cpp`, `serial_unix.cpp` and `main_unix.cpp` the include and call wrappers are gone. Dead fallbacks removed with them: a replacement `strdup` (`main_unix.cpp`) and `cfmakeraw` (`serial_unix.cpp`); the `signal()` fallback for `sigaction` in `sigsegv.cpp`, with its `signal_handler` typedef and `RETSIGTYPE`; the `select()` loop used without `poll` in `ether_unix.cpp`, with `USE_POLL`; the BSD includes `<login.h>`, `<sys/bsdtty.h>`, `<util.h>` (`sshpty.c`), `<sys/filio.h>` (`serial_unix.cpp`) and `<net/if.h>` with `<net/if_tun.h>` (`ether_unix.cpp`). In `fpu/mathlib.h`, the 20 `fp_*` math names are now always the `long double` functions (`logl`, `sinl` and so on), and the plain `double` fallbacks below them are gone. The `pthread_mutexattr_settype(…, PTHREAD_MUTEX_NORMAL)` call in `main_unix.cpp` is gone too: it was inside `#if … && defined(PTHREAD_MUTEX_NORMAL)`, and glibc's `PTHREAD_MUTEX_NORMAL` is an enum value, not a macro, so it was never compiled (glibc's default mutex type is the normal one anyway).
- **Kept:** the `linux/if.h` and `linux/if_tun.h` checks (kernel headers, read by the TUN/TAP code); the `openpty` check and its `libutil` fallback (`openpty` moved into libc only in glibc 2.34); the `libm` check (link library); `HAVE_SIGINFO_T`, `HAVE_ASM_UCONTEXT`, `HAVE_SIGSEGV_SKIP_INSTRUCTION`, `HAVE_SLIRP`, `ENABLE_TUNTAP`, the mmap results, `HAVE_LOFF_T` and `HAVE_CADDR_T`; and the `#if 0 && defined(HAVE_ISNANL)`/`HAVE_ISINFL` blocks in `mathlib.h`, which were already off.
- **Verified:** against binaries built from the previous step, all six binaries are byte-identical (wb-3 after `strip`), and `config.h` lost exactly the 86 lines with nothing added. All four builds give 0 warnings; the release build configures from scratch. A search of `src` (including `libslirp`, `imgui` and the CMake probes) finds no remaining reader of any removed name.

### Runtime check for the `__linux__` to `HAVE_*` steps (`034b5bf1`)

The final release binary is byte-identical to the one built from `4804f787` and to the one tested after the `__linux__` step: System 7.6.1 on the IIci reached the Finder and shut down cleanly with Special > Shut Down, and `cputest` gave `bad 0`. wb-1 is byte-identical to its `4804f787` build too. The only binary differences across the five steps are the `__LINE__` values in the wb-3 debug builds listed above.

### Old x87 math copy removed (`034b5bf1`)

- **Why:** `fpu/mathlib.h` carried hand-written x87 versions of the FPU math functions (`fp_do_log`, `fp_do_sin`, `fp_do_floor`, the `frndint` rounding functions and so on), copied from glibc 2.2.2 (2001), with `fp_do_pow` and `fp_do_log1p` in `fpu/mathlib.cpp`. They were chosen only when `FPU_USE_ISO_C99` was 0, and it was always 1, so the build used glibc's `long double` functions (`logl`, `sinl`, ...) and the C rounding fallbacks. Proven before removal: a `#error` placed in either block still built in wb-1/2/3, and the same `#error` in the used branch failed. The user approved removing it (2026-12-04): the old copy uses raw `fsin` and the like, so switching back would make the FPU less accurate. This replaces the earlier decision to keep `fp_do_pow`/`fp_do_log1p` "because another configuration uses them".
- **Removed:** `src/uae_cpu/fpu/mathlib.cpp` (`git rm`) and its `#include` in `fpu_ieee.cpp`; in `mathlib.h`, the `FPU_USE_ISO_C99` and `FPU_FAST_MATH` switches (`FPU_FAST_MATH` was read only in the old block), the `<cmath>` / `using namespace std` path, the `#elif defined(FPU_IEEE) && defined(USE_X87_ASSEMBLY)` block (about 320 lines), and the `#ifndef` guards around the C `fp_round_to_*` functions, which only existed in case the old block defined them.
- **Checked:** `mathlib.cpp` redefined `PUBLIC`, `PRIVATE`, `FFPU` and `FPU`, but `exceptions.cpp`, included right after it in `fpu_ieee.cpp`, sets all four itself, so nothing after it saw them.
- **Kept:** all live x87 code. `USE_X87_ASSEMBLY` (`core.h`) still drives the FPCR control-word rounding in `fpu_ieee.cpp`, `rounding.h` and `core.h`; the JIT's x87 FPU code generator is untouched. The C rounding functions with the 68881 tie-to-even and -0 fixes (`34303ba6`, `e9a2ad1d`) are unchanged.
- **Verified:** all six binaries byte-identical to the previous step (wb-3 after `strip`); 0 warnings in all four builds. `cputest` and `fputest2`-`6` on the IIci (JIT off) and the Quadra 650 (68040, JIT on): every result file identical, line for line, to the one saved after the x86-64 step (IIci all `bad 0` except `fputest5` 1; Quadra `fputest4`/`5`/`6` 30/27/3, the rest 0). Every guest shut down cleanly with Special > Shut Down.

### Unread `config.h` lines removed (`034b5bf1`)

- **Why:** `src/Unix/cmake/config.h.cmake` still carried boilerplate copied from autoconf. Checked against `/usr/include`, the SDL3 headers, GCC's headers and `src`: nothing in this build reads it. The user approved removing it (2026-12-04).
- **Removed:** the feature macros for other systems (`_ALL_SOURCE`, `_DARWIN_C_SOURCE`, `__EXTENSIONS__`, `_HPUX_ALT_XOPEN_SOCKET_API`, `_NETBSD_SOURCE`, `_OPENBSD_SOURCE`, `_POSIX_PTHREAD_SEMANTICS`, `_TANDEM_SOURCE`; glibc never reads them, and the only mentions in `/usr/include` are Python's `pyconfig.h` and X11's Apple and Solaris branches, which nothing here includes); the seven `__STDC_WANT_*` macros (glibc turns each of those features on when `_GNU_SOURCE` is set, or does not read the name); the eight `/* #undef … */` comment lines; `STDC_HEADERS`; and `PACKAGE_NAME`, `PACKAGE_TARNAME`, `PACKAGE_VERSION`, `PACKAGE_STRING`, `PACKAGE_URL`, `PACKAGE` and `VERSION`, which no code reads (the only `VERSION` hits in `src` are comments in Dear ImGui). Also the commented-out `//#ifndef STDC_HEADERS` check in `sysdeps.h`.
- **Kept:** `_GNU_SOURCE`, the `USE_SDL*` lines, `SIZEOF_LONG_DOUBLE`, `SIZEOF_VOID_P` and the `#cmakedefine` results. The template is now 27 lines.
- **Verified:** all six binaries byte-identical to the previous step (wb-3 after `strip`); 0 warnings in all four builds. The IIci booted System 7.6.1, `cputest` gave `bad 0` with results identical to the saved ones, and the guest shut down cleanly with Special > Shut Down.

### Source folders rearranged (`2c989654`)

- **Why:** the folder names came from Basilisk II's many ports and no longer described the code. Layout chosen by the user (2026-12-04).
- **Moved (`git mv`):** the 23 emulator `.cpp` files from `src/` and the six `src/CrossPlatform/` files (`sigsegv`, `video_blit`, `vm_alloc`) to `src/core/`, together with 32 of the 35 headers from `src/include/`. The other three went beside the code they belong to: `gdb_stub.h` to `src/Unix/`, and `my_sdl.h` and `prefs_editor.h` to `src/SDL/`. The settings window (`imgui_app.cpp`, `imgui_app.h`, `prefs_editor_imgui.cpp`), the controller bindings (`gamepad_unix.cpp`, `gamepad_unix.h`) and `gamecontrollerdb.txt` moved from `src/Unix/` to `src/SDL/`; `src/Unix/Linux/scsi_linux.cpp` moved to `src/Unix/`. `src/include/`, `src/CrossPlatform/` and `src/Unix/Linux/` are gone.
- **Unchanged:** `CMakeLists.txt` stays in `src/Unix/` (the `build_release` and `build_debug` scripts handle it). The gdb stub, the networking code, `tinyxml2`, `imgui` and `libslirp` stay where they were. No file was renamed and no `#include` line changed; the header search path now lists `src/core` and `src/SDL` instead of `src/include` and `src/CrossPlatform`, and the configure probes include `vm_alloc.cpp` and `sigsegv.cpp` from `src/core`.
- **Verified:** 0 warnings in all four builds. Release, wb-1 and both wb-2 binaries byte-identical to the previous step. In wb-3 (`-g -O2`, stripped) the only changed strings are the three `assert()` file paths (`src/bincue.cpp`, `src/cdrom.cpp`, `src/ether.cpp` now under `src/core/`); the disassembly, with addresses masked, is identical. A fresh configure gives the same `config.h` and probe results. `gamecontrollerdb.txt` is still copied beside the executables, and `cmake --install` still installs `keycodes`, `gamecontrollerdb.txt` and `tunconfig`. Paths in `credits.md` and `claude/unimplemented.md` were updated; older entries in this file keep the paths of their time.

### Parallel build race in the CPU generators fixed (`7a6af05e`)

- **Why:** the user's `build_release` failed with `compemu.cpp: unterminated comment`. Each target that lists a generated file as a source gets its own copy of the generator rule in CMake's Makefile output, so with `-j` the copies overwrite each other. A fresh `-j32` build ran the `compemu.cpp` rule 8 times, `cpuemu.cpp` 17 times and `cpudefs.cpp` twice. Present since the CMake port (`9f9c3303`); this machine's 2 cores hid it.
- **Fix:** `src/Unix/CMakeLists.txt` now runs the generators in two custom targets, `bii_gen_cpudefs` and `bii_gen_cpu`. `gencpu`, `gencomp`, every CPU object library and `basilisk68k` depend on them, as the CMake documentation advises for outputs used by several targets.
- **Verified:** fresh `-j32` builds with the JIT on and off each run every generator once; touching `table68k` regenerates each file once and rebuilds. 0 warnings in all four builds; release, wb-1 and wb-2 byte-identical, wb-3 differing only in the known `assert()` paths.

### Harmless Sony and Disk driver warnings made debug-only (`f5f4f94e`)

- **Why:** the user's overnight run (System 7.6.1 with Bryce 3D and Infini-D) printed bursts of `Unknown SonyStatus(43)`, `Unknown SonyControl(100)` and `Unknown DiskControl(100)`, the codes listed as harmless in `claude/unimplemented.md`. The user chose to quiet only those three, as was done for `RmvTime` (`7b3e2691`).
- **Change:** in `src/core/sony.cpp` (`SonyControl`, `SonyStatus`) and `src/core/disk.cpp` (`DiskControl`), those codes go to `D(bug(...))`; any other unknown code still prints `WARNING:`. The return values are unchanged. The `if` bodies are braced because `D(x)` already ends in a semicolon.
- **Verified:** 0 warnings in all four builds, and the two files also compile with `DEBUG 1`. Runtime on the IIci (System 7.6.1, floppy image attached) with a test app that sends `Status` 43 and 44 and `Control` 100 and 99 to the floppy driver (-5), and `Control` 100 and 99 to the disk driver (-63): the old build printed all six warnings; the new build printed only the 44 and 99 ones. Both returned the same `ioResult` values (-18 for the status calls, -17 for the control calls). Both guests shut down cleanly with Special > Shut Down. A plain boot, even with a floppy and a second disk, sends none of these codes here.
- **Debug-build warnings fixed (user's choice):** `DEBUG 1` in these two files showed three older `-Wformat` warnings in debug-only prints. `DrvSts at` (`sony.cpp`, `disk.cpp`) now uses `%08x` for the `uint32` address. `HFS partition found at` (`disk.cpp`) now uses `%lld` with a `long long` cast for the `loff_t` offset and `%u` for the block count. Verified: both files compile with `DEBUG 1` and 0 warnings. A debug boot with a floppy and a partitioned 8 MB disk (partition at block 64) printed three `DrvSts` addresses and `HFS partition found at 32768, 16384 blocks`. Both volumes mounted, and the guest shut down cleanly. All four normal builds give 0 warnings.

### Version 2.4 (`223b5ca1`)

- The version is now 2.4 by the user's request (2026-12-04). `VERSION_MINOR` is 4 and `VERSION_STRING` reads "Basilisk68k V2.4 SDL3" (`src/core/version.h`). `project(basilisk68k VERSION 2.4)` is in `src/Unix/CMakeLists.txt`. Later tagged `v2.4` at `efd71093` and released as the Latest GitHub release (2026-12-05).
- The banner, the About dialog and the slot ROM board revision ("V2.4", the same length as before) take the version from `VERSION_MAJOR` and `VERSION_MINOR`.
- Verified: `./build_release` and the three warning-check builds give 0 warnings; `--help` prints "Basilisk68k V2.4" in all four, and CMake reports project version 2.4.

### Sparse bundle support and tinyxml2 removed (`a658b183`)

- **Why:** the user chose to remove it (2026-12-05). Sparse bundles (`.sparsebundle` folders) are a modern macOS disk image format that Linux has no tool to create. The only use of the vendored tinyxml2 1.0.11 (about 4,000 lines) was reading the bundle's `Info.plist`. Plain `.img` files are already sparse on Linux file systems.
- **Change:** deleted `src/Unix/disk_sparsebundle.cpp`, `src/Unix/tinyxml2.cpp` and `.h`, and `src/Unix/disk_unix.h` (the generic disk interface, used only by sparse bundles). In `src/Unix/sys_unix.cpp`, removed the disk factory list and every `generic_disk` branch. Removed both sources from `src/Unix/CMakeLists.txt`, the "Sparse bundles in a live guest" entry from `unimplemented.md` and the tinyxml2 line-ending note from `plan.md`.
- **Verified:** 0 warnings in all four builds; `nm` finds no tinyxml2 or sparse bundle symbols. Runtime on the IIci (System 7.6.1) with a hand-made 8 MB `Test.sparsebundle` attached as a second disk:
  - the old build mounted it as BundleVol;
  - the new build booted normally from the plain system image, and the bundle folder was opened as a raw device, so the Mac asked to initialize an unreadable "2,047.9 GB" disk.
  - The old build does the same with any ordinary folder given as a disk, so that is an existing gap, not new. Cancelling the dialog and Special > Shut Down worked in each run.

### `-Wshadow` added (`4a4a4184`)

- **Why:** the user chose to fix the shadowing warnings and keep the flag on (2026-12-05). It had been dropped only because it was bundled with the discarded `-Wconversion` attempt. A trial build found 26 warnings in the project's own code (one more in vendored libslirp, which keeps its upstream settings).
- **Change:** `-Wshadow` added to `BII_WARNING_FLAGS` in `src/Unix/CMakeLists.txt`. Each inner or outer name was renamed; nothing else changed:
  - `SDL/video_sdl3.cpp`: mouse-wheel loop `i` → `line`; `update_display_static` and `update_display_static_bbox` parameter `drv` → `driver`; `update_palette` local `mode` → `cur_mode` (written out instead of the `VIDEO_MODE_*` macros, which expand to `mode.`).
  - `Unix/main_unix.cpp`: two inner `str` buffers → `msg`. `Unix/scsi_linux.cpp`: local `fd` → `dev_fd` (the file has a global `fd`).
  - `core/audio.cpp`: `AudioGetInfo` inner registers → `r2`; `AudioDispatch` outer `p` (component parameters) → `args`. `core/emul_op.cpp`: InstallDrivers registers → `r2`. `core/cdrom.cpp`: WhoIsThere iterator → `it`. `core/rom_patches.cpp`: `list_rom_resources` local `rsrc_ptr` → `rsrc_off`. `core/slot_rom.cpp`: `ChecksumSlotROM` local `p` → `rom`.
  - `uae_cpu/build68k.c`: local `flaguse` → `flag_use`. `uae_cpu/readcpu.cpp`: duplicate inner `int i` removed (same type; the outer one is unused after its loop).
  - JIT: `codegen_x86.cpp` and `calc_disp_ea_020` (`compemu_support.cpp`, `compemu.h`) parameter `target` → `dst` (the file has a global `target`, the code output pointer); `compile_block` tick-check `branchadd` → `tick_branch`, inner `bi2` → `taken_bi`; `gencomp.c` `noflags` parameters removed (callers always passed the global), MOVE16 `(Ax)+,(Ay)+` extension register `dstreg` → `ayreg`.
- **Verified:** release, wb-1, wb-2, wb-3, `build_debug`, and a JIT-off + GUI + BINCUE build with `ENABLE_WERROR=ON` all give 0 warnings. The release binary is byte-identical to the one before; wb-1, wb-2 and wb-3 differ only in the `__DATE__` stamp (2 bytes), and the GUI binaries are identical. Generated CPU sources are identical; `compemu.cpp` differs only by the `ayreg` name, and its object is identical. A copy with every per-file `DEBUG` switch set to 1 has no `-Wshadow` warnings.

### Per-file `DEBUG 1` builds made clean (`4a4a4184`)

- **Why:** while checking `-Wshadow`, a scratch copy with all 30 per-file `#define DEBUG 0` switched to 1 (libslirp and imgui excluded) gave 1 compile error, 139 `-Wformat` warnings and 1 `-Wmaybe-uninitialized`. With `DEBUG 0`, `D(...)` expands to nothing, so normal builds never compiled these lines. The user asked for all of it to be fixed (2026-12-05).
- **Change (trace lines only):**
  - `SDL/video_sdl3.cpp`: the unhandled-key trace used SDL2's `key.sym`; now `key.key`, as in the rest of the file.
  - 123 directives where a 32-bit `uint32`/`int32` was printed as `long`: `%08lx` → `%08x` (116), `%02lx` → `%02x` (5), `%ld` → `%u` for `uint32` lengths in `serial_unix.cpp` (2). Applied by script, matched by argument number, and checked so nothing but the directive changed.
  - By hand: `%lld` → `%ld`/`%lu` for `int64`/`uint64` timing counts (`video_sdl3.cpp`, `main_unix.cpp`); host pointers `%08lx` → `%p` (`scsi_linux.cpp`); `size_t` → `%zu`, `ssize_t` → `%zd`, `long`/`loff_t` → `%ld` (`scsi_linux.cpp`, `extfs.cpp`, `sys_unix.cpp`, `cdrom.cpp`); `int32` `%ld` → `%d` (`serial_unix.cpp`); Mac addresses printed with `%p` → `%08x` (`extfs.cpp`).
  - `Unix/rpc_unix.cpp`: in `rpc_message_send_int32` the trace now comes after the buffer-full check. The warning was a false alarm: `message` escapes later, so GCC assumes the `printf` may change `offset` and cannot rule out flushing a fresh, empty buffer. Moving the trace in the scratch copy removed it, confirming this.
- **Verified:** the `DEBUG 1` scratch copy builds with JIT on and off with 0 warnings and 0 errors. Release, wb-1, wb-2 and wb-3 binaries (GUI included) are byte-identical to before; `build_debug` gives 0 warnings.

### TUN/TAP rework (`a63929f8`)

- **Why.** The user's project is billed as a modernization, so the inherited TUN/TAP path was reworked. Design approved by the user: attach to an existing tap without root, keep `ether tun` as a legacy alias, make NAT opt-in, harden the script runner, list taps in the dropdown.
- **Bugs confirmed at runtime on the old binary (checked with `/proc`, strace and the GUI):** `execute_network_script` forked and the child's `exit(1)` flushed a duplicate stdout and ran exit handlers when the script was missing, killing the parent with an X "fatal IO error" before the warning dialog appeared; a failing `up` never ran `down` and said only "script execute error"; the script inherited a blocked signal mask (`SigBlk fffffffe7ffbfeff`), ignored SIGPIPE, and open fds for the ROM, the disk image and `/dev/net/tun`.
- **Changes.** `src/Unix/ether_unix.cpp`: `execute_network_script` uses `posix_spawn` (default signals, empty mask, fds closed on glibc 2.34+, EINTR-safe wait) and returns a readable reason; new `NET_IF_TAP` mode for `ether tapN` (name check, `/sys/class/net` existence check, `TUNSETIFF` with the name, warning if the tap is down); the PID-based MAC applies to tun and tap; `down` runs on every failure path after a successful `up`; `/dev/net/tun` is opened `O_CLOEXEC`. New string `STR_TAP_ATTACH_WARN`. `src/Unix/tunconfig` rewritten: `ip` instead of `ifconfig`, name and action validated, `sudo -n` only when not root, NAT only with `TUNCONFIG_NAT=yes` (nftables table `basilisk68k_tunN`, iptables fallback). `SDL/prefs_editor_imgui.cpp`: the dropdown lists `slirp` plus existing `tap*` devices (read from `/sys/class/net/*/tun_flags`, once at startup; typing any name still works). Readme has an Ethernet section.
- **Runtime verification (g++-14 build, user `macemutest`, Xvfb):** missing script → dialog "cannot run …: No such file or directory", emulator survives and shuts down cleanly; failing `up` → "exited with status 1" and `down` runs; script environment now has SigBlk 0, default SIGPIPE, no leaked fds; `ether tun` with a stub script boots System 7.5.5 and shuts down from the menu; `ether tap0` with no tap → dialog "No such device"; with a tap owned by `macemutest`, attaches unprivileged in the host namespace; tap owned by root → "Operation not permitted"; tap already attached elsewhere → "Device or resource busy". Data path: with AppleTalk on, strace shows the guest writing broadcast AARP probes (source MAC `fe:fd:00:00:<pid>`) to the tap fd and tap0's RX counter rises by the same count; frames injected on tap0 from the host appear as reads on the emulator's tap fd. The "error occurred attempting to use Ethernet" dialog after the probes is expected on an isolated tap (no AppleTalk network answers). `tunconfig` tested in an `unshare -Urn` namespace: dry run, up, up with NAT (nft table appears, then is removed by `down`), bad name, bad action; as a plain user without sudo rights it stops with "Missing sudo NOPASSWD: /usr/sbin/ip".
- **Create tap / Delete tap buttons (user request, same day).** Next to the Ethernet interface box in the Ports tab (`SDL/prefs_editor_imgui.cpp`, inside `#if ENABLE_TUNTAP`). Each shows a confirm dialog with the exact commands, then runs `pkexec /bin/sh -c '<ip command>' sh <args>` with the tap name and uid as positional arguments (no shell interpolation), stdin/stdout on /dev/null so pkexec uses the session's polkit agent (graphical, or a TUI one such as polkit-tui-agent) rather than a terminal prompt. The child is polled every frame, so the window stays responsive; the Create button reads "Waiting..." meanwhile and Start is ignored until the job ends (the standalone GUI's SIGCHLD handler would otherwise reap it and exit). Create picks the next free `tap0`..`tap63`, runs `ip tuntap add ... user <uid>` and `ip link set ... up`, then selects it. Delete is enabled only for a tap whose `/sys/class/net/<n>/owner` is the current uid and whose `tun_flags` has IFF_TAP; it clears the Ethernet setting if that tap was selected. Failures show a dialog (pkexec exit 126/127 = authorization cancelled or refused; spawn failure lists the commands to run by hand).
- **Buttons verified.** Standalone GUI under Xvfb as `macemutest`, with a stub `pkexec` on PATH that runs its arguments through sudo (real pkexec and polkit are not installed in the sandbox, so the real prompt was not exercised): Create makes `tap0` owned by uid 1001, up; Delete removes it and clears the field; a stub exit of 126 gives "Authorization was cancelled or refused"; no pkexec gives the by-hand message. Warning builds with GCC 16.2.0: 0 warnings.
- **Review fixes.** `execute_network_script`, its globals and its two `down` calls are now inside `#if ENABLE_TUNTAP`; without TUN/TAP, GCC 16 had given 4 warnings for this dead code, compared with 0 before `a63929f8`. The `__GLIBC_PREREQ` test is nested under `#if defined(__GLIBC__)`, because the combined `#if` fails to preprocess when `__GLIBC__` is undefined (musl). The readme now says that a missing polkit agent gives "Authorization was cancelled or refused", not the by-hand commands. **Verified:** with TUN/TAP on, the preprocessed `ether_unix.cpp` is identical to `a63929f8`'s; without TUN/TAP it has 0 warnings with GCC 16 and g++-14; wb-1 to wb-4 with GCC 16.2.0 have 0 warnings.
- **Ports tab notes (user request).** Two dimmed lines at the bottom of the Ports tab, inside `#if ENABLE_TUNTAP`: "Note: NAT is disabled by default on legacy tun mode" and "Note: You must make a bridge for the TAP to access the internet". Prompted by the user's 7.6.1 disk stalling on a bare tap: with Open Transport set to load at startup and TCP/IP on DHCP, tcpdump on tap0 showed DHCP Discovers at about 4, 10, 22 and 47 s with no answer, the emulator's CPU thread running and its receive thread idle in poll; the desktop appeared after about 90 s and Netscape then reported it could not create a socket. Not an emulator bug; slirp answers DHCP itself. A Bridge tap button was discussed and dropped by the user. **Verified:** notes seen in the standalone GUI under Xvfb; wb-1 to wb-4 with GCC 16.2.0 have 0 warnings.
- **Tap button fixes (user request).** Create tap is now greyed out when the UDP tunnel is on, the same rule (`ethernet_usable()`) that greys out the Ethernet interface box; ticking "Tunnel AppleTalk only" enables it again. A missing `ip` command used to be reported as "Authorization was cancelled or refused", because the shell's exit status 127 for a missing command is the same code pkexec uses for refused authorization. Two fixes: `ip_installed()` checks pkexec's PATH (`/usr/sbin`, `/usr/bin`, `/sbin`, `/bin`) before asking for a password and says to install iproute2, and both scripts begin with a `command -v ip` check that exits 3 with the same advice, so 127 never comes from a missing `ip`. **Verified:** the old message reproduced with a stub pkexec and no `ip` on PATH, and was replaced by the iproute2 message after the fix; with `/usr/bin/ip` hidden in a mount namespace the pre-check message appeared and pkexec was never called; the grey-out was checked on and off in the GUI; a normal Create and Delete through a sudo-backed stub pkexec still made and removed tap1, owned by the user. wb-1 to wb-4 and a TUN/TAP-off build with GCC 16.2.0 have 0 warnings.
- **Bridge instructions in the readme (user request).** The Ethernet section now explains why a bare tap reaches nothing (and the Open Transport DHCP wait), and how to bridge a tap with the wired card using NetworkManager (`nmcli` bridge and port profiles; taps from Create tap added with `ip link set ... master br0`, or a permanent NetworkManager-owned tap via `type tun ... owner`) or systemd-networkd (four `05-br0*` files, `tap*` matched so Create tap taps join automatically), each with undo steps. A Bridge tap button, then NetworkD/NetworkMan bridge toggles in the GUI, were discussed and dropped by the user. **Verified** in throwaway network and mount namespaces (veth pair as the wired card and LAN, dnsmasq as the router, private udevd and D-Bus; this sandbox's socket filter blocks dnsmasq's replies, so leases never complete): with both managers the card joined br0 and br0's DHCP Discover reached dnsmasq; the user's 7.6.1 disk on a tap in each bridge (a Create-tap-style tap under networkd, a NetworkManager-owned tap) had its DHCP Discover from fe:fd:... reach dnsmasq, which offered an address; Delete tap's command works on a bridged tap. networkd: files named `25-` lost to an existing `20-wired.network` and the card never joined the bridge, hence `05-`; `networkctl reload` plus `reconfigure` applies them on a running system; undo returns the card to its own file but leaves an empty br0, hence `ip link delete br0`. NetworkManager: the NM tap is created owned by the user with pi and vnet_hdr off, persist on; Delete tap removes it and NetworkManager does not recreate it on its own; the undo commands delete br0 and the tap and put the card back on its original profile.
- **Ethernet section split (user request).** The readme's Ethernet section is cut to three short bullets (`slirp`, `tapN`, `tun`); the tap button details, manual commands and both bridge recipes moved unchanged to `docs/bridging.md`, linked from the `tapN` bullet. **Verified:** every sentence of the old section is present in the readme or the new file, except the `slirp` line, which was reworded.
- **Not covered.** Real routing to the internet through a tap or `tun`+NAT (no external network in the sandbox). Warning builds wb-1 to wb-4 with GCC 16.2.0 (built without sanitizers, C and C++ only) give 0 warnings; the dropdown was checked in the standalone GUI (lists `slirp` and `tap0`).

### Extra warning flags trialled; SIGCHLD message crash fixed (`779b6ed8`)

- **Trial (2026-12-05):** `-Wformat=2 -Wnull-dereference -Wduplicated-cond -Wduplicated-branches -Wlogical-op -Wold-style-cast -Wuseless-cast` on top of the usual flags, with JIT on, JIT off and `ADDRESSING=banks`, each with GUI and BINCUE. Our code, including `uae_cpu` and its generated sources: 7,136 `-Wold-style-cast`, 233 `-Wuseless-cast`, 17 `-Wformat-nonliteral` (messages from `GetString`, which GCC cannot check), 1 `-Wduplicated-branches` (`serial_unix.cpp:393`, the 57600 branch and the final `else` are the same; harmless), and nothing else. ImGui: casts, 13 `-Wnull-dereference`, 3 nonliteral. libslirp: 2 `-Wlogical-op` (`EAGAIN || EWOULDBLOCK`, equal on Linux). The banks build only adds 46 cast warnings in `memory.cpp`/`newcpu`. No flags were adopted; the user asked only for the bug below to be fixed.
- **Bug:** checking the 17 nonliteral calls by hand against `user_strings*.cpp` found one mismatch. `SDL/prefs_editor_imgui.cpp` passed the number `SIGCHLD` to "Cannot install %s handler (%s)." The other 16 match.
- **Confirmed at runtime:** under gdb, with `PrefsEditor` forced to return true and `sigaction` forced to fail, the GUI crashed with SIGSEGV in `strlen` inside `snprintf` at that line.
- **Fix:** pass `"SIGCHLD"`, as `main_unix.cpp` does for `"SIGSEGV"`. The same gdb test now reaches `ErrorAlert` with "Cannot install SIGCHLD handler (Operation not permitted)." Release and wb-2 build with 0 warnings.

## Verification log (completed work)

### Huge files in shared folders

Sizes were cut to 32 bits: a 4 GiB + 10 byte file showed and opened as 10 bytes, and a 3 GiB file had a size Mac programs read as negative. Files over `MAX_FILE_SIZE` (just under 2 GiB) are now shown at that size and refuse to open (`permErr`). Clamping is from upstream `6ee81015`; refusing to open is ours. Reproduced and verified with `claude/cputest/bigfile.sh`.

### Renderer that cannot start

An `sdlrender` (or the default `opengl`) that could not start made the emulator quit. It now warns and lets SDL pick another. The idea is from upstream `052ed9c0`, whose other four fixes were already here. Verified with `sdlrender bogus` and `opengl`.

### Serial KillIO just after a transfer finished

`KillIO` waited for `read_pending`/`write_pending` to clear, but a finished transfer is only cleared by the serial interrupt, which cannot run while the CPU thread is inside `KillIO`: the emulator froze. It now cancels such a transfer itself (idea from upstream `0d5cd715`, whose other fixes were already here since `03b9ae8e`). Reproduced under gdb and verified with `claude/cputest/killiotest.sh`, reading and writing (the freeze itself was only reproduced on a read).

### MOVES with extension words

From upstream `a9bd6cc1`, whose other fixes (CAS, CAS2, bit fields, exception frames, FSCALE) were already covered here. `gencpu.c` let the two directions of `MOVES` consume the extension words one after the other: with `(d16,An)`, `(d8,An,Xn)` and absolute addresses, reads took the wrong address, and the PC ended up wrong. Reproduced and verified with `claude/cputest/movestest.sh`, JIT off and on. Only `MOVES` handlers differ in the generated `cpuemu.cpp`.

### "Native" resolution

The boxes and list show `Native` for `0 x 0` ("Maximum" before), and the label is `Resolution:` (replaces the earlier "0x0 = Desktop Res" wording, user 2026-12-27). The saved value is unchanged: picking Native from the list writes `screen win/0/0`.

### Picking several volumes at once

**Add...** and **Add Folder...** take Ctrl+click and Shift+click; other browsers stay single-pick. CD images are recognised whatever the case of the extension, and a `.cue` or `.toast` dropped on the settings window is added as a CD-ROM (only `.iso` was). Tested with xdotool clicks and an XDND drop under ASan.

### Dropping a CD image with a CD already listed

A dropped image went into the last listed CD drive, over its disc: nothing appeared, and that drive held both files. There is now always a spare empty drive, and drops go only into an empty one. Tested with an XDND drag: drop, refused second drop, eject, drop again, with and without a listed CD.

### On column in the volumes list

User, 2026-12-27: "a column named \"ON/OFF\", if the disk in unchecked, it's like it's totally unplugged"; shared folders too.

- Unticked rows keep their `disk`/`cdrom`/`floppy`/`extfs` line, so list order does not change, and are named by a `volumeoff` line, which the drivers and ExtFS skip. An off row keeps its other ticks, greyed. Adding it again switches it back on.
- Tested: disks, floppy, CD and folders off, an off `bootvolume`, and save and reopen in the settings window.

### Boot column in the volumes list

User, 2026-12-27: "get rid of the damn list, have a new checkbox row that says Boot"; "boot tick overrides all, only one tick is permitted"; "carefully remove" the floppy tick's ability to boot.

- The "Boot from:" list is gone. A ticked row is saved as `bootvolume`; its image goes first in its driver (the ROM ignores the `bootdrive` number) and XPRAM names that driver.
- Without the tick, floppies are held out of the drive until the system is running, so none starts the Mac. A hand-set `bootdriver -5` without `bootvolume` still does. An old `bootdriver -62` still starts the CD, and shows as a tick on the first CD-ROM.
- Tested on the IIci ROM with two system disks, floppy and CD copies of them, and Apple's Disk Tools and Install Disk 1: every tick starts from that volume, no tick from the top hard disk. With a blank hard disk and an unticked install floppy the Mac shows the flashing question mark.

### Several shared folders, listed with the other volumes

User, 2026-12-27: "how hard would it be to have multiple shared folders? (and we alter the volumes window so shared folders are just part of the volumes list now...)".

- `extfs` may be given up to 8 times (`EXTFS_MAX_FOLDERS`). Each folder is its own drive and volume (`SharedVolume` in `extfs.cpp`) with its own file list, named after the folder (27 characters, numbered if two match). The name stays locked (`kNoVNEdit`).
- A call picks its volume from the VCB, and `get_current_dir` refuses a path that resolves to another volume. CNIDs stay unique over all volumes.
- Settings: the file's `extfs` lines replace the default; an empty `extfs ` line means none; `--extfs` replaces the file's. The Volumes tab lists folders with a Type column.
- Verified (IIci, GCC 16.2.0): a guest File Manager test gave the same results on 1, 3 and 8 folders as the old build did on its one, and renames or moves naming another volume failed (-37). Finder copy between two folders (subfolder, 3MB file, resource forks, type/creator), replace and Empty Trash checked byte for byte; eject, restart and live refresh (2-3 s) work. ASan/UBSan: only the known monitor leak and libslirp alignment reports.
- Not covered: aliases made to the old "Unix" disk may need remaking.

### Shared folder: open Finder windows follow changes made on the host

User, 2026-12-27: "why is it I gotta close/reopen the finder window for the shared folder to see files linux added to it?"

- Cause: the volume's modification date was read once at startup, and the Finder only looks for changes on a volume whose date has moved.
- Fix, in the emulator only (no Mac extension): once a second `ExtFSInterrupt` (`extfs.cpp`) compares the dates of the folders the Mac has seen and, on any change, moves the volume date forward. The root folder also reports that time, so a backdated root is still listed again.
- Verified (IIci, GCC 16.2.0): with the window open, additions and removals show within about 7 s, including in a subfolder, after a Mac-side delete, after a restart and with backdated or future-dated folders (ASan/UBSan: only the known monitor leak). With 1000 folders: 3.9 s, about 7 ms of checking per second.
- Not covered: a file edited in place keeps its old size and date in an open window until something is added or removed.
- One startup froze during the 1000-folder test on the new build; it did not recur in 3 startups, 3 more with clicks during startup, or 3 on the previous build. Cause unknown.

"Runtime" means run under Xvfb as `macemutest`. "Build" means compile-only.

### User report (user's machine, not the sandbox)

- The user built basilisk68k with no issues on GCC 16.2.1 and reports sound working with SDL3 audio. Not reproduced in the sandbox. On the latest commit (`b25649f4`), the user reports that the build compiles on GCC 16.2.1, and that internet (Ethernet) and the shared folder (extfs) work.
- The user ran `0e28a4bb` on their machine. It boots, sound works, guest internet works, and Bryce 3D renders graphics repeatedly with no sign of instability. Bryce is the user's chosen 68040 stress test.
- Keyboard in the SDL3 build, on the user's machine: "fully functional".
- Click-to-grab, middle-click release and Ctrl-Return fullscreen (`02bc9299`), on the user's machine: "Mouse grab and ctrl-return both work." Then, "it works too," which I took to mean middle-click release.
- Pointer confinement (`6c460448`), on sway on the user's machine: "it works, well done".
- GTK3 parity (step 5), accepted by the user. A key diff against `d1ded420:BasiliskII/src/Unix/prefs_editor_gtk.cpp` shows only `dsp`, `mixer` (audio, `c06869d8`) and `fbdevicefile` (fbdev, `9e0d344a`) missing, both removed on purpose. The GTK2 editor had seven panes; the GTK3 UI (`src/Unix/ui/prefs-editor.ui`) has six. The SCSI IDs (`scsi0`–`scsi6`) moved from their own tab into the Ports pane, under a "SCSI Ports" frame, which the user kept.
- Heavy-load test (2026-12-04, built from `a28cb66b`, the latest commit then; emulator code as of `548f5d7a`), on the user's machine: Quadra 650, 68040, 64 MB, speed limit off. For about 10 minutes the Mac ran a Bryce render, an Infini-D render, three QuickTime movies and an MP3, all at the same time. That is far more work than a real 68040 could do. The user could not make it crash, and the terminal showed only the usual disk/control driver warnings (see `unimplemented.md`). The only oddity was QuickTime leaving blocks from earlier frames after a menu was held open, which is normal QuickTime behaviour (see Quirks in `unimplemented.md`).

### Build

- Pointer confinement (`6c460448`): `g++-14` build of `src/Unix` gives 0 errors and 0 warnings. The `gcc:16.2.0` container build has not been run for it.
- Default SDL3 build: 0 errors and 0 warnings after `e3699cea` (clean rebuild). Before that, 79 warnings at `0293b6ff`.
- Hotkey removal and click-to-grab (`02bc9299`): `g++-14` build of `src/Unix` gives 0 errors and 0 warnings. The standalone GUI gives 0 warnings and starts under Xvfb with no GTK builder errors. Runtime input was confirmed later on the user's machine (see User report).
- Standalone GUI: 91 warnings at `0293b6ff`. At `4bf49d92`, the `--enable-standalone-gui` build in a scratch copy exits 0 with 0 warnings.
- OSS/ESD removal (`c06869d8`): 0 errors and 0 warnings after a clean rebuild with SDL3 audio only. `config.h` has `USE_SDL_AUDIO 1` and no ESD. `--help` shows no `sdl-audio` or `esd` options.
- GCC 16 (`074c1f03`): `gcc:16.2.0` container, default C++20, no-GTK SDL3 build, clean: 0 errors and 0 warnings. The user's exact version (GCC 16.2.1) was not available. The Ubuntu PPA route failed: Launchpad is unreachable and `gcc-16` is not in noble's archive.
- Dead-code removals (`04595a5a`), `gcc:16.2.0` container, `make clean && make -j8`: `g++ (GCC) 16.2.0`, `EXIT 0`, 0 errors and 0 warnings. Before the fix, the same build failed with `PATH_MAX` undeclared (`main_unix.cpp:94`) and warned at `tinyxml2.h:155` (`-Wtemplate-id-cdtor`) and `extfs.cpp:704` (`-Wdeprecated-enum-enum-conversion`).
- GTK3 with `-std=gnu++20` (GCC 14 host, scratch copy of `src/`): clean, 0 errors and 0 warnings, and it links.
- Non-pthread build (before the fallback was removed): linked with 3 `-Wreturn-type` warnings in `src/dummy/audio_dummy.cpp:112-120`, which is undefined behaviour reachable from `AudioSetInfo` (`src/audio.cpp:203`). Removed with the stubs.
- `--enable-vosf`: 0 errors and 0 undefined references. Booted on 2026-12-03 (see the VOSF entry below).
- Preprocessing after `7f5b16f5`: 56 of 57 68k sources match HEAD. The one difference was an empty `migrate_screen_prefs()` in `src/SDL/video_sdl3.cpp`, a no-op for 68k. Removed in `9e0d344a`.
- Dead-code removals, JIT and generator checks: the `-E -P` output of 115 `src/Unix` translation units was compared with HEAD for `04595a5a`. The generated `cpuemu.cpp`, `compemu.cpp`, `cputbl.h` and `comptbl.h` are byte-identical to HEAD. For `0e28a4bb`, the `-E -P` output of `sigsegv.cpp` (18256 lines) and `compemu_support.cpp` (15583 lines) is identical to HEAD before the PowerPC removal. Preprocessed output of all 66 translation units that include `spcflags.h` or `sysdeps.h` is byte-identical before and after the `ENABLE_EXCLUSIVE_SPCFLAGS` removal. `.text` of 115 objects was compared for the i386 removal: only `compemu_support.o` differs, in `assert(r == 0)` immediates from `__LINE__` shifts.
- i386 removal (`0e28a4bb`): `autoconf` regenerated `configure`. Reconfigured with `--with-sdl3 --without-gtk`, and the generated `Makefile` matches a baseline configure exactly. The `g++-14` clean build exits 0 with 0 warnings. The GCC 16.2.0 container build exits 0 with 0 warnings.
- `USE_NEW_RTASM` removal (`0e28a4bb`): all 199 `LOWFUNC` names in `codegen_x86.cpp` are unique, and the file is 2751 lines. The GCC 16.2.0 container build exits 0 with 0 warnings.
- Always-true SDL version guards (`0e28a4bb`): 0 warnings in the g++-14 tree, the GTK3 copy and the GCC 16.2.0 container. `bincue.cpp` is opt-in, so it was compiled alone with g++-14: 0 warnings, the same size as HEAD, and its disassembly differs only in one `__LINE__` immediate.
- Always-true `USE_SDL_AUDIO` guards (`04595a5a`): the clean g++-14 no-GTK build and the GCC 16.2.0 container build each exit 0 with 0 warnings. `prefs_editor_gtk3.cpp` needs `-DENABLE_GTK` (or `STANDALONE_GUI`) to compile, because that define gates the prototypes in `src/include/prefs_editor.h:25` and `:39-40`. With it, the file compiles with 0 errors and 0 warnings, the same as HEAD.
- Autoconf (`59170b6c`): see the Autoconf section above.
- Accessors (`005c681f`): host clean rebuild with `--without-gtk`, after regenerating `configure`, gives 0 warnings and 0 errors, and no `-lrt` in the link. The `gcc:16.2.0` container build gives 0 warnings and 0 errors. 4M equivalence cases with 0 mismatches. objdump of the standalone copies is unchanged. A headless `--nogui` run with no ROM exits 1.

### Boot and display

- System 7 boots to the colour desktop with audio off (`7f5b16f5`, rechecked after `9e0d344a`, `f86ccd6b` and `0293b6ff`).
- Dead-code removal (`04595a5a`): an Xvfb boot of System 7 (`IICI.ROM`, a 512 MB disk copy, 32 MB RAM, `nosound`, `nogui`) shows a black 640x480 window at 98% CPU. An older binary gives the same black window under the same prefs, so this is a sandbox display issue, not a regression. It is not a boot proof. The user reported the build running on their machine.
- `macemutest` JIT boot (`0e28a4bb`): with JIT on, System 7 disk and `IICI.ROM`, the process ran 45 seconds with no abort. Under gdb, the assert at `compemu_support.cpp:5076` runs and passes, with `comp_pc_p` at `0x40800186`. Without `--fpu true`, both binaries dump CPU state at boot, so that is not a regression.
- Missing ROM, headless, GCC 16.2.0 build (the message is built at `src/Unix/main_unix.cpp:575`): an explicit `rom` path that does not exist prints `ERROR: Cannot open ROM file: /tmp/does-not-exist/MyMac.ROM`. No `rom` line with no ROM in the launch directory prints `ERROR: Cannot open ROM file: ROM`. Both exit 1. Run under Xvfb as `macemutest` on the GTK3 scratch build (the GCC 16.2.0 container was compile-only).
- Missing ROM, GTK3 build (`/tmp/gtk-build`, host `g++-14`, Xvfb as `macemutest`): `--config F --nogui true` and `--config F --nogui` (flag last) both print `ERROR: Cannot open ROM file.` and exit 1. No hang. GUI with no `nogui`: the Settings window opens and waits. Clicking Start shows the info bar "You must select a valid ROM file first." and the window keeps waiting.
- Missing and bad-size ROM (`868ca3fc`): with `--nogui` and a display, the message prints and the process exits 1. In GUI mode with a 100-byte ROM, the dialog shows "Invalid ROM file size..." with a Quit button.
- Headless start with the ROM beside the executable (`934a2c4c`): Start passes the ROM check and logs `Reading ROM file...`. Under Xvfb, clicked with xdotool. Only the audio-missing warning dialog appears.
- OSS/ESD removal (`c06869d8`): headless boot to the desktop under Xvfb. The GTK Audio/Video tab shows only "Enable sound output". The old `dsp` and `mixer` lines print `WARNING: Unknown preferences keyword`.
- `9e0d344a`: `--display` is gone from `--help` and applies only to GTK windows (`src/Unix/main_unix.cpp:489`). `--disable-sdl-video` and `--enable-xf86-dga` are unknown options, so configure warns and ignores them. A legacy `fbdevicefile` line still loads and prints `WARNING: Unknown preferences keyword 'fbdevicefile'`.
- About text (`04595a5a`): compiled with `-DENABLE_GTK`: 0 errors and 0 warnings. `strings` on the object shows "Built with SDL 3 video and audio". The About dialog was not opened.
- `--help` defaults (`04595a5a`): with a prefs file that sets `ramsize 7777777`, `--help` and the unrecognized-option path show `[default=8388608]`, the built-in value from `src/prefs_items.cpp:113`.
- Man page date and README link (`04595a5a`): `.TH` reads "November, 2026". `man` is not installed here, so the change was checked by reading only. `grep -rn vaccinemedia` finds no matches except in this record.

### Input

- Keycodes (`9c586a4d`): runtime check (Xvfb, `keycodes true`): f→3, F10→109, Escape→53, a→0, Home→115, Left→59, Insert→114, Pause→113, PrintScrn→105, Right→60, Up→62, KP Enter→76.
- Mouse and ADB (`f86ccd6b`): runtime, xdotool moves the Mac cursor.

### Network

- Runtime: `ether slirp` boots System 7 to the desktop (`0293b6ff`). `ether eth0` prints `WARNING: Unknown Ethernet device type eth0, Ethernet disabled`, and boot continues. `ether tun` with a stub `etherconfig` boots to the desktop with `CAP_NET_ADMIN`.
- slirp: vendored libslirp 4.9.7 (`src/libslirp/`) with a glib-free shim (`compat/glib-compat.c`). Glue is `src/Unix/slirp_glue.cpp`. Checked by a clean build with no libslirp warnings, an ASan/UBSan harness with 0 failures, and an emulator smoke test where a hostfwd accepts a TCP connect. Guest internet works on the user's machine (see User report).
- sshpty: build only.

### gdb stub

The stub replaces cxmon (`f32f0127`). Details are in the GDB section of `unimplemented.md`.

- Enabled by `--gdb-port` or the Ports pane. Listens on `127.0.0.1`. Halts at reset until gdb connects. The wire is big-endian, so gdb needs `set endian big`.
- Runtime, checked: `?`, `g`/`G`, `P` (`873b778d`), `m`/`M`, `Z0`, `s`, `c`, Ctrl-C (`S02`), `k`, disconnect while halted, bad checksum (`-`), out-of-range `m` (`E01`), and no listener when the port is unset.
- Z1 hardware breakpoints (`2d3544b4`) are stored apart from Z0. Clearing a Z0 keeps a Z1 at the same address.
- Reset-PC breakpoint (`7579aaf2`): a plain `c` reports `S05` at `0400002a` with PC unchanged. The next `c` runs on. `s` from reset executes one instruction.
- SIGSEGV path (`f32f0127`, with `ignoresegv false`): halted with a client, running, and with no `--gdb-port`. Each case prints `Caught SIGSEGV`, the client gets `W00`, and the process exits without hanging.
- ASan/UBSan: 0 ASan errors and 0 frames in `gdb_stub`. The UBSan findings (misaligned x86 accessors in `sysdeps.h` and a negative shift in `readcpu.cpp` `handle_merges`) are fixed in `9f4f4f88`.

### Standalone GUI

- `934a2c4c` broke the standalone link. Fixed in `825ae24b`: `make BasiliskIIGUI` exit 0, and the default and `--without-gtk` builds exit 0 with 0 warnings.
- GTK CRITICAL warnings are fixed in `825ae24b`. Under `xvfb-run` inside `dbus-run-session`: 0 CRITICAL messages, and a second instance prints `Another instance of Basilisk II is running, quitting...` and exits 0. `xvfb-run` alone does not start a session bus, so the single-instance check needs `dbus-run-session`.
- Deprecated GLib aliases (`4bf49d92`): under Xvfb in `dbus-run-session`, 0 CRITICAL and the second instance exits 0. The Start → child RPC wait loop was not run.
- Runtime: the GUI opens. Start launches BasiliskII from the GUI's directory with `--gui-connection`, and the child boots System 7 to the desktop.

### Other removals (verification detail)

- cxmon (`f32f0127`): `main.cpp` lost an `#include <stdlib.h>`. Not verified. The default build never used cxmon.
- PowerPC (`0e28a4bb`): `autoconf` on the new `configure.ac` gave the same 36 warnings as HEAD at the time. The clean g++-14 build of `src/Unix` exits 0 with 0 warnings. The GCC 16.2.0 container build exits 0 with 0 warnings. The binary starts with `--nogui` and no ROM, prints `ERROR: Cannot open ROM file: ROM`, and exits 1.
- i386 (`0e28a4bb`): runtime under Xvfb as `macemutest`, JIT on, `IICI.ROM` with the System 7 disk, 45 s: exit 124 (timeout), no crash and no abort.
- The `#else` arm of `prefs_unix.cpp` (`04595a5a`): the `-E -P` output is identical to HEAD (25511 lines). The clean g++-14 no-GTK build exits 0 with 0 warnings.
- `bincue.cpp` and `prefs_editor_gtk3.cpp` (`04595a5a`): see the Build section above.
- `gencpu.c` and `gencomp.c` include `sysdeps.h`, but the removals were disabled blocks only. Generator output was not compared again for `04595a5a`.

### Settings window and GTK removal

- Build, after GTK removal: `autogen.sh`, then `configure --enable-standalone-gui --with-gtk=3`. The old flag prints `WARNING: unrecognized options: --with-gtk` and configure continues. A clean `make -k -j2` gives 0 errors and 0 warnings. `ldd` on `BasiliskII` and `BasiliskIIGUI` lists no GTK, GDK, GLib, GIO, GObject, Pango or Cairo library.
- Runtime, under headless sway (Wayland), as `macemutest`, with the IIci ROM and a fresh copy of the System 7 disk:
  - `--nogui true`: boots to the System 7 desktop.
  - `--nogui` with a missing ROM: prints `ERROR: Cannot open ROM file: /tmp/no-such-dir/MISSING.ROM` and exits 1.
  - Embedded settings window: the Volumes pane shows the configured disk. Start boots the desktop.
  - Embedded settings window with a 100-byte ROM: Start passes the ROM check, then the error window shows "Invalid ROM file size. Basilisk II requires a 512K or 1MB MacII ROM." with a Quit button. Quit exits the process.
  - Standalone `BasiliskIIGUI`: Start spawns `BasiliskII --gui-connection`, which boots the desktop. The GUI exits when the child exits.
- `dist/` removal (`3f368095`): `autogen.sh`, then `configure --enable-standalone-gui`, `make clean`, and `make -k -j2` give 0 errors and 0 warnings with g++-14. `make install DESTDIR=...` installs `BasiliskII`, `BasiliskIIGUI`, the man page, `keycodes` and `tunconfig` with exit 0. `make -n uninstall` has no desktop or icon lines. `git grep` finds no `dist/`, `APP_ID` or `STR_APP_*` references.
- Cosmetic fixes (`04add558`), verified under headless sway (1920x1080 output) with a virtual pointer and screenshots: the selected Volumes row is filled from y=165 to y=187, with the old 17 px bar measured in the 23 px row. The "Resolution (0x0 = Desktop Res):" label ends before the field, and the fields in the pane sit at x=250. A `screen win/1920/1080` config shows `0 x 0`.
- Not run: the volume drag reorder, the About dialog, and the `gcc:16.2.0` container build of this tree.

### CMake port (step 3)

- `config.h`: the CMake macro set matches the autotools `config.h`. The only difference is `AC_APPLE_UNIVERSAL_BUILD`, an Apple-only macro.
- Generated sources are byte-identical to the autotools output: `cpuemu.cpp`, `cpudefs.cpp`, `cpustbl.cpp`, `cputbl.h`, `compemu.cpp`, `compstbl.cpp`, `comptbl.h`, `cpuemu_nf.cpp` and `cpustbl_nf.cpp`.
- Compile commands: in the default build, all 122 match the autotools `make -n` commands per file on defines, `-I` directories, `-g -O2`, `-fwrapv`, `-fno-merge-constants`, `-fno-gcse-sm` and `-fno-strict-aliasing`. In the GUI build, all 16 `-DSTANDALONE_GUI` commands match.
- Object set: the `BasiliskII` link has the same object files as autotools, including the 24 `PART_N` and `NOFLAGS` variants and the 31 libslirp objects. The `-no-pie` link option and the SDL3 link flags match.
- Build: 0 errors and 0 warnings for the default build, `ENABLE_STANDALONE_GUI=ON`, `ENABLE_JIT_COMPILER=OFF` with `FPE=uae`, `ENABLE_VOSF=ON`, and the build from the repo root. The `gcc:16.2.0` container build with the standalone GUI on gives 0 warnings and 0 errors.
- Options: `FPE=x86` stops with "FPE must be auto, ieee or uae". `ADDRESSING=banks` disables the JIT with the autotools message. `FPE=uae` with the JIT forces IEEE, as autotools does. `ENABLE_VOSF=ON` defines `ENABLE_VOSF`. `WITH_LIBVHD=ON` stopped with a find_library error, because libvhd is not installed in the sandbox. The option is removed since (see Closed by decision).
- Runtime, as `macemutest` under Xvfb: System 7 boots to the desktop with the CMake binary with JIT on (the screenshot matches the autotools binary), with JIT off, and with VOSF on (no fallback message). `BasiliskIIGUI` opens the settings window on the Volumes tab.
- Install: a `DESTDIR` install puts `BasiliskII`, `BasiliskIIGUI`, `BasiliskII.1`, `keycodes` and `tunconfig` at the autotools paths. `uninstall` removes all five.
- Bug found and fixed during the port: the GAS probe put a real newline in its asm string, because CMake re-processes `\n` in macro arguments. `HAVE_GAS` came out empty, the JIT was silently off, and `newcpu.cpp` got 5 format warnings. The probe now uses a single `.p2align` directive.

### x86 FPU core removal (`251e87bc`)

- Deleted `src/uae_cpu/fpu/fpu_x86.cpp`, `fpu_x86.h` and `fpu_x86_asm.h`, and every `FPU_X86` branch in the shared FPU code: `core.h`, `rounding.h`, `rounding.cpp`, `flags.h`, `flags.cpp`, `exceptions.h`, `exceptions.cpp`, `types.h`, `impl.h`, `fpu_ieee.cpp` and `compiler/compemu_fpp.cpp`. The `USE_X87_ASSEMBLY` branches of the IEEE core and the native-flags code of the UAE core stay, because those cores still use them.
- Verification: `gcc -E -P` output of all 348 translation units is identical before and after, whitespace-normalized, in three configs: the default (JIT on, IEEE, standalone GUI on), JIT off with IEEE, and JIT off with UAE. The three builds with g++-14 are warning-free. No `FPU_X86` or `x86_control_word` tokens remain in the preprocessed output.
- Left: two `FPU_USE_X86_ROUNDING_*` defines inside the `#if 0` block in `rounding.h`. The block is never compiled.

### Tests after the rebrand (2026-12-01, `a5e34237`)

Run as `macemutest` under Xvfb unless stated.

- **Build.** `build_release`, incremental after the `config.h` edit: 0 warnings, 0 errors. `build_debug` (`-O0 -g`, clean): 0 warnings. `gcc:16.2.0` container on a copy of `src/` at `a5e34237`, standalone GUI on: `GNU 16.2.0`, 0 warnings, 0 errors.
- **Boots.** Release build, JIT on: System 7 desktop. Debug build, JIT off: System 7 desktop. The word accessors (`005c681f`) run in both.
- **`--config` XPRAM copy.** With a legacy `.basilisk_ii_xpram` beside the prefs file and no `.basilisk68k_xpram`, the copy is made and is byte-identical (`cmp`). With the new file already present, the legacy file does not replace it: contents and mtime are unchanged.
- **Volume drag reorder.** With two volumes, dragging the second row onto the first swapped them. File > Save Settings wrote the `disk` lines in the new order. The first save failed with "Permission denied" because the test prefs file was root-owned. That was a test setup error, not a product bug.
- **About dialog.** Checked at `58f36400`. The later string removal touches none of its code.
- **Odd PC (`unimplemented.md`).** Reproduced with the gdb stub, JIT off, from reset with SR `0x2700`. `BRA.s *` (`60 FE`) at odd `0x11001` ran across three stop samples with PC `0x11001` and A7 `0x2000` unchanged. An even-address control at `0x11010` behaved the same way.
- **Guest-side "V2.0" board revision: checked (2026-12-03).** Release build, IIci ROM, at the desktop: the gdb stub read the whole ROM from `0x4000000` (Mac `ROMBase`). The slot ROM at its end holds "Basilisk68k Slot ROM", "Christian Bauer", "V2.0", "BasiliskII" and the build date (revision level at Mac `0x407fae8`). The vendor and part-number strings were the upstream ones; they are changed in the entry "Standalone GUI `--config` and slot ROM vendor strings". GCC 16.2.1 was built by the user (see User report).
- **`-DENABLE_VOSF=ON` re-run (2026-12-03).** Release build with VOSF and the standalone GUI, 2 warnings, both VOSF-only: unused parameter `pitch` in `init_sdl_video` (`src/SDL/video_sdl3.cpp:522`) and unused function `vosf_set_dirty_area` (`src/CrossPlatform/video_vosf.h:325`). As `macemutest` under Xvfb, IIci ROM, 256 colours at launch, JIT on: booted to the desktop, Monitors B&W → Thousands → B&W → Thousands redrawn each time, Special > Shut Down exits. This also covers the VOSF path of the frame buffer fix (`2ce1c047`). Both warnings are fixed in `e85036a6`.

### Fixed during the warning audit (2026-12-27)

Moved from `audit.md`. None of these was a compiler warning.

- **Shared folder, folder move or rename** (`7932adfd`; dates from upstream `92be3b67`, 1999). Subfolders of a moved folder could no longer be found by directory ID (`PBGetCatInfo` -120). `fs_cat_move` and `fs_rename` left the children's `parent` pointers on the old item; `swap_identities()` now swaps `id` and those pointers. A guest test then matched the HFS boot volume (release and ASan/UBSan, IIci ROM).
- **Cue sheet times** (`9f95b07f`). `parse_msf` overflowed a signed `int` on a huge minutes field. Times are limited to 99:59:74 and four digits per field. Found by fuzzing (32000 inputs; only about 5% got past the parser), clean over 30000 after. In the emulator a cue/bin with data and audio tracks worked.
- **Partition start** (`affef641`). `disk.cpp` and `cdrom.cpp` read it as a signed `int`, so `0x80000000` or more went negative. Now unsigned. 100000 random partition maps and file sizes gave no reports; partitioned disk and CD work in the emulator.
- **CPU generators** (2026-12-29, `-fanalyzer`). `read_counts()` in `gencpu.c` and `gencomp.c` stored an uninitialized `count` when there is no `frequent.68k`. Nothing read the values. `count` now starts at 0, as in FS-UAE's `gencpu.cpp`. The generated CPU sources are byte-identical.

### Version 3.4

- Version 3.4 (by the user's request, 2027-01-01) is released: tag `v3.4` at `52033837`, asset `release.tar.bz2`.

### Version 3.3

- Version 3.3 (by the user's request, 2026-12-30) is released: tag `v3.3` at `65590090`. It is one string, `VERSION_NUMBER` in `src/core/version.h` (plus `project()` in `src/Unix/CMakeLists.txt`); the three separate number constants are gone.

### After 3.2.5 (2026-12-30, released in 3.3)

- **Input source setting** (`f171d6d2`, pref `soundinputdevice`). The user recorded from a monitor in MacOS in 16-bit stereo and reported it sounds as good as the source.
- **File Sharing failed to turn on** (`7ebc4c01`, `183a8577`; "File sharing could not be enabled" in 3.2.5). The MacOS B-tree Manager lengthens `AppleShare PDS` by writing the FCB directly; `fs_close` dropped that length, so File Sharing found the file damaged and deleted it. It is now kept on close. This replaces the two stopgap workarounds matched on the program name (`a16afac7`, `1b5e6515`), which are removed. File Sharing starts on 7.1 (two shared folders) and 7.6.1 and leaves a 96 KiB PDS in each shared folder. The user confirmed reboot and large copies on `7ebc4c01`, which still had the workarounds.
- **Warnings** (`894d9b53`). GCC 16 with `CLAUDE.md`'s flags plus `-fanalyzer-assume-nothrow` (nothing throws; without it the analyzer reports false leaks) is clean outside `src/imgui`. ImGui's warnings are left alone (user), and the analyzer runs out of memory on `imgui.cpp` and `imgui_draw.cpp`.
- **libslirp undefined behaviour** (`6f386018`): misaligned queue access and a null pointer offset. 14 traffic types through `slirp_glue` run clean under ASan/UBSan, old and new alike; AppleBridge worked from a 7.6.1 guest. Debug builds are warning-free outside `src/imgui`.

## Closed by decision

These are accepted, and no further work is planned. The user made each decision.

- **`--enable-fpe=x86` removed in the CMake port.** The user chose "Remove the x86 option" after the history was checked. The `configure.ac` guard required `HAVE_I386`, which x86-64 builds set to no, so the option failed on x86-64 before `0e28a4bb` as well. `src/uae_cpu/fpu/fpu_x86.cpp` also fails to compile on x86-64 with 44 errors, in both the pre-removal and the current tree. The earlier note here, that it was "valid on the only supported platform", was wrong. The user then chose to delete the unused sources. They are deleted in the x86 FPU removal below.

- **VHD disk images removed.** The user chose "let's carefully remove it" after the VHD support was reviewed. `src/Unix/vhd_unix.cpp` was glue for the external libvhd library (the blktap project). It was added in `76652527` (2010, Geoffrey Brown) and generalised in `17aabc4c` (2013). It contains no qemu code. Removed with it: the `WITH_LIBVHD` option, its `HAVE_LIBVHD` config line, the `disk_vhd_factory` registration and declaration, the libuuid link, and the readme entry. libvhd was not vendored, was not in the repo, and was not installed in the sandbox. The CMake port only checked for the library, never for `libvhd.h`. Verified: the default build's preprocessed output (126 translation units) matches the baseline except for one removed line, `extern disk_factory disk_vhd_factory;`, in `sys_unix.cpp` and `disk_sparsebundle.cpp`. The default and standalone GUI builds are warning-free.
- **GTK3 removed.** The user said "let's remove gtk3 now" after the ImGui editor was verified. No GTK or GLib library is linked.
- **`dist/` removed.** The user asked "do we even need the dist folder?" and chose "Remove dist/ and its install lines (Recommended)". The package metadata was for desktop integration only, and its screenshots pointed at an upstream CDN path that this flattened repo no longer has.
- **Dark-only settings window.** The user chose "Dark only, drop theme following" over adding a light theme. The GTK editor followed the desktop's dark/light setting over D-Bus, and that is dropped.

- **`ad53edfc` and `59170b6c` kept on master**. Both were pushed without a recorded push instruction. The user chose to keep them. The `autoupdate` mishap during the autoconf change was disclosed, and the result was verified.
- **`BII_CROSS_SOCKLEN_T` removed from `src/Unix/configure.ac`**. It was an `AC_ARG_VAR` default that nothing read. The old cross branch it fed was dead code. Verified: `autogen.sh` 0 warnings, `configure` exit 0, `./configure --help` no longer lists it, and a clean in-tree `make` gives 0 warnings and 0 errors.
- **Vendored code left as is**: `src/libslirp/` (including its Windows `_WIN32` arms), `src/Unix/m4/gettext.m4`, `src/Unix/config.guess`.
- **`--with-sdl1` error guard** in `configure.ac` is kept, so an old script gets a clear message. `--with-gtk` went with GTK3. `--with-gtk=3` now prints the unrecognized-option warning.
- **`--enable-fpe=x86`**: superseded. The option is removed in the CMake port (see the CMake port verification entry above). The earlier claim that it was valid on x86-64 was wrong.
- **Relative mouse mode removed (`6c460448`).** The user chose this after I explained that relative mode only served click-to-grab and caused the jumps. The user asked whether the pointer could stay in the window, and then said "yes, let's do it." Confinement uses `SDL_SetWindowMouseGrab`.
- **Keyboard and gamepad share one Mac key state.** A release from either source can end a key the other still holds. Accepted as is on 2026-12-02, with no code change (`7e92fe8b`).
- **Multiple monitors dropped (2026-12-04).** The plan was a second window with its own resolution, shown to the Mac as a second monitor. It never got past planning, and no code was changed. The user dropped it rather than rework the SDL3 video code for it. `multimon_plan.md` is deleted; it is in the history up to `e14527bf`. Revived as a bolt-on on 2026-12-08 and done in `caf0f261`; see "Up to three Mac screens" below.
- **`test` branch deleted (2026-12-02).** The user chose "Delete it locally and on origin". It held one untested commit, `c80885d9` ("Experiment: redraw thread at 90 Hz instead of 60 Hz"), on top of `715415d6`. `origin/test` is deleted. There was no local branch in this clone.
- **Quadra 900 ModelID note deleted (2026-12-02).** The inherited TODO said that System 7.1 with the Quadra 900 ModelID (1 MB ROM) put a strange value in 0x108 (`MemTop`). No System 7.1 image is available. The user chose to test with 7.6.1 and delete the note if 0x108 looked normal. Debug build, Q900.ROM, `modelid 14`, 64 MB, with a gdb hardware watchpoint on 0x108 from `Start680x0`: the ROM writes `0x04000000` (= `RAMBaseMac + RAMSize`) at PC `0x400016e`. Early boot code at `0x2ff9aec`/`0x2ff977c` writes `0x06000800` and restores `0x04000000` 70 times. Mac OS code in RAM then sets `0x002B7BD0` (PC `0x41104`) and keeps switching between that and `0x04000000` (PCs `0x361ce`/`0x361e0`). On the desktop it reads `0x002B7BD0`. The IIci ROM with `modelid 5` reads `0x002AA3D0` on the desktop, so the value below top-of-RAM comes from Mac OS on both models and is not specific to the Quadra 900. The emulator's own write is correct. System 7.1 itself is not tested.
- **Quadra 900 ROM dropped (2026-12-02).** The user moved to the Quadra 650 ROM and asked to stop all Quadra 900 work. Nothing below was committed. Findings, for the record:
  - The Q900 ROM waits about 4 s at the grey screen at every boot, and MacBench reports a divide-by-zero error (#126) with its Quadra 630 row at 0.00.
  - PRAM was reinitialised at every boot: the `CLKNOMEM` emulop (`src/emul_op.cpp`) clobbers D2 on reads, so the ROM's 'NuMc' validity check failed. A scratch fix that keeps D2's other bytes made the check pass, but the wait and the MacBench error stayed.
  - Theory, not confirmed: every XPRAM write from this ROM decodes as register 0x01 (D1 = `0x00008438`), overwriting the byte that holds the wait flag.
- **Quadra 650 alert sounds: not a bug (2026-12-03).** The 2026-12-02 report of no alert sounds with the Quadra 650 ROM was a false alarm; the user confirmed alert sounds worked all along. The item is removed from `plan.md`. Do not reopen it.
- **Quadra 650 keeps reporting as a Quadra 900 (2026-12-03).** The user chose to keep `modelid 14` as the safer option rather than add `modelid 30`. See `unimplemented.md`, Quirks.
- **No full CPU core replacement (2026-12-03).** The user ruled out replacing the vendored UAE core with fs-uae's: too much work has gone into the current core. It is improved in place instead. Single pieces of fs-uae may still be ported. The full-replacement plan, `fs-uae_plan.md`, was deleted on 2026-12-04; it is in git history, and its MMU notes moved to `plan.md`.
- **ARAnyM not used (2026-12-04).** The user forked `aranym/aranym` as `nerdistmonk/aranym` to see whether it could help, since its CPU core and JIT come from the same Basilisk II line as ours and it has a 68040 MMU (`src/uae_cpu/cpummu.cpp`). It has no 68030 MMU, and its build refuses the MMU and the JIT together. The user decided not to use it at all: "we made it this far without it". fs-uae stays the only reference.
- **FPU stays on host long doubles (2026-12-03).** The user chose to keep the current FPU and fix its bugs one at a time, over a SoftFloat `floatx80` hybrid (several sessions, slower, JIT FPU compilation off) or fs-uae's full core. See `unimplemented.md`, Quirks.
- **2^-140 storage form left as is (2026-12-03).** The user chose "Option 1": keep storing a tiny single- or double-rounded result normalized, rather than in fs-uae's unnormalized form. The value is the same; only FMOVE.X/FMOVEM bits differ. The options not taken: a per-register flag with a conversion on FMOVE.X/FMOVEM (interpreter only), or that plus handing those instructions to the interpreter when the JIT is on. See `unimplemented.md`, Quirks.
- **JIT FPU flags left untracked, as in fs-uae (2026-12-03).** The user said "Do like fs-uae does if it's harmless". fs-uae's x86 JIT (`jit/x86/compemu_fpp_x86.cpp`, `MAKE_FPSR`) keeps only the result for the condition codes and never touches the exception byte; exact flags need its JIT FPU option off. Ours matches: the 30 `fputest4` failures with the JIT FPU compiler on are all flags, with right values and condition codes, and with `jitfpu false` (JIT on) `fputest4` has 0 failures (Quadra 650, verified in the guest). Effect: a program that reads the FPU's exception or accrued flags misses them for JIT-compiled ops; emulator stability and results are unaffected. No code change. See `unimplemented.md`, Quirks.
- **MMU port and A/UX dropped (2026-12-04).** The user said "Let's drop it then" after hearing that A/UX needs much more than an MMU. The A/UX kernel drives the Mac's chips directly (SCSI controller, VIA timers, SCC serial), and basilisk68k emulates none of them; it patches the ROM to use its own drivers. Without A/UX, the MMU would serve only System 7 Virtual Memory, RAM Doubler, some low-level debuggers and MachTen, at the cost of the largest change left in the core and no JIT while it is on. Nothing was changed in the code; the 68030 and 68040 MMU instructions stay on fs-uae's non-MMU path (`mmu_op30` and `mmu_op` in `newcpu.cpp`). Findings with the user's A/UX 3.0.1 Installation Boot Disk (DiskCopy 4.2, System 7.1) and the A/UX 3.0.1 CD image, on the release build of `85e9096d`:
  - IIci ROM (`modelid 5`): the floppy boots and "A/UX Installer Startup" runs, but says "I'm sorry, but I can't find a volume which looks like an installation CD", with the CD image attached either as `cdrom` or as a read-only `disk`. Probably it looks for a SCSI CD drive, which basilisk68k has only as a pass-through to a host SCSI device; not confirmed.
  - Quadra 650 ROM (`modelid 14`): the floppy's System 7.1 bombs during startup with system error 12 (unimplemented trap, `DSErrCode` at 0xAF0). Expected, not a bug: the user says a Quadra 650 cannot boot System 7.1 without its own enabler; System 7.5 is the first universal release. Do not reopen it.
  - The user's "instruction error" was not reproduced, and the setting they used was not established.
- **Space Cadet pinball crash dropped (2026-12-04).** Seen once during the frame buffer fix (2026-12-03): the guest crashed after quitting Full Tilt! Space Cadet pinball mid-play, on the binary before `a05f11f9`. Neither the user nor any session saw it again. The user called it "probably just a freak thing" and dropped it.
- **First outside review of v2.4 (2026-12-07).** KnuddlMac on the E-Maculation forums, "basilisk68k vs. Basilisk II on Linux", put basilisk68k up against kanjitalk755's Basilisk II `cd4d150`. It tested the v2.4 release build (`efd71093`), before the TUN/TAP rework. Setup: System 7.6.1, `modelid 5` (68030 + FPU), 64 MB, the reviewer's MPW SC builds of netlib `paranoia.c` run through ToolServer. Our own paranoia test (Retro68, FPU instructions directly) never calls SANE, which is why it missed the review's first finding. The four entries below are its findings (SANE with the JIT on, the 68881 paranoia defects) and the JIT side findings from the SANE fix. Its other findings (JIT speed, a bridge on a spare card, a stable Ethernet address, bridged taps with Docker) have their own entries further down.
- **SANE with the JIT on fixed (2026-12-07).** From the first outside review of v2.4: paranoia built for SANE (`_FP68K`/`_Elems68K`) failed with the JIT on (Radix 1, `1/1.000..1 >= 1`, non-monotonic sqrt, then a stall) and passed with it off; Basilisk II gave the same output, so the bug was inherited.
  - Reproduced with a new SANE-only paranoia build, `claude/cputest/paranoia/build-sane.sh` (Ubuntu's m68k cross-compiler and a small runtime in `paranoia/sane/`; no Docker). JIT off: 1 flaw. JIT on: "failures 3, serious defects 4, defects 1, flaws 1".
  - Narrowed with `jitblacklist` (new `JITBL=` in `run.sh`) to compiled `SEQ Dn`, in the runtime's `seq; smi; svs` right after `_FP68K` returns.
  - Cause: `raw_reg_to_flags_FLAGGEN` (`src/uae_cpu/compiler/codegen_x86.cpp`), the LAHF path used on x86-64 hosts with `lahf_lm`, did `xchg al,ah` on the register caching FLAGTMP and left it swapped. The register allocator still treated it as FLAGTMP, so a second flag reload in the same block read N, Z and C from the wrong byte. Fix: swap back after the `sahf` (XCHG leaves the flags alone).
  - New guest test `cputest5` (MOVE to CCR, then `seq; smi; scs` at the start of a block, 1000 calls per value). Before: with N set, the compiled SMI gave 0 on 989 of 1000 calls (`bad 4`). After: `bad 0`.
  - After the fix, SANE paranoia with the JIT on gives a report identical to the JIT-off one (1 flaw, "Satisfactory though flawed"). All cputest apps match the baseline on the IIci and the Quadra 650 with the JIT on (`fputest4`/`5`/`6`: 30/26/3 and 30/27/3, all known).
  - Side findings were the JIT side findings item in `plan.md`, now closed (below).
- **JIT keeps V through the Z fix-up (2026-12-08).** Side finding from the SANE fix (formerly the JIT side findings item in `plan.md`), confirmed at runtime and fixed with the user's approval.
  - Cause: `raw_flags_set_zero_FLAGREG` (`src/uae_cpu/compiler/codegen_x86.cpp`), reached through `set_zero` on the LAHF path (x86-64 hosts with `lahf_lm`, where BSF is not usable for Z), rebuilt Z with `and`/`xor`/`or`, which clear OF, and SAHF does not load OF. So compiled ADDX, SUBX and NEGX (when Z is needed) and BTST, BCHG, BCLR and BSET lost V.
  - Fix, as in fs-uae (`jit/x86/codegen_x86.cpp`, lines 1598-1609 of the user's upload): `SETO AL` before the `and`, `cmp al,-127` before the SAHF.
  - New guest test `cputest6` (13 cases: ADDX .b/.w/.l with and without X, SUBX, NEGX, BTST immediate and register, BCHG; MOVE to CCR, the op, then MOVE from CCR, 1000 calls each, against a flag model in `cputest6.py`). JIT off: `bad 0`. JIT on, before: `bad 24`, V clear on 989 of 1000 calls in every case with V set. After: `bad 0`.
  - After the fix, with the JIT on: every cputest app matches the baseline on the IIci and the Quadra 650 (`cputest6` `bad 0` on both; `fputest4`/`5`/`6`: 30/26/3 and 30/27/3, all known), and the SANE paranoia report is identical to the JIT-off one (1 flaw).
- **68881 paranoia defects are build artifacts, not emulator faults (2026-12-08).** From the first outside review of v2.4: the reviewer's MPW SC `-mc68881 -elems881` paranoia reported 64-bit precision, guard-digit SERIOUS DEFECTs, `X*Y != Y*X` and a hang at the `X^((X+1)/(X-1))` pow test on basilisk68k and Basilisk II alike (JIT off); only the sign of `0^0` differed. No code change. Checked in the guest with MPW 3.5 (the user's upload), IIci `modelid 5` and Quadra 650 `modelid 14`:
  - **The double build reproduces the review.** With `-mc68881`, arithmetic runs in the FPU's 80-bit registers but `double` variables are stored in 64 bits, so paranoia sees mixed precision: the 64-bit precision report, the guard-digit and `X*Y` defects. The hang: `1+2^-63` stores as 1.0, so Z = 2/0 = +Inf, and paranoia loops forever calling `pow(1.0, +Inf)` (NaN from the ROM's Pack5). A real 68881 does the same.
  - **The reviewer's shim misreads its arguments.** MPW SC with `-mc68881` passes unprototyped (K&R) floating-point arguments as 12-byte extended, while the shim's prototyped `double` functions read 8 bytes, so for example -1.0 arrived as `bfff000080000000`.
  - **An extended-storage build is clean.** The same source with FLOAT as `long double`, the shim in `long double` and `L` printf formats: "No failures, defects nor flaws ... Excellent!" on the IIci and the Quadra 650, JIT off and on. The IIci's JIT-off and JIT-on reports are byte-identical, and so are the Quadra's.
  - **IIci-only printing of extreme values is the ROM's.** On the IIci, 2^-16382 prints as `1e-4915` (with the overflow flag), E0 as `1e-4927` and the largest value ends `...176e+4932`; the Quadra prints them correctly. printf formats through `_FP68K` B2D, and the IIci ROM's Pack4 uses the FPU: for tiny values it needs 10^4949, builds it as 10^3296 x 10^1648, and that overflows. A gdb trace of all 1,260 FPU register operations inside Pack4 (break on `fpuop_arithmetic`), replayed through fs-uae's SoftFloat, gave 0 mismatches in results and exception flags. Unicorn running the same ROM code gives the same digits. So real hardware prints the same.
  - **The Quadra's E0 prints as 2^-16445, not 2^-16446:** the known odd-denormal limit in `unimplemented.md` (the x87 drops the last bit).
  - **0^0.** Ours prints `(-0.0e+00)^(0.0e+00) yielded NAN(037)` (a WARNING, not counted as a failure, defect or flaw). A guest app calling the IIci ROM's `_Elems68K` XPWRY (0x8012) directly gives +NaN(037) (`7fff 4025000000000000`, NANPOWER) with the invalid-operation flag for (+0)^0, (-0)^0 and (-0)^(-0); the ROM builds this NaN with integer moves (no FPU arithmetic on that path), so its sign is the ROM's and real hardware matches. The printed base `-0.0` is right: the 68881 keeps the sign of zero (fixed here in `a222c0cf`). kanjitalk755's `cd4d150` still writes every zero as +0 on FMOVE.X stores and loads (`extract_extended`, `make_extended` in `fpu_ieee.cpp`), so it would print the base as `0.0`. Inferred: the review gives no Basilisk II output to confirm it.
  - **Harness:** `claude/cputest/paranoia/mpw/` (see Environment in `plan.md`). The extended variant is `paranoia64.c`.
- **JIT side findings closed (2026-12-08).** The three leftovers from the SANE fix (formerly the JIT side findings item in `plan.md`), each checked at runtime first; the two code fixes were made with the user's approval ("go ahead"). Runtime checks read the JIT's tables from the running emulator's memory (`/proc/<pid>/mem`, addresses from `nm`) during `cputest6` runs, IIci `modelid 5`, JIT on.
  - **`jitblacklist` ignored every range after a `,`.** `merge_blacklist` (`src/uae_cpu/compiler/compemu_support.cpp`) applied the range, then did not step past the `,`, so the next `read_opcode` failed and the merge stopped (its "blacklist merge failure!" goes to a `write_log` that is a no-op in this file, so nothing showed). With `d000-dfff,e000-efff`: before, `compfunctbl` for `add.l d0,d1` (d280) was NULL but `lsl.l #1,d0` (e388) was still compiled; after, both are NULL, and `d000-dfff;e000-efff` gives the same. Fix: step past either separator. fs-uae has no `jitblacklist`; the format is Basilisk II's.
  - **`raw_flags_init_FLAGGEN` typo fixed, no behaviour change.** It assigned `FLAG_NREG1_FLAGGEN` twice and never `FLAG_NREG3_FLAGGEN`; now all three, as in fs-uae (`jit/x86/codegen_x86.cpp`, lines 1694-1706 of the user's upload). Harmless before: `have_lahf_lm` starts `true` and is only ever set to `true` (fs-uae is the same), so the non-LAHF branch never runs, and on the LAHF branch the wrong line wrote `FLAG_NREG3_FLAGREG`, which equals `FLAG_NREG1_FLAGREG` (both 0). GCC had folded the never-written `FLAG_NREG3_FLAGGEN` to the constant 0, which is the value the LAHF path needs. Read at runtime after the fix: NREG1/2/3 all 0.
  - **The crash with 8000-ffff blacklisted came from the flag reload bug, fixed in `9ab899d2`.** SANE paranoia, JIT on, `JITBL=8000-ffff`: the binary built from `904840d5` (just before that fix) reported "failures 3, serious defects 4, defects 1, flaws 1", then logged "Illegal instruction: 00e0 at 03fcfdca" 3,447 times and segfaulted. The current binary, run twice: the JIT-off report (1 flaw), no illegal instructions, a clean shutdown. Also checked, since blacklisted opcodes are run through `nfcpufunctbl` inside compiled blocks: every one of its 44,677 non-illegal entries is the handler for the same opcode as `cpufunctbl`'s.
  - After the fixes, with the JIT on: `cputest6` `bad 0`, `fputest4`/`5`/`6` 30/26/3 (all known), SANE paranoia 1 flaw ("Satisfactory though flawed"). Release and the four warning builds: 0 warnings.
- **JIT speed gap to Basilisk II accepted (2026-12-08).** From the first outside review of v2.4: in its 20 MPW SC compiles the interpreter was level with Basilisk II (12.6 s against 11.7-13.5 s), but with the JIT on Basilisk II was about 12% faster (2.7-3.0 s against 3.3 s). The tested build (`efd71093`) predates this week's JIT flag fixes, so they are not the cause. The user accepted the gap as the likely cost of the accuracy fixes chosen over speed, each small but adding up, for example: JIT `.X` loads and FMOVEM restores sent to the interpreter (`b5e615fa`), the NaN check around compiled FPU arithmetic (`da7b41e0`) and the FPCR rounding control word loaded around compiled FPU ops (`e9a2ad1d`). Not measured or profiled here, by the user's choice.
- **Bridge on a spare card documented (2026-12-08).** From the first outside review of v2.4: the reviewer bridged the tap onto a second, unused card with no address on the host side, so the host's own connection was untouched. Added "A spare card instead" to `docs/bridging.md` (user's approval, "go ahead"): NetworkManager makes `br0` with `ipv4.method disabled ipv6.method disabled` and a `br0-wired` port for the spare card, after turning off autoconnect on any connection the card already has; networkd uses the same four files with `Name=enp4s0` and a `05-br0.network` that has `LinkLocalAddressing=no` and `IPv6AcceptRA=no`. Docs only. Verified in private network namespaces (veth pairs as the two cards, the main card on a static address, the spare card with its own DHCP connection or file), NetworkManager 1.46 and systemd-networkd 255: `br0` up with no address, the spare card and `tap0` in the bridge, the main card's address unchanged, a broadcast frame written to `tap0` seen on the spare card's wire, and each undo returning the spare card to its old connection or file. Two simulated NetworkManager restarts brought the bridge back; the autoconnect step stays as a guarantee, since NetworkManager otherwise picks between the two profiles by last use.
- **TAP MAC Address, and two Ports tab labels renamed (2026-12-08).** From the first outside review of v2.4 (formerly the stable Ethernet address open decision in `plan.md`): on a tap the Mac's address was `fe:fd` plus the emulator's PID, so the router saw a new device, and handed out a new DHCP lease, on every launch. The user's choices: a pref with a **New** button in the Ports tab, labelled "TAP MAC Address" (the user's wording); empty keeps today's address-per-launch, and the emulator never writes the pref itself ("most people won't use tap/tun, libslirp is the primary networking system"). Done:
  - New pref `tapmac` (`src/core/prefs_items.cpp`), no default. `src/Unix/tap_mac.h` (shared by the emulator and the standalone settings window) parses `xx:xx:xx:xx:xx:xx`, refusing multicast and all-zero addresses, and makes new addresses as `fe:fd` plus four `getrandom` bytes.
  - `ether_init` (`src/Unix/ether_unix.cpp`) uses `tapmac` for `tapN` and `tun`; if it is empty it uses the PID address as before, and if it is invalid it does the same and prints "WARNING: Invalid tapmac '...', using a new address for this launch". The UDP tunnel, including AppleTalk-only mode, still overwrites the address with `B2` plus the host's IP afterwards (`src/core/ether.cpp`), which its peers need, so `tapmac` does not apply there. slirp is unchanged.
  - Ports tab: "TAP MAC Address:" under the Ethernet interface, with the hint "new each launch" when empty, a **New** button, and "Not a valid MAC address" in red for a bad entry. Greyed out unless the interface is `tun` or `tap...` and the UDP tunnel is off.
  - Renamed at the user's request: "Forward bind address" to "SLIRP Forward Address", and "GDB stub port" to "GDB Debug Server Port". Pref names unchanged.
  - `readme.md` (Ethernet) documents the new box.
  - Verified: the parser on 11 cases under ASan/UBSan; under gdb, with a tap in a private network namespace and no disks attached, `ether_addr` after `ether_init` was `fe:fd:12:34:56:78` with that pref, the PID address with none, and the PID address plus the warning with `bogus`. The settings window on Xvfb: **New**, the invalid message, greyed out for slirp and with the UDP tunnel on, the empty hint, and Save Settings writing `tapmac`. Release and the four warning builds: 0 warnings.
- **Bridged taps with Docker: readme note, then dropped (2026-12-08).** From the first outside review of v2.4 (formerly the last open item in `plan.md`): Docker sets the iptables FORWARD policy to DROP (Docker's "Packet filtering and firewalls" page, "Docker on a router"), and with `br_netfilter` loaded, IPv4 traffic between bridge ports goes through FORWARD, so a bridged Mac gets nothing. The user judged it a Docker problem, not an emulator one, and asked for "a short note to the ethernet section of readme.md, then drop it". The note gives `sudo iptables -I DOCKER-USER -i br0 -o br0 -j ACCEPT` and says to run it again after each restart. Verified without Docker, in a private network namespace with a bridge of two veth ports, `bridge-nf-call-iptables=1`, FORWARD policy DROP and a `DOCKER-USER` chain jumped to from FORWARD: an IPv4 UDP broadcast frame was blocked, crossed the bridge after the rule, and crossed with policy ACCEPT and no rule (control).
- **Force Quit alert drawn incompletely: MPW, not the emulator (2026-12-08).** Formerly in "Observed, not investigated" in `plan.md`: while a hung MPW tool was being freed, the Force Quit alert came up mostly undrawn. Reproduced with the MPW paranoia hang (`mpwrun.sh`, no `VARIANT`; IIci `modelid 5`, JIT off, 1-bit screen, Xvfb). No code change.
  - The same alert (`DSErrCode` 20002, "Force … to quit? Unsaved changes will be lost.", Force Quit on the left, Cancel on the right) draws completely over the Finder.
  - Over the hung tool, Command-Option-Escape alone does bring the alert up (the ROM's `_SysError` alert loop at 0x4002a38), but nothing of it shows. The host window and the Mac's screen memory (`ScrnBase`) matched pixel for pixel, so the display path loses nothing.
  - A gdb trace of the alert's traps, with a hardware watchpoint on screen memory inside the alert box: every drawing call ran with a correct port and clip region, and the box was erased and drawn into screen memory. Then, inside the alert's `SetCursor` call (trap A851, just before its final `ShowCursor`), the area was erased again and the MPW Worksheet text redrawn over it.
  - `SetCursor` was patched by the MPW Shell while a tool runs (its trap patch table near the tool, then the Shell's jump table into its own code). Every 15 ticks the patch does the Shell's background work, which repaints its windows. So the Shell repaints the Worksheet over the alert. The partial drawing seen the first time is the same thing with less of the window repainted.
  - Clicking where Cancel is returns to the tool; with a Command-period pressed while the alert is up, the tool stops. The button's press highlight is drawn (it shows as a solid black rounded rectangle left behind on the Worksheet).

- **SCSI pass-through removed (`f948a358`, 2026-12-08).** From the review of code that had never been run (item 3 of that review). After a look at `src/Unix/scsi_linux.cpp` the user asked whether to drop it, and chose "do it the way you described": remove the pass-through, keep a SCSI Manager that answers as an empty bus. Reasons: it had never been run, no SCSI hardware was available to test with, and few people could use it (a PCIe SCSI card and a period scanner or burner; Linux's SANE drives most such scanners itself).
  - Found before removal, from the kernel source (v6.12): its only check that a device was SCSI generic was `SG_GET_TIMEOUT`, which `sd` and `sr` devices also answer (`drivers/scsi/scsi_ioctl.c:931`), so a disk such as `/dev/sdb` was accepted; the start-up flush loop then read it to the end and spun on `read` returning 0, and later commands would have been written onto the disk as raw bytes. The autosense check looked for `DRIVER_SENSE` in `target_status` (the kernel puts it in `driver_status`, `sg.c:499-504`), so after a CHECK CONDITION the Mac's REQUEST SENSE got NO SENSE. Not run: a fake `sg` device was started and dropped with the decision.
  - Confirmed at runtime first, with a new guest test (`claude/cputest/scsitest`): an unknown `SCSIDispatch` selector (7) printed `FATAL: SCSIDispatch(7): illegal selector` and quit the emulator, with the Mac still running.
  - Removed: `src/Unix/scsi_linux.cpp`, `SCSIInit`/`SCSIExit` and the `scsi_*` hooks, the TIB and scatter/gather code in `scsi.cpp`, the `scsi0`-`scsi6` prefs, the settings window's "SCSI Ports" section, and the SCSI strings. An old prefs file with a `scsiN` line prints `WARNING: Unknown preferences keyword` and loads normally. `unimplemented.md`'s "SCSI scatter/gather" entry went with the code.
  - Kept: `scsi.cpp` answers `SCSIDispatch` as a bus with no devices (SCSIReset and SCSIGet 0, SCSISelect `scCommErr` for every ID, SCSICmd/Read/Write/Complete `scPhaseErr`, SCSIStat 0, SCSIMgrBusy 0, SCSIMsgIn/MsgOut 0), the same answers as before with no targets set. An unknown selector now returns `scBadParmsErr`, taking no parameters, and prints `WARNING: SCSIDispatch(N): unknown selector` once per launch.
  - Verified: `scsitest` gives the same results as before for every call; with selectors 7 and 20 both return 4 with the stack balanced and the Mac shuts down from the menu; the `scsi0` line gives the keyword warning. Release and the four warning builds: 0 warnings.
- **Exact overflow and exact underflow in compiled FPU code: left as they are (2026-12-11).** With the JIT FPU compiler on, an overflow that lost no significand bits also gets INEX2, and an exact result below the smallest normal number gets no UNFL, because the flags come from the x87 status word (`unimplemented.md`). Results and the accrued byte are the same as the interpreter's; SANE does not notice. User, 2026-12-11: "I chose not to because it would slow the jit down while adding nothing of note." Fixing it would need range checks after every compiled FPU instruction, and redoing scaled arithmetic for exact overflow.
- **The 68020 stays (2026-12-11).** `cpu 2` (68020) is kept for unlisted model IDs, although no Mac with the IIci or Quadra 650 ROM had one. User: "68020 can just be left as is".

### 2.6 bug sweep (2026-12-08)

Scope: everything changed in `src` since `v2.4` (TUN/TAP rework, tap buttons, TAP MAC pref, JIT flag fixes, `jitblacklist` parsing), plus full test runs.

- **Code review:** `ether_unix.cpp` (script runner, tap attach, failure and exit paths, receive path), `tap_mac.h`, `tunconfig`, the Ports tab and tap job code in `prefs_editor_imgui.cpp`, the JIT changes. No bugs found.
- **GCC 16 `-fanalyzer`** on `ether_unix.cpp` and `prefs_editor_imgui.cpp`: no warnings.
- **ASan/UBSan build** (g++-14, JIT off, standalone GUI and BINCUE on; GCC 16 here has no libsanitizer). Its one warning, `default_id` maybe uninitialised in `VideoInit` (`video_sdl3.cpp:1108`), is a false alarm: both paths set it. GCC 16 builds do not report it.
- **ASan runs, IIci and Quadra 650:** all 11 cputest/fputest apps match the baseline (`fputest5` 1 and 2 bad, the known ones), with no ASan or UBSan reports. Leaks at exit only: SDL's D-Bus and ALSA, and the one `SDL_monitor_desc` from `VideoInit`, never freed before exit (harmless).
- **JIT on (release build), IIci and Quadra 650:** all 11 apps match the baseline exactly (`fputest4`/`5`/`6`: 30/26/3 and 30/27/3).
- **Ethernet under ASan, booted to the desktop and shut down from the menu:** `ether slirp`; `ether tap0` with `tapmac 02:12:34:56:78:9a`; `tap0` with a multicast `tapmac` (warning, falls back to a new address); missing `tap7` (correct dialog, then boots); legacy `tun` with an `up` script that fails (dialog "… up exited with status 1", then `down` runs). No reports.
- **Settings window under ASan:** Ports tab, New, an invalid address (red "Not a valid MAC address"), the Ethernet dropdown (`slirp`, `tap0`), the UDP tunnel greying out the Ethernet box, TAP MAC, New and Create tap, the Delete tap dialog (cancelled), Quit (prefs file unchanged). No reports.
- **Found, not a code bug:** with no `extfs` line, the shared folder was `/`, the whole host filesystem. Changed; see the next entry.
- **For the release:** the version was still 2.4; now 2.6 (see Version 2.6).

### Shared folder default: `~/MacOS Shared` (`ebb8f78a`)

The default `extfs` was `/` (inherited from Basilisk II). The user first asked for the home folder. Testing that showed the Finder's own `Desktop` file (its old-style desktop database, kept at the top of every disk) collides with the usual Linux `~/Desktop` folder: the Finder marked that folder invisible and wrote its own Finder info and resource fork for it (`.finf/Desktop`, `.rsrc/Desktop`). Nothing was lost, but the folder disappeared from the Mac. Moving `.finf`/`.rsrc` into one hidden folder was considered and rejected: they exist in every folder the Mac writes to, files moved in Linux would lose their Mac data, it would break shared folders from Basilisk II, SheepShaver and earlier basilisk68k, and it would not fix the `Desktop` name clash. The user chose a dedicated folder.

- `extfs_default_root` (`src/Unix/prefs_unix.cpp`, declared in `src/core/extfs.h`): `$HOME/MacOS Shared`, or the passwd home folder if `HOME` is unset; NULL (no shared folder) if neither exists. It lives in `prefs_unix.cpp` because the standalone settings program links that file but not `extfs_unix.cpp`.
- `AddPlatformPrefsDefaults` sets `extfs` to it.
- `extfs_init` (`src/Unix/extfs_unix.cpp`) creates the folder (mode 0755, before umask) when the `extfs` pref is exactly the default and the folder is missing; it warns if that fails. A folder the user chose is never created.
- Only new prefs files get it: `SavePrefs` writes every pref, so existing prefs files keep `extfs /`. The user chose not to migrate them.
- Verified: release build and warning builds wb-1 to wb-4, 0 warnings. A boot with no `MacOS Shared` created it (owned by the user) and the Mac's "Unix" disk showed a file put there from Linux; shut down from the menu. `extfs /tmp/extfs/nope` (missing, user-chosen) was not created. `HOME=/proc` printed "Unable to create shared folder" and started without a shared disk. The settings window's Browse button falls back to the current folder when the shared folder does not exist yet.

### Version 2.6 (`f7988399`)

- The version is now 2.6 by the user's request (2026-12-08), done the same way as the 2.4 bump (`223b5ca1`). `VERSION_MINOR` is 6 and `VERSION_STRING` reads "Basilisk68k V2.6 SDL3" (`src/core/version.h`). `project(basilisk68k VERSION 2.6)` is in `src/Unix/CMakeLists.txt`. Not tagged or released.
- The banner, the About dialog and the slot ROM board revision ("V2.6", the same length as before) take the version from `VERSION_MAJOR` and `VERSION_MINOR`.
- Verified: `./build_release` (with the `plan.md` recipe) and warning builds wb-1 to wb-4 give 0 warnings; `--help` prints "Basilisk68k V2.6" in all five, and CMake reports project version 2.6.

### Up to three Mac screens (`caf0f261`)

Dropped on 2026-12-04 (Closed by decision) because it meant reworking the SDL3 video code. Revived on 2026-12-08 as a bolt-on that leaves the main window code alone. Documented in `readme.md`, Multiple Monitors.

- User's design: a "Monitors: 1, 2 or 3" dropdown in the video tab (replaces the earlier "Second Monitor" toggle, user 2026-12-08), with two extra resolution dropdowns below the main display's. Screen 2's is greyed out at 1; screen 3's is greyed out unless the setting is 3. Auto-detect the desktop resolution if that is not a big mess. Each extra window first shows a test pattern so the user can move it where they want; the Mac draws over it once it uses the screen. Simpler than the main window: one resolution, no fullscreen, whole-frame redraw. Not offered in banks builds.
- Phase 1 proof done (2026-12-08): a test-only second `monitor_desc` with its own frame buffer and no window (patch kept outside the repo, not committed). On System 7.6.1, IIci and Quadra 650, the Mac opens a second driver, the Monitors control panel shows two screens (2 to the right of 1), and Identify draws "2" in the second buffer (checked by reading emulator memory). Three-screen proof done the same day: two hidden extra screens (slots 0x81, 0x82; refs -50, -51); Monitors shows three screens and Identify draws "1", "2" and "3" on their own screens, on the IIci (JIT off) and the Quadra 650 (JIT on).
- Bug found and fixed in `src/core/video.cpp` (`switch_mode`): the pre-Display-Manager patch wrote the switching screen's base into `ScrnBase`, `CrsrBase` and `MainDevice`'s PixMap, so the second screen's mode switch at boot sent the main desktop into the second buffer. `is_main_screen` now limits it to the main screen's driver (`MainDevice`'s `gdRefNum` equals the DCE's `dCtlRefNum`), or the first monitor before the device list exists. One screen: unchanged (IIci boot checked).
- Fullscreen (user, 2026-12-08): users expect the main window fullscreen on one host monitor and each extra window fullscreen on another. Ctrl-Return also makes each extra window fill the monitor it is on, borderless like the main window (SDL3 desktop fullscreen; the main window never sets an exclusive mode), and its resolution is detected from that monitor. One fullscreen setting and the Ctrl+Return hotkey (pressed in either window) apply to all windows together. If windows are on the same monitor they simply stack; the user moves them (user's choice, 2026-12-08).
- Mouse (user's choice, 2026-12-08): free movement. The pointer is never trapped; over any window, the Mac pointer is on that screen, so it follows the real monitor layout. Setting Monitors to 2 or 3 ticks and greys out "Never grab the mouse" (`hardcursor`); setting it back to 1 puts it back the way it was before (user, 2026-12-08). Screen offsets (from each screen's `gdRect`, which changes if the menu bar is moved to another screen) are added in the shared mouse code, so the main window's mouse code is not touched.
- Depth (user, 2026-12-08): each screen keeps its own depth and palette, set in the Monitors control panel as on a real Mac with several video cards. Each extra screen offers the same depths as the main window (black and white up to Millions).
- Test pattern (user, 2026-12-08): plain grey with a large "2" or "3" in the middle and a thin border around the edge.
- Resolution (user, 2026-12-08): the extra dropdowns use the main dropdown's list and show "0 x 0" in the box the same way. The test-pattern windows open in the settings window as soon as Monitors is 2 or 3, so the user places them before the Mac starts. A screen set to 0 x 0 takes the full size of the host monitor its window is on when Start is clicked. The Mac fixes each screen's size at startup.
- Placement (user, 2026-12-08): remember each extra window's monitor and position in the prefs file and reopen it there. On Wayland a program cannot place its own windows (SDL README-wayland: `SDL_SetWindowPosition` doesn't work on toplevel windows), so there only the monitor can be honoured, for fullscreen; windowed placement is up to the compositor (accepted by the user, 2026-12-08).
- Committed in `caf0f261`. Code in `src/SDL/extra_screens_sdl3.cpp`/`.h`; prefs `monitors`, `screen2`, `screen3`, `screen2pos`, `screen3pos`. VBL needed no change: slot 0 covers every screen. Closing any window sends the power key, as the main window does. Untested: Systems without the Display Manager (only 7.6.1 is here).
- Tested on X11 (Xvfb): IIci JIT off and Q650 JIT on, 3 screens; placement, per-screen depth, Identify, drags of the Trash between every pair of windows, fullscreen in and out, position saving, and the settings-window pattern windows. Two bugs found and fixed: a drag stayed in the window it started in (SDL keeps sending motion there; `extra_screens_handle_event` now passes it to the window under the pointer), and leaving fullscreen left the extra windows at 0,0 (size and position are now restored). "Never grab" was only ticked when the combo changed; `load_screen_settings` now ticks it for a saved `monitors` above 1.
- Tested on Wayland (headless sway, two outputs): fullscreen puts each screen on its remembered output, and drags work both ways. SDL 3.4 sends `set_fullscreen(nil)` (the compositor picks the focused output) unless a position is pending, and `SDL_GetDisplayForWindow` gives the primary display before a window is shown; so the extra windows set a centred-display position before going fullscreen, with the display from the saved position at open. Windowed, positions are unknown, so a drag carries the pointer on across the Mac desktop past the window edge; it works when the windows sit as the Monitors panel arranges them (the Mac pins the pointer otherwise). Test harness note: SDL crashes in `Wayland_ShowCursor` if the seat has no pointer, so start the virtual pointer before the emulator.
- After the commit, a code read of the whole diff (GDevice offsets, colour conversion at every depth, thread order at exit, close events, the settings window filtering foreign windows, `check_pref` arguments) found nothing to fix.
- User report (user's machine, 2026-12-08): after a second launch the Mac made screen 2 the main screen. Not reproduced here (IIci, 2 screens, fresh disk and XPRAM, two boots: the menu bar stayed on the main screen and XPRAM did not change). The user deleted their XPRAM file (File > Clear XPRAM Data) and it has been fine since, so it came from XPRAM saved by an earlier setup. No code change. The user also played a QuickTime movie on each screen at once.

### gdb user guide; `credits.md` moved to `docs/` (2026-12-08)

- `docs/gdb_userguide.md` (user's request): what gdb is needed, turning the stub on, connecting, where RAM and ROM are, registers, common commands, how to finish without harming disks, and the limits from `unimplemented.md`. `readme.md` has a short Debugging Mac code section linking to it, and `unimplemented.md`'s GDB scope line points to it.
- Checked with gdb-multiarch 15.1 against the release binary from `caf0f261` (IIci, 16 MB, no disk, Xvfb): the waiting message; `set endian big` then `target remote`; the first stop at `0x0100002a` (ROM = RAM size + `0x2a`; the source gives `0x40800000` for `banks`); `x/8xb` of ROM; `x/2i`; `hbreak` hit; two `stepi`; Ctrl-C (SIGINT to gdb) stopping the Mac twice, with `Ticks` (`0x16a`) going from `0x267` to `0x358`; `set {int}0x2000` and `set $d0` read back; `Cannot access memory` past RAM; `info registers ... sr` rejected (the register is `ps`); `quit` detaching with the emulator still running and no longer listening; `kill` closing the emulator. The system `gdb` has no m68k support.
- `credits.md` moved to `docs/credits.md` (`git mv`). `build_release` and `build_debug` copy it from there to the build folder, so the About box's "See 'credits.md'" is still right there. The readme links it. Older entries in this file keep the old path.

### Serial port rework (`f33c6a9b`)

The user asked what else had been overlooked the way TUN/TAP was. The serial ports had only ever been fixed on paper (bug sweeps); none of it had been run. Plan in four steps, as for TUN/TAP; the user's choices: exact speeds rather than rounding to a standard rate, "None" as the default for new prefs files, and `/dev/lp*` out of the port list.

- **Confirmed at runtime first**, with the new guest test `serialtest` on the release build of `caf0f261` (no source change since), IIci, a `socat` pty pair as the cable, and `strace` for what reached Linux:
  - Odd and even parity went into `c_oflag` (strace: `c_oflag=NL1|CR1`, no `PARENB` in `c_cflag`), so the port always ran without parity. Inherited from Basilisk II.
  - SerReset (csCode 8) rejected 3600, 7200, 14400 and 28800 baud with `paramErr` (-50); SerSetBaud (csCode 13) rounded up to a standard rate (14400 gave 19200, 3600 gave 4800). A rejected config word also left half its changes in `mode` for the next call.
  - `|command`: the child got the ROM, the Mac's disk image (read-write) and a shared-folder file. Closing the port blocked the emulator in `wait4` until the command exited (10 s for a command ignoring SIGHUP, from strace; the Mac's Ticks stop while the CPU thread is blocked, so the guest saw 1 tick). A command still running when the emulator quit was left orphaned.
  - A port that can't be opened gave the Mac `openErr` (-23) with nothing printed.
  - Not confirmed: a blocked signal mask in the child (it was clean). SIGQUIT was ignored in the child, inherited from the emulator process (source not traced).
- **Changes** (`src/Unix/serial_unix.cpp`):
  - Parity bits in `c_cflag`; `configure` builds the new settings in a copy and keeps them only if the whole config word is valid.
  - Exact speeds: every terminal change goes through `apply()`, which sends the flags and the speed in one `TCSETS2` with `BOTHER` (new `src/Unix/serial_termios2.cpp`/`.h`; glibc's `struct termios` and the kernel's `termios2` can't share a file). All 15 Mac config-word rates are accepted; SerSetBaud sets the rate asked for (50 minimum, as before) and returns the rate the port reports. 115K and 230K use the same path.
  - `|command` runs through `posix_spawn` of `/bin/sh -c`: all signals default, empty mask, its own session (`POSIX_SPAWN_SETSID`), the pty slave opened by name as fd 0 (which makes it the controlling terminal) and duplicated to 1 and 2, then `closefrom(3)`. `openpty` directly; `sshpty.c`/`sshpty.h` (OpenSSH's 2001 pty code, used only here) deleted.
  - Close (and quitting with the port open, in the destructor): close the pty, wait up to 2 s, then SIGTERM to the command's session, 1 s more, then SIGKILL.
  - A failed open prints `WARNING: Modem port: cannot open <dev>: <reason>` once per port per launch; for EACCES it names the device's group (`sudo usermod -aG <group> $USER`). Device opens use `O_CLOEXEC`. The never-implemented `midi` name is gone (it now fails like any missing device, with the message).
- **Defaults and settings window:** `SysAddSerialPrefs` (`/dev/ttyS0`, `/dev/ttyS1`, devfs `/dev/tts/N`) removed, so new prefs files have no `seriala`/`serialb` (None); existing prefs files keep theirs. The port list (`serial_port_names`, `prefs_editor_imgui.cpp`) is None, then `ttyUSB*`/`ttyACM*` from `/dev` (listed and saved under their `/dev/serial/by-id` name when they have one, label `ttyUSB0: <by-id name>`), then `ttyS*` whose `/sys/class/tty/ttySN/type` is not 0 and whose device exists, in number order. `/dev/lp*` is no longer listed. Both boxes show a "None" hint when empty, and an empty box removes the pref (`set_string_pref`). `edit_combo` takes an optional hint.
- **Docs:** new `docs/serial.md`; readme Serial Ports section; `unimplemented.md` line numbers updated.
- **Verified** on the new release build (GCC 16.2, 0 warnings): `serialtest` over the pty pair, all 16 checks ok, strace showing `PARENB|PARODD` for odd, `PARENB` for even, `CS7|CSTOPB`, and `c_ospeed` 14400, 28800, 3600, 7200, 57600, 14400, 3600 exactly. `|command`: the child had only its terminal (fds 0 to 2; 10 and 11 are dash's saved copies from the redirection), sid = pid, `tty_nr` = the pty, nothing ignored or blocked; with `trap '' HUP; cat; sleep 10` the close sent SIGTERM 2.03 s after the hangup and reaped it; quitting with the port open left nothing running. `|socat - TCP:127.0.0.1:5555` to an echo server read the Mac's data back. Missing device and permission-denied messages as above (the second named `dialout`). Settings window on Xvfb with fake device nodes (`ttyUSB0` with a by-id link, `ttyACM0`, `ttyS0` with hardware, `ttyS1` without): the list showed None, `/dev/ttyACM0`, the by-id entry and `/dev/ttyS0` only; Save Settings wrote the by-id path and `/dev/ttyS0`, and None removed the line; a new prefs file had no serial lines. Fake nodes removed afterwards.
- **On real hardware (user, 2026-12-08):** their StyleWriter II through a USB serial adapter (`/dev/ttyUSB0`) prints with this rework and the JIT fix below (it first failed, from the JIT bug, not the serial code). Their straces show the exact speeds reaching the adapter (`c_ospeed` 57600, then 230400). Parity on a real wire is still unverified (a pty drops it, and the StyleWriter uses none).

### JIT: FBcc and FScc no longer replace the CPU's CCR (`3504d21f`)

User report: the StyleWriter II stopped printing ("error type 4") right after the serial rework. Their strace logs showed the serial traffic was identical with the JIT off (prints) and on (fails), and identical with the 2.6 release build, so the serial work was not the cause. The user then narrowed it from their machine: it prints with the JIT off, with "lazy" flush off, with "Compile FPU instructions" off, and with the IIci ROM (even with a 68040); 2.0 (the old CPU core, Basilisk II's JIT unchanged) fails too. So it is inherited from Basilisk II.

- **Reproduced here** with the user's disk (System 7.6.1, StyleWriter II driver; their upload `test.bz2`), Quadra 650 ROM, `modelid 14`, JIT on, and a fake StyleWriter on a socat pty pair (a script that answers as the user's printer did in their logs). The driver stopped after sending `u d D A`, the same byte as on the user's machine, and the Mac bombed; 2.4 failed the same way (the emulator segfaulted). Lazy flush was a red herring: with it off, the hundreds of thousands of flushes (every 68040 BlockMove does a CPUSHA) keep throwing compiled blocks away before they are optimised. Diagnostics that ruled things out: no block passed a lazy checksum with changed code; ROM blocks checked like RAM blocks still failed; a 64 MB JIT cache (no buffer-full flush) still failed; forcing an exit from compiled code after each lazy flush still failed.
- **Found** by logging every FPU instruction the JIT compiled: all were in the Quadra 650 ROM (its SANE uses the FPU; the IIci ROM's SANE uses the 68882 too: corrected 2026-12-08, see `plan.md`). Handing address ranges back to the interpreter narrowed it to SANE's compare routine (`040eb014`-`040eb1d8`): `FCMP`, `FMOVE.L FPSR,D0`, `BFEXTU`, `MOVE.W (table,PC,D0.W*2),CCR` (the answer, in CCR), `FBSF`, `FNOP`, `RTD`; the callers branch on CCR.
- **Cause:** `fflags_into_flags_internal` (`src/uae_cpu/compiler/compemu_support.cpp`), used by every compiled FBcc and FScc, saved the 68k flags (`clobber_flags`), loaded the FPU condition into the host flags, then called `live_flags()`, which made the FPU condition the 68k CCR and threw the saved copy away. So `FBSF`/`FNOP` replaced the CCR SANE had just built. The interpreter (ours and fs-uae's) leaves CCR alone, as a 68040 does. fs-uae's JIT has the same code (`jit/x86/compemu_midfunc_x86.cpp`).
- **Fix:** mark the host flags as scratch (`live.flags_in_flags=TRASH`) instead of `live_flags()`. The FBcc/FScc still branches or sets on the host flags right after; the 68k CCR stays where `clobber_flags` saved it.
- **New guest test `fputest7`** (`claude/cputest/fputest7.s`/`.py`): FCMP (less, then equal), MOVE to CCR, then "FBSF; FNOP; FSNE D4; SEQ; SMI; SCS", 1000 calls per CCR value, 40 checks. Unfixed build, Quadra 650 JIT on: 16 BAD (CCR came back as the FPU condition: less as C, equal as Z; FSNE itself right). Fixed: 0 BAD; also 0 on the IIci with the JIT on and the Quadra 650 with it off.
- **Verified:** release build and wb-1 to wb-4, 0 warnings. The user's print on the release build, Quadra 650 ROM, JIT, JIT FPU and lazy flush on: the driver went on to send page data, and the Mac shut down from the menu. Quadra 650 JIT on, old and new builds, identical results: `cputest5` 0, `cputest6` 0, `fputest2` 0, `fputest3` 0, `fputest4` 30, `fputest5` 27, `fputest6` 3 (the last three are the known JIT FPU flag/precision limits, see line "With the JIT on, the IIci gives 30, 26 and 3"). SANE paranoia on the Quadra 650 with the JIT on (new for this machine): old and new both "failures 0, serious defects 0, defects 0, flaws 1".
- Confirmed by the user (2026-12-08): their StyleWriter II prints with this build, Quadra 650 ROM, JIT on.

### Real CD drives (`25aaa298`)

From the review of code that had never been run (item 1). Tested by the user (drive listed, game soundtrack from a bin/cue plays). Plan agreed: (1) confirm at runtime, (2) drive detection, (3) digital audio through SDL, (4) permission hint and docs. The user's choices: include the audio work although only the fake drive can test it (their SATA drive has no discs); drives are added by hand with an **Add CD Drive...** button on the Volumes tab, not automatically; names shown and saved as the serial ports do (`sr0: <by-id name>` in the list, the `/dev/disk/by-id/...` path saved). Assumed, not objected to: an existing `cdrom /dev/cdrom` line stays until removed; a drive already in the list (by real path) is not offered again.

- Test kit: `claude/cputest/fakecd.c` (LD_PRELOAD fake drive: `/dev/sr0` and `/dev/cdrom`, HFS data track plus tone tracks, logs every call, tray state from a file), `build-fakecd.sh`, `cdtest.s`/`cdtest.py` (lists the drive queue, makes the CD driver's audio calls); `run.sh` takes `CDROM` and `FAKECD`.
- Step 1, confirmed on the release build of `2c3ae9f4`: `CDROMInit` called `SysAddCDROMPrefs` every launch, which added `/dev/cdrom` again, so a `cdrom /dev/cdrom` pref opened the drive twice (two drives in the Mac's queue, refnums -62 and -64; two "FakeCD" icons); with no drive, "Cannot open /dev/cdrom" printed twice; a new prefs file got `cdrom /dev/cdrom`. Audio calls go to `CDROMPLAYMSF` etc. (analogue output); AudioScan gives -50.
- Step 2, done: `SysAddCDROMPrefs` (with its devfs branch) removed, and the new-prefs `cdrom /dev/cdrom`; `cd_drive_names`/`ask_add_cd_drive` in `prefs_editor_imgui.cpp` (block devices `/dev/srN`, by-id name preferred over `wwn-`). Checked: one open, one icon; new prefs file has no `cdrom` line; on Xvfb with fake nodes the list hid sr0 while `/dev/cdrom` was listed, then showed `sr0: ata-...` and `/dev/sr1`, and Save Settings wrote the by-id path. Warning builds not yet run.
- Found: bin/cue support (and its SDL CD player, mixed into the Mac's sound output) is only in builds with `WITH_BINCUE=ON` (default OFF).
- User (2026-12-08): no analogue playback at all; real drives read digitally through SDL (only with the Mac's sound on, at the Mac's volume). Option A: bin/cue in every build, `WITH_BINCUE` dropped, but first make sure the bin/cue code is in good shape.
- bin/cue review, confirmed at runtime (host harness `/tmp/bctest`, linking `bincue.cpp` under ASan/UBSan and TSan; emulator ASan build with `cdtest` and an SDL disk-driver capture), test images from `claude/cputest/build-bincue.sh`:
  1. Cue files rejected unless the first line is FILE; also rejected for FLAGS, CATALOG, a blank CRLF line or a UTF-8 BOM (REM/TITLE/PERFORMER first is the usual ripper output). The emulator then opened the `.cue` text as the disc ("Audio CD 1", empty TOC).
  2. `dup` shares the file offset between the audio thread and data reads: 135 of 20,000 data reads wrong while playing.
  3. Pause/stop/resume/scan/volume/position and `MixAudio`'s `currently_playing` without the lock: 7 TSan races.
  4. New player's position fields uninitialised (garbage position before the first play, seen with a malloc fill).
  5. Close leaks the bin file name and two fds (7 to 17 fds after 5 open/close).
  6. A cue with no TRACK reads `tracks[-1]` (UBSan bounds, ASan heap overflow).
  7. Play from past the lead-out returns success.
  8. Position past the last track (or in a gap no track owns) skips the control byte: Sub-Q bytes shifted.
  10. TOC and positions lack the 150-frame (2 s) offset real discs and drives use (track 1 at 00:00:00).
  11. At a track's first frame the position names the previous track (`<=` in `PositionToTrack`).
  12. AudioControl 128/64 reads back 127/63 (0-255 to 0-128 and back); left/right are averaged into one volume.
  13. PREGAP (silence not in the file): the TOC start is the start of the silence (playing the track gives the silence first), the lead-out comes the pregap early, and the previous track's last pregap frames belong to no track.
  - Not a bug here: SDL3 rejects partial sample frames, which the mixer would produce at 11127 or 48000 Hz, but the emulator's rates (11025, 22050, 44100) always divide evenly. Multi-FILE cue sheets (one bin per track) are not supported (a limitation, not changed without asking).
  14. (cdrom.cpp, real drives) AudioPlay/AudioTrackSearch/AudioScan by logical block (position type 0) left out the 150-frame offset: block 2198 played from LBA 2048 (fake drive log, release build of the step-2 tree).
- Fixed: `bincue.cpp` disc layout and player rewritten. Cue parser skips REM/TITLE/PERFORMER/SONGWRITER/CATALOG/CDTEXTFILE/ISRC anywhere, ignores unknown keywords after FILE, takes CRLF, blank lines and a BOM, applies FLAGS to the control bits, and only reads regular files up to 1 MB (so disk images and devices are not read). Each disc frame maps to a file sector or silence (PREGAP/POSTGAP); TOC and Sub-Q use real-disc addresses (+150). `pread` on one fd. A reader thread per player fills a 2 s ring; the audio callback only copies; one `std::mutex` guards everything; left/right volume applied per channel and returned exactly; close joins the thread and frees everything. `cdrom.cpp` position type 0 adds 150. `WITH_BINCUE` and the `BINCUE` define removed (bin/cue in every build), `InitBinCue`/`ExitBinCue` removed. Real drives: `open_cdaudio` (TOC and `CDROMREADAUDIO` callbacks in `sys_unix.cpp`, the reader on its own fd, reopened after a failed read); all analogue ioctls (`CDROMPLAYMSF`, PAUSE, RESUME, STOP, VOLCTRL, VOLREAD, SUBCHNL) gone; eject stops the drive's player. Docs: `docs/cdrom.md`, readme CD-ROM section, `WITH_BINCUE` dropped from the readme.
- Verified: harness (all of 1-13 fixed; TSan clean apart from the harness's own flags; ASan no leaks; drive path with failing reads, TOC reloads and close while playing); emulator ASan build: ripper-style `mixed.cue` and the fake drive give the same TOC as each other, positions 2 s into track 2, volume 128/64 back exactly, block 2198 at 00:31:23, and the SDL disk capture shows track 2 at full level, the scan at 0.6 into track 3, then track 3 at left 128/255 and right 64/255; no ASan/UBSan reports. Fake drive log: only `CDROMREADAUDIO` for audio. Sound off: play/status/scan give -50 as bin/cue always did. Release and the four warning builds: 0 warnings.
- Step 4, done (user: yes): a CD drive that can't be opened for EACCES gets the serial ports' hint after `WARNING: Cannot open ...`, naming the device's group (`Sys_open`, CD drives only, so once per drive per launch). Confirmed first with a `root:cdrom` 660 `/dev/sr0` node and `macemutest` outside the group: only "Permission denied"; after: the hint names `cdrom`. Docs updated.
- Also fixed (user asked): GCC's `-Wmaybe-uninitialized` on `default_id` in `VideoInit` (`video_sdl3.cpp`), seen only in the `-O1` ASan/UBSan build; a false positive, the search now sets it in one place after the loop, same result (the 640x480 run came up at 640x480).
- Still to do: the user's real drive (detection, Add CD Drive, empty drive, tray) on their machine.
- User, 2026-12-08: their SATA drive shows in the Add CD Drive list. They have no discs; suggested checks without one: saved by-id name, empty drive at boot (no icon, no warning), tray open/close while the Mac runs, idle CPU with the drive listed. User: "it seems fine". Next from them: a game's bin/cue, to hear its CD soundtrack. User, 2026-12-08: "i tried the game disc, music plays good in game."
- Original notes: (`src/Unix/sys_unix.cpp`, `SysAddCDROMPrefs` and the `CDROM*` ioctls). `/dev/cdrom` is always added, plus devfs leftovers (`/dev/.devfsd`, `/dev/cdroms`; devfs left Linux in 2006). Audio CDs from a real drive play with `CDROMPLAYMSF`, which sends sound down the drive's analogue cable to the sound card; modern PCs and USB drives have none, so the audio is probably silent. Not confirmed: there is no drive here. Bin/cue images are fine (they play through SDL).

### Real floppy drives (`4a4e3478`)

From the review of code that had never been run (item 2). The user's choices: fix the phantom drives and the read-only flag, leave disk detection after start-up as is (`DISK_INSERT_CHECK` 0; `SysMediaArrived` has no callers), and add a **Floppy** column next to CD-ROM in the volume list.

- Confirmed first: with no `floppy` prefs, `SonyInit` added `/dev/fd0` and `/dev/fd1`, so the Mac had two floppy drives (`-5` in the drive queue, `cdtest`) with nothing behind them; strace showed 4 failed opens per run, no polling. Read-only: with `floppy /dev/fd/0` (a descriptor, but a name starting `/dev/fd`), gdb on the ASan build showed `is_floppy` true, fd 8, `FDGETDRVSTAT` returning -25 (ENOTTY), then `stat.flags` read uninitialised.
- Done: `SysAddFloppyPrefs` removed (with its devfs `/dev/floppy` scan), so there are no floppy drives unless the prefs name some; `SysIsReadOnly` returns the open's read-only state when `FDGETDRVSTAT` fails; Floppy column (`volume_t::floppy`, saved as `floppy` prefs, exclusive with CD-ROM). Also found while testing it, on the committed build too: the CD-ROM checkbox could not be clicked (the row's full-width Selectable took the click); fixed with `ImGuiSelectableFlags_AllowOverlap`. Readme Floppy Disks section.
- Verified (release): no `-5` drives without floppy prefs; a 1.4 MB HFS image as `floppy` mounts with the floppy icon (one `-5` drive); gdb: `SysIsReadOnly` returns `false` (the open's state) for `/dev/fd/0`; on Xvfb the Floppy and CD-ROM boxes tick and clear each other, rows still select and drag, and Save Settings wrote `floppy` and `cdrom` lines.
- USB floppy drives (user, 2026-12-08: "do the show device files button instead, option a sounds complex and messy", over an Add Floppy Drive list found by USB subclass 4, UFI): the file browser takes a `device_option`; **Add...** on the Volumes tab sets it, giving a **Show device files** checkbox that also lists block devices (labelled "device"; symlinks followed, so `/dev/disk/by-id` works). The volume list shows "Device" for a block device's size instead of "0 bytes". Checked on Xvfb with a fake `/dev/sdz` and `/dev/disk/by-id/usb-TEAC_FD-05PUB_FAKE-0:0`: hidden with the box clear, listed with it ticked, double-click added it (Size "Device"), Floppy ticked, Save Settings wrote `floppy /dev/disk/by-id/usb-TEAC_FD-05PUB_FAKE-0:0`. Not tried with a real drive. Then (user's suggestion): ticking the box goes to `/dev/disk/by-id` (`/dev` if there is none) and clearing it goes back to the folder it was ticked in; checked on Xvfb the same way. Original notes: (`SysAddFloppyPrefs`). `/dev/fd0` and `/dev/fd1` are always added (devfs `/dev/floppy` otherwise). USB floppy drives appear as `/dev/sdX`. PC drives cannot read 400K/800K Mac disks, so only 1.4 MB disks could ever work.

### Settings window: a dialog closed with its X no longer blocks the next one (`1f90d518`)

User report: after Add... was closed with the title bar's X, Add..., Create... and the other buttons did nothing.

- **Confirmed on Xvfb** with the release build of `014637bc`: Add..., then X, then Add... highlighted the button and opened nothing.
- **Cause:** `imgui_modals_draw` (`src/SDL/imgui_app.cpp`) removed a dialog from its queue only inside `if (BeginPopupModal(...))`. When the X is clicked, ImGui closes the popup itself and `BeginPopupModal` returns false, so the closed dialog stayed at the front of the queue and every dialog queued after it waited forever. Older than the floppy and CD work: every queued dialog with an X (file browser, Add CD Drive, Create, volume size) could do it.
- **Fix:** after drawing, the front dialog is removed when its body says it is done, its X was clicked, or ImGui no longer has it open (`IsPopupOpen`).
- **Verified** on Xvfb: Add then X then Add opens; X on Add CD Drive, then Create opens; X on Create, then Add opens and its Cancel closes it; the File menu works afterwards. Release and the four warning builds: 0 warnings.

### 400K disks no longer started up from; skipped bad reads no longer crash (`56105dd4`)

400K images and the emulator crash (user, 2026-12-08: "fix the gap and if it's not messy, make it so 400k don't boot"). Test images: the user's uploads (`xyphus-4am-crack.dc42`, 400K MFS DiskCopy; `At The Carnival` 800K DiskCopy; `Apple_Mac_OS_6.0.8_3.5-800k.7z`).

- Confirmed (core dump and a throwaway `-DFLIGHT_RECORDER` build reading the CPU history from the core): booting the 400K Xyphus floppy, the old System never runs. The IIci ROM reads the 1984 boot blocks ('LK'), sizes the system from fields at offsets 122/124 (`_InitEvents`/`_InitFS`), fails, blacks the screen (Sad Mac path) and enters its hardware self-test, which reads VIA2 (`0x50F21C00`, not emulated). With `ignoresegv`, `ix86_skip_instruction` did not know the host instruction (`cmp (%rcx,%rdx,1),%al`, opcode 3A) and the default SIGSEGV killed the emulator ("Segmentation fault"); the ASan build compiled the read as a MOV, skipped it and hung on black instead. In the release binary's opcode handlers, guest reads also use byte ADD/SUB/CMP/AND/OR/XOR; only ADD and MOV forms were decoded.
- Done: `sigsegv.cpp` decodes all eight ALU ops (opcodes 00-3B, both directions, byte and 32/64-bit) and TEST 84/85; a skipped read gives 0 as before (AND clears the register, the others leave it). Encodings added to the skipper's self-test, which the CMake probe runs (`HAVE_SIGSEGV_SKIP_INSTRUCTION` still 1). `sony.cpp` `SonyOpen` and `disk.cpp` `DiskOpen`: an inserted image smaller than 800K is left out of its drive at start-up and inserted at `accRun` (Sony: `reinsert_after_boot`; disk: `mount_mountable_volumes` inserts drives not in place). Readme Floppy Disks section.
- Verified (release): throwaway harness on `ix86_skip_instruction` (lengths, register results, register-only forms still refused); skipper alone: Xyphus floppy boot stays up on black instead of crashing; with the 400K change: Xyphus as `floppy` (System 7 starts, XYPHUS™ on the desktop with a floppy icon, drive `-5`) and as the first `disk` before the System 7 disk (System 7 starts, XYPHUS™ mounts); Carnival 800K floppy unchanged (780K in disk); clean shutdowns. System 6.0.8 800K "System Tools" as `floppy` boots to its own "set for 32-bit addressing" alert; the emulator stays up (user: the point is it didn't crash). Release and four warning builds: 0 warnings.
- Not changed: `FileDiskLayout` counts a DiskCopy 4.2 image's tag data (818/1637 blocks instead of 800/1600); not shown to cause harm.

### Create: empty 1.44MB, 800KB and 400KB floppy images (`dc1bf5cc`)

Floppy buttons in Create (user, 2026-12-08: "add inside of the create dialog buttons for 1.44MB, 800KB, 400KB images"; then "option A").

- Confirmed first (release, System 7): a blank (zero) 800K image as `floppy` gets "This disk is unreadable", Format offers only "Macintosh 1.4 MB" (the Sony driver's format list is always 2880 sectors), and Initialize ends in "Disk initialization failed!" (file unchanged). A blank 1.44 MB image initialises and mounts. Options given: (A) the buttons write an already formatted HFS image; (B) the driver reports 400K/800K formats by image size. User: A.
- Done: `hfs_floppy_image` in `prefs_editor_imgui.cpp` writes an empty HFS volume "untitled" of 800, 1600 or 2880 blocks (hformat's layout: 512-byte allocation blocks, bitmap at block 3, extents and catalog B-trees of blocks/128 nodes, root folder and thread in catalog node 1, spare MDB; Mac date from local time, since `macos_util.cpp` is not in the standalone GUI). The Volume Size box has **1.44MB**, **800KB** and **400KB** buttons under "Or an empty floppy disk:"; each creates the file at once and adds it with Floppy ticked. Readme Floppy Disks section.
- Verified: 800K and 1.44 MB images byte-identical to `hformat` output apart from the dates (hformat refuses under 800K); hfsutils copies a file in and out of both. On Xvfb: Create, name, each button: the three files (409600, 819200, 1474560 bytes) listed with Floppy ticked and sizes 400.0 KiB, 800.0 KiB, 1.4 MiB. System 7 with all three as `floppy`: three "untitled" floppies mount with no initialise prompt (the 400K one after start-up); after a clean shutdown each has the Finder's Desktop file (file count 1, next CNID 17, write count 8, clean-unmount bit set). Release and the four warning builds: 0 warnings.
- Not tested: restoring a 400K/800K image onto these with Disk Copy (not available here); the driver's 1.4 MB-only format list may make it refuse.

### Startup chime (`6393983f`)

User, 2026-12-08: "let's have the emulator play a chime, generated ... so each modelid had it's own chime"; plan agreed: power on and restart, only with sound on, a Startup chime checkbox, on by default. The user's `StartupMacQuadra.wav` showed that the first Quadra version was the wrong sound.

- Found in the ROMs: the reset patch (ROM `0x8c`) skips the hardware startup where the ROM chimes, and no sound chip is emulated. Both ROMs have the original-ASC boot beep routine at ROM `0x706e` (five parameter tables from `0x7158`; beep 0 is the startup chime): four wavetable voices on one 512-byte table of 64-byte runs `10 3f 01 30`, phase increments `0x18000 0x20000 0x18179 0x30000` (C4, F4, C4 detuned, C5 at 22254.5 Hz; index = phase >> 15), entering 301 steps apart; each of 30000 steps averages one table byte with the one before (rounding down) and waits 14 VIA reads. The Quadra 650 ROM's beep 0 (`0x408bd250`) sends ASC version 0 there and otherwise plays a sampled `'snd '`: the EASC (`0xb0`) gets one of two compressed (encoding `0xfe`, compression ID 6) sounds at `0x408c2722`/`0x408bd4c4`, every other chip the 8-bit 22254.5 Hz C major chime at ROM `0xc67be` (31178 samples, 1.40 s). A newer-chip FIFO routine at `0x40845c64` (four triangle oscillators, F chord) is not the startup chime: the generated preview of it sounded wrong to the user, whose `StartupMacQuadra.wav` matched the ROM sample exactly (correlation 1.0).
- Done: `src/core/startup_chime.cpp` (`StartupChimeRender`, by ROM checksum): IIci `368cadfe` generates the routine above (version-0 table, step time 17 VIA clocks = 21.7 µs, an estimate: 0.65 s; 20 Hz high-pass for the chip's AC coupling; 80% of full scale); Quadra 650 `f1a6f343` reads the `'snd '` at `0xc67be` from the loaded ROM (checked: format 1, one bufferCmd, encoding 0). `audio_sdl3.cpp` `PlayStartupSound` (already called at every reset): `startup.wav` in the current folder still wins, otherwise the chime; skipped with `nosound` or `startupchime false`; one at a time (`startup_busy`), the finished thread is waited for before the next (each reset used to drop the last thread's handle). Pref `startupchime` (default true); Startup chime checkbox under Audio, greyed out with sound off. Readme Features.
- Verified: host harness on the real ROMs (IIci 14489 samples at 22254 Hz; Quadra 650 the ROM data, matching the user's recording at 0.999997; an unknown or truncated ROM gives none; ASan/UBSan clean). Emulator, SDL disk audio capture: IIci and Quadra 650 chimes at 0.09 s (correlation 1.000 with the renders), `startupchime false` silent, `nosound` opens no device; IIci Special > Restart chimes again (0.09 s and 59.9 s). On Xvfb: the checkbox is ticked by default, greyed out when sound is off, and Save Settings wrote `startupchime false`. Clean shutdowns. Release and the four warning builds: 0 warnings (wb-4's one count was the expected configure notice that the JIT is disabled, printed because `CMakeLists.txt` changed).
- Not known: the IIci's exact step time (so its length, about ±15%) and whether its ASC reports version 0 (assumed: the IIci ROM has only this routine and the Quadra ROM sends version 0 to it); user, 2026-12-08, after hearing both: "they both sound great".

### Cue sheets with one `.bin` per track (`67658e58`)

User, 2026-12-08: "go for it then", after being told Redump rips use them and they were rejected.

- Done (`src/core/bincue.cpp`): `CueSheet::files` (name, fd, size) replaces the one `binfile`/`binfh`; every `FILE` line adds one (all `BINARY` or all `MOTOROLA`, else rejected); each track has its `file`, set at `TRACK`. `INDEX` times count from the start of their file. An `INDEX` line after a new `FILE` moves the track to that file, dropping an `INDEX 00` left in the file before (EAC "gaps appended": the gap stays with the previous track's file). `LayOutTracks` lays out each file as before: a track runs to the next track in the same file, or to the end of its file. Reads use the track's file; all files open at load and close at close or on a failed load. Docs: `docs/cdrom.md`, readme, the limitations comment.
- Verified: host harness including `bincue.cpp` (ASan/UBSan): `split.cue` and `gapsappended.cue` give the same TOC, the same data (13717504 bytes) and the same audio frames (15753696 bytes) as `mixed-plain.cue` (`mixed.cue` differs only by its `FLAGS DCP`); `mixedtypes.cue`, `noTrack.cue` and a sheet naming a missing bin are rejected; 5 open/close cycles and the failed load leave no fds open; `pregap.cue` still loads. Emulator (release), `cdtest`: identical results for all three sheets, and the SDL disk captures play the same tones in the same order. Release and the four warning builds: 0 warnings.

### The Quadra 650 reports itself as a Quadra 650 (`522e6456`)

User, 2026-12-08, after the trial below: "switch it, convert on load". Earlier (2026-12-03) the user had kept 14 as the safer option. The "Quadra 650" entry used `modelid 14`, the Quadra 900's ID (Gestalt 20). Tried `modelid 30` (Gestalt 36, the real Quadra 650) with the Quadra 650 ROM on System 7.6.1, release build: Gestalt 'mach' 36 (14 gives 20); every guest test the same as with 14 (cputest 1-6, fputest 2-7, scsitest, JIT off and on: only the known fputest5 2 with it off and fputest4/5/6 30/27/3 with it on), serialtest 16/16 through `|cat`, CD with sound (same results and tones, chime included), a floppy, the clipboard both ways, `beeptest` (three SysBeeps heard in the capture), Restart (chimes again) and clean shutdowns. The emulator logged the same on both. One difference: System Software 2,767K with 30 against 2,757K with 14, so Mac OS loads some 650-specific code. Not tried: network traffic (the test disk uses no Ethernet at boot; both opened `ether tap0` fine), other System versions, real apps. About This Computer says "Macintosh" for both.

- Done: the Quadra 650 entry is `modelid 30` (`prefs_editor_imgui.cpp`), `ModelCPUType` gives 30 a 68040 (`mac_model.h`; 14 removed), and `PrefsInit` (`prefs.cpp`) turns `modelid 14` into 30 after the settings file and the command line, so the emulator and the standalone settings window both see 30. Pref descriptions say 5 or 30. Test kit: `beeptest` (Gestalt 'mach' and 'sndf', three SysBeeps; `WANT_MACH`); `swrun.sh` defaults to 30. `unimplemented.md` entry removed.
- Verified (release): a prefs file with `modelid 14` boots with Gestalt 'mach' 36 (`beeptest`); `modelid 5` still 11; on Xvfb the settings window shows a `modelid 14` file as "Quadra 650 (System 7.5+)", 68040 with FPU, and Save Settings writes `modelid 30`; `--modelid 14` on the command line shows the same. Release and the four warning builds: 0 warnings.

### Compiled FPU code sets the FPSR exception flags (`1b61f950`)

User, 2026-12-08: "option B", after the FPU/JIT audit asked for once the Quadra 650 ROM had exposed the StyleWriter bug. The audit's SANE differential test (`claude/cputest/sanediff`: the ROM's FP68K and Elems68K on 47 inputs, about 49,000 records) showed the JIT on and off identical on the Quadra 650 except flags, but on the IIci (whose SANE is 68882 based) the JIT gave FOSQRT of a negative number the FPU's default NaN with no invalid flag instead of SANE's NaN 1, FOD2B results 1 ulp off where SANE needed the sticky INEX, FOB2D digit differences and some CCR differences. Cause: compiled FPU instructions never set or cleared the FPSR exception and accrued bytes, as in fs-uae's JIT. An op-by-op replay of about 512k logged FPU operations against fs-uae's SoftFloat matched except the known odd-denormal limit (FCMP condition codes for special operands and FREM UNFL are noted in `plan.md`, Observed).

- Done (`src/uae_cpu/compiler/`): each compiled arithmetic op (FMOVE, FSQRT, FSIN, FCOS, FETOX, FTWOTOX, FLOG2, FABS, FNEG, FADD, FSUB, FMUL, FDIV), FCMP, FTST and FMOVE to memory runs `fnclex` first and afterwards maps the x87 status word (IE, ZE, OE, UE, PE) through two 128-entry tables into the exception byte (replaced) and accrued byte (OR-ed), with the interpreter's accrual rules. NaN paths set `jit_fpu_nan`, so IE there is SNAN, otherwise OPERR. An x87 underflow at extended precision is dropped unless the result is below 2^-16383. FMOVE from memory takes the NaN path (a signalling single or double NaN load is SNAN); FMOVE to memory checks an extended signalling NaN; integer FMOVE out is handed to the interpreter before any code is emitted. The 2^x path and FCMP of equal infinities clear the x87's own inf-inf invalid. FBcc and FScc with the 0x10 bit raise BSUN on an unordered result.
- Verified (release): `sanediff` identical with the JIT on and off on the IIci and the Quadra 650. Guest tests with the JIT on, both ROMs: cputest 1-6 and fputest 2, 3, 6, 7 all 0 bad; fputest4/5/6 from 30/27/3 to 4/5/0 (IIci) and 4/6/0 (Quadra 650); the Quadra 650 with the JIT off unchanged (0/2/0). Left: an exact overflow also gets INEX2 and an exact tiny result gets no UNFL (exception byte only; `plan.md`, Open decisions). Release and the four warning builds: 0 warnings.

### RPC: the emulator waits the full 5 seconds for the settings window (`b51228dd`)

User, 2026-12-08: "give it a quick lookover to make sure it passes muster", then "go for it" on the fixes below. Review of `src/Unix/rpc_unix.cpp` (used only by the opt-in standalone settings window, `ENABLE_STANDALONE_GUI`, to show the emulator's error and warning alerts and learn it is quitting).

- **Bug, confirmed with an ASan/UBSan harness:** `rpc_init_client` meant to retry for 5 s every 10 ms but slept 10 µs (`usleep(10)`), so it gave up after about 0.04 s; a server listening 50 ms or 200 ms late was missed. The settings window forks the emulator before it listens, so a loaded machine could make the emulator quit with "Failed to initialize RPC client connection to the GUI". The harness also showed the socket name leaking when the client gave up.
- **Fixed:** `usleep(N_CONNECT_WAIT_DELAY * 1000)`; the client's two failure paths free `socket_path`; `rpc_init_server`'s bind and listen failure paths close `server_socket` (they closed `socket`, which was -1) and free `socket_path`.
- **Verified:** harness (ASan/UBSan, leaks on): no server, gives up after 5.05 s with no fd or memory leak; a second server on the same name fails cleanly with no fd leak; servers 50 ms, 200 ms and 1 s late are reached and the alert round trip works. Release binary with `--gui-connection` to a missing name: exits 1 after 5.06 s. Release and the four warning builds: 0 warnings. The standalone settings window's Start was not run end to end.
- **Left as is (not confirmed at run time, no effect on normal use):** the abstract socket name can be reached by other local users; a misbehaving peer can put the two sides out of step (unknown method or failed handler leaves its arguments unread); the settings window's SIGCHLD handler calls non-async-signal-safe functions (alert, `rpc_exit`, `exit`) while the main loop is idle in `select`.

### Version 2.8

- The version is now 2.8 by the user's request (2026-12-08), done the same way as the 2.6 bump (`f7988399`). `VERSION_MINOR` is 8 and `VERSION_STRING` reads "Basilisk68k V2.8 SDL3" (`src/core/version.h`). `project(basilisk68k VERSION 2.8)` is in `src/Unix/CMakeLists.txt`. Not tagged or released.
- The banner, the About dialog and the slot ROM board revision ("V2.8", the same length as before) take the version from `VERSION_MAJOR` and `VERSION_MINOR`.
- Verified: `./build_release` and warning builds wb-1 to wb-4 give 0 warnings; `--help` prints "Basilisk68k V2.8" in all five, and CMake reports project version 2.8.

### Shared folder: the Finder's own files go in a hidden `.macos` folder (`a791d196`)

User, 2026-12-10: the top of the shared folder filled up with `Desktop`, `Desktop Folder`, `DesktopPrinters DB`, `OpenFolderListDF\r` and `Trash` (the Finder's files, written to the top of every volume), then "carefully do the .macos thing". Reproduced first: a fresh `~/MacOS Shared` got `Desktop` at its top on the first boot.

- Done (`src/core/extfs.cpp`): an item at the top of the volume named `Desktop`, `Desktop DB`, `Desktop DF`, `Desktop Folder`, `DesktopPrinters DB`, `Trash`, `Temporary Items`, `Network Trash Folder`, `TheVolumeSettingsFolder`, `TheFindByContentFolder`, `OpenFolderListDF\r` or `Icon\r` is kept in `<share>/.macos/` (made when first needed), and the Mac still sees it at the top. If one of these names already exists at the top on the host (left by an older build, or the user's own), that one is used, so older shared folders keep working and nothing is moved. The volume's listing by index and its item count include `.macos`'s entries (those shadowed by the top level are left out), and the top folder's modification date (as `fs_get_cat_info` reports it) takes `.macos`'s into account so the cached item count is refreshed. `fs_cat_move` now builds the target path through the same code instead of appending the name by hand. Finder info and resource forks for these items went in `.macos/.finf` and `.macos/.rsrc`; since `63bc1903` (below) all Finder info and resource forks are in `.macos/meta`, and old `.finf`/`.rsrc` folders are no longer read. A Linux folder named like one of these at the top (such as `~/Desktop` with the share on `~`) still clashes, as before.
- Verified (release, IIci ROM, System 7, JIT off, Xvfb): fresh share with one file: `Desktop` written to `.macos`; New Folder, drag to Trash (`.macos/Trash` made, the folder moved into it), Empty Trash (1 item, removed); the top level held only the file, `.macos` and `.finf`; Special > Shut Down exits. Second boot with `Desktop` and its `.finf`/`.rsrc` moved back to the top (older layout): the Finder used it unchanged (same checksums), no second `Desktop` in `.macos`, the Unix window shows 1 item; clean shutdown. Release and the four warning builds: 0 warnings.

### Shared folder: Finder info and resource forks kept in `.macos` too (`63bc1903`)

User, 2026-12-10, after the `.macos` change above still left a `.finf` folder at the top of the share (and one in every folder the Mac writes to): "I don't care about being compatible with BII", then "stick to the original plan": one store in `.macos`, no migration of old `.finf`/`.rsrc` folders, Linux-side moves and renames still lose the Mac data (extended attributes and inode tracking were offered and declined).

- Done (`src/Unix/extfs_unix.cpp`, `src/core/extfs.h`): Finder info and resource forks are kept in `<share>/.macos/meta`, laid out like the share: `<share>/<dir>/<name>` has its Finder info in `.macos/meta/<dir>/.finf/<name>` and its resource fork in `.macos/meta/<dir>/.rsrc/<name>`; the share's own Finder info is `.macos/.finf/meta`. Missing store folders are made when written. `extfs_remove` deletes the item first, then its entries and, for a folder, everything stored below it (`nftw`, no symlinks followed). `extfs_rename` renames the item first, then moves its entries and its folder in the store, removing anything left at the new name by an item that is gone. No `.finf` or `.rsrc` is made in the share's own folders. Old `.finf`/`.rsrc` folders from earlier builds are not read; a Mac folder that still holds one (hidden from the Mac) cannot be deleted from the Mac until it is removed on Linux. `.macos` is `EXTFS_MACOS_DIR` in `extfs.h`, shared with `extfs.cpp`.
- Verified (ASan/UBSan build, IIci ROM, System 7, JIT off, Xvfb; fresh share with `notes.txt` and `sub/inner.txt` made on Linux): at boot only `.macos` was added to the share. SimpleText copied from the startup disk: data fork at the top, Finder info and resource fork in the store, shown with its own icon. Opening `sub`: `.macos/meta/sub/.finf/inner.txt` and `.macos/meta/.finf/sub`, nothing in `sub`. Rename `sub` to `sub2` and New Folder, then drag `sub2` into `untitled folder`: the store entries followed both times. Both items to the Trash and Empty Trash ("4 items, 112K"): their store entries removed. Afterwards the share held `notes.txt` and `.macos` only; Special > Shut Down exits; no sanitizer reports. Release and the four warning builds: 0 warnings.

### Ports: "Program (|command)..." in the serial port lists (`e8ac2bd3`)

User, 2026-12-10: the Modem and Printer port lists had no entry for the `|command` option (documented, but only reachable by typing `|` into the box); "if it's not too complex, then sure, do it".

- Done (`src/SDL/prefs_editor_imgui.cpp`): both lists end with "Program (|command)...". Picking it puts `|` in the box, gives the box the keyboard focus and puts the cursor after the `|` (ImGui selects all text when a box is focused from code, so a one-shot `CallbackAlways` moves the cursor to the end), so typing adds the command. `preset_t` has a `type_after` flag for this. `docs/serial.md` lists the entry.
- Verified (release, settings window on Xvfb): the Modem port list shows None and the new entry; picking it and typing `socat - TCP:bbs.example.com:23` without clicking the box gave `|socat - TCP:bbs.example.com:23`; File > Save Settings wrote `seriala |socat - TCP:bbs.example.com:23` and left `serialb` empty. Release and the four warning builds: 0 warnings.

### FileWriter Printer: an ImageWriter II that saves its pages as PNG files (`0a1a072c`)

User, 2026-12-10: "make something dubbed 'FileWriter Printer', where it's an imagewriter II that prints to png files", built into the emulator, lifting the printer logic from IIGS-Emu's FileWriter (the user's own code, relicensed by them to GPL 2 or later); "regenerate the font stuff" (IIGS-Emu's glyphs came from GNU FreeFont, GPL 3, and KEGS); PNG only, no `.txt` pages.

- Done: `src/core/filewriter.cpp` (+ `filewriter.h`) is IIGS-Emu's `src/filewriter.c` (all 20 commits by the user) ported to basilisk68k: same ImageWriter II command handling (pitches, line spacing, page length, graphics ESC G/S/g/V, bold, underline, double width, sub/superscript, NLQ, color ribbon ESC K, tabs, custom characters, registers, ESC ? answered `IW10C\r`, page spill across the page end), minus the `.txt` transcript and MouseText (ESC & and ESC $ are read and ignored). Pages are written by its own PNG writer (stored DEFLATE blocks, CRC-32, Adler-32; IIGS-Emu's `png_write.c` is from GSplus and was not used): 1-bit when black only, 4-bit palette with the ink colors otherwise; written to `<name>.png.part`, then renamed. `src/core/filewriter_font.h` is generated by `claude/filewriter/make_font.py` from the public-domain X11 misc-fixed 6x9 font (7 rows above the baseline, 2 below, as the ImageWriter's cells); only DEL and the Apple logo (0xF0) are missing and print as `?`. `src/Unix/serial_unix.cpp`: a port set to `filewriter` gets one end of a Unix socket pair as its fd, so the existing I/O threads, KillIO and status calls work unchanged; a printer thread reads the other end, prints, writes replies back, saves the page so far after 1 s idle (replacing the same file as the page grows), and saves the last page when the port closes or the emulator quits. IIGS-Emu's "5 s without a byte ends the job and starts a fresh sheet" rule was dropped: with Apple's driver it split Best pages in two (see Verified). Pref `filewriterdir` (default `~/MacOS Printouts`, created when the first page is saved; a chosen folder is not created). Settings window: "FileWriter Printer" in both port lists, "FileWriter folder:" with Browse on the Ports tab. Test kit: `claude/cputest/fwtest.s`/`fwtest.py` (in `build.sh`). Docs: `docs/serial.md`, `readme.md`.
- Verified: host harness (ASan/UBSan): `ESC ?` reply, text at five pitches, bold, underline, double width, sub/superscript, graphics, six ribbon colors, form feed, idle and close saves; the PNGs' CRCs and zlib data check out and ImageMagick reads them (1360x1584, 16-color and 1-bit). Emulator (release and ASan/UBSan, IIci ROM, System 7, JIT off): `fwtest` 8/8 with the default folder (created) and with a chosen one; `serialtest` on a FileWriter Modem port left open at quit: the page (`HELLO-B68K`) saved at quit; `serialtest` through `|cat`: `bad 0`; no sanitizer reports. Settings window on Xvfb: the entry sets `serialb filewriter` and Save Settings writes it and `filewriterdir`. Release and the four warning builds: 0 warnings.
- Verified with Apple's ImageWriter 7.0.1 driver (it is in `Extensions (Disabled)` on `system7-fresh.img`; moved to Extensions on a copy), Chooser on the Printer port, Finder File > Print Window of the startup disk's window: Faster gave one page, dot for dot. Best first gave two files, the top of the window and then its bottom edge alone on a new sheet: strace of the printer thread showed the driver pausing about 8 s between bands of a Best page, and the 5 s job-end rule ended the job. The driver never sends a form feed: it starts with `ESC ?`, sets `ESC H1584` (11 in) and ends the page by line feeds past the page length, then closes the port. With the rule removed, Best gives one complete page; Draft gives the window's text only, in the 6x9 font (the driver sends no graphics in Draft). `fwtest` again 8/8; release and the four warning builds: 0 warnings.

### Docs: virtual modem guide (`35985881`)

User, 2026-12-10: asked whether a Mac terminal program such as ZTerm could ssh into the host through a `|command` port, then "write up a virtual modem guide (virtual_modem.md), detailing stuff like this (along with other useful stuff you can think of."

- Done: `docs/virtual_modem.md`: how `|command` works; why shell and ssh commands need `stty sane rows 24 cols 80` first (the emulator makes the port's terminal raw with no size, and ssh copies that to the far end); recipes for ssh, a host shell, telnet BBSes (socat or `telnet -8 -E`), Hayes `AT` dialing with tcpser over a socat pseudo-terminal pair, two emulators null-modem style; ZMODEM with `lrzsz`; modem init strings; terminal programs (ZTerm 1.0.1 runs on 68k, 1.1 and later are PowerPC-only); troubleshooting; what isn't supported (a `|command` port always reports DCD, DSR and CTS on). Linked from `docs/serial.md` and the readme's Serial Ports section. No code change.
- Verified (release, IIci ROM, System 7, ZTerm 1.0.1 on a copy of `system7-fresh.img`, sshd on 127.0.0.1:2222): with `|env TERM=vt100 ssh ...` alone, output staircased, `stty size` gave `0 0`, `top` was garbled, and `stty -a` on both ends showed raw modes (`-opost -isig -icanon -echo`); ZTerm's init string `ATE1` reached bash as a command. With `|stty sane rows 24 cols 80; exec env TERM=vt100 ssh ...`: `24 80`, `opost isig icanon echo`, `top` drawn correctly, Ctrl-C ended `sleep 100` (`rc=130`), `exit` logged out. ZTerm 1.1b7 has no 68k `CODE` resources (PEF `pwpc` data fork and `cfrg`). Only the ssh recipe was run; the guide marks it as tested.

### Screenshot key: Ctrl+F9 saves every Mac screen as one PNG (`bdca0865`)

User, 2026-12-10: "add a screenshot key ... that takes a png screenshot (if multi-monitor is on, it creates a panoramic screenshot)"; Ctrl+F9 (F10 and F11 are speed-limit hotkey choices); "make a 'basilisk-screenshots' folder in the user's home and put them there (the folder is made the first time the user hits the hotkey)"; reuse the FileWriter's PNG writer.

- Done: `src/SDL/video_sdl3.cpp`: Ctrl+F9 key-down sets a request (F9 and its key-up are not sent to the Mac); `take_screenshot()` runs at the next VBL on the emulation thread, after the frame is presented. The main screen comes from `host_surface` (the texture's format, converted with `SDL_ConvertSurface`), or in 32-bit mode, where `host_surface` is the Mac's big-endian frame buffer, byte-swapped as `present_sdl_video` does (taking `drv->s` through `SDL_ConvertSurface` first gave red and blue swapped in Millions). Screens 2 and 3 come from the new `extra_screens_capture()` (`extra_screens_sdl3.cpp`, the same `convert_row` as their windows; only screens the Mac has put on its desktop). Each is placed at its GDevice position (the Monitors arrangement) in one picture; uncovered space is black. 256 colours or fewer: 8-bit palette PNG; else 8-bit RGB. File `~/basilisk-screenshots/Basilisk68k-<date>-<time>.png` (then `-2`, `-3`... in the same second), written as `.part` and renamed; the folder is made on the first screenshot (`screenshot_dir()` in `prefs_unix.cpp`, declared in `video.h`). `fw_write_png` in `filewriter.cpp` is no longer static (declared in `filewriter.h`); its CRC table is now set up once thread-safely, since a printer thread and the screenshot key can write at the same time. Keyboard Shortcuts window lists Ctrl+F9. Also fixed the ASan-only `-Wstringop-truncation` in `extfs.cpp` `ExtFSInit` (`strncpy` bound 31, as in `create_fsitem`). Docs: readme Screenshots section.
- Verified (release, IIci ROM, System 7, Xvfb): two monitors (main 640x480, screen 2 512x384, Mac placed it on the left), black and white: 1152x480 palette PNG; both screens identical to the X display pixel for pixel (screen 2 compared where the main window doesn't overlap its window); folder made on the first press; two presses in one second gave `...191751.png` and `...191751-2.png`. One monitor in Millions (Monitors control panel), panel open, 934 colours: an RGB PNG (colour type 2) that ImageMagick reads, but with red and blue swapped (the `drv->s` bug above); after the fix, Millions with the panel closed (64 colours, palette PNG): 0 differing pixels. The RGB path was not run again after the fix (same pixels, only the file layout differs). Two monitors again with the final code: 0 differing pixels. ASan/UBSan, two monitors, two screenshots: no reports, 0 differing pixels. Release, ASan and the four warning builds: 0 warnings.

### Print to CUPS: the FileWriter printer printing through CUPS (`f1e10d10`)

User, 2026-12-11: "a 'Print to CUPS' option in the drop downs for modem/serial, and it basically uses a tweaked version of the FileWriter (except the png is sent via lp and then deleted afterward)"; "have a drop down for picking a cups printer that is greyed out when CUPS isn't enabled"; after a test showed a CUPS job of several PNG files printing only its first page: "option 1" (one `lp` job per page, rather than building a multi-page PDF).

- Done: port value `cups` (`CUPS_PORT_NAME`, `filewriter.h`), "Print to CUPS" in the Modem/Printer port lists. `FileWriterNew` has a `job` flag: a job's pages are saved only when they end (no 1 s idle saves), with rows stretched from 144 to 160 dpi so the dots are square (1360x1760 for Letter), without the "wrote" message, and `FileWriterDelete` hands back their paths. `serial_unix.cpp`: `open_filewriter(to_cups)` reads the new pref `cupsprinter` (`prefs_items.cpp`; empty = CUPS default); when the printer thread ends (the Mac closes the port, or quit) `cups_print` runs `lp [-d printer] -t Basilisk68k -o fit-to-page <page>` once per page with `posix_spawnp` (no shell, default signals, stdin `/dev/null`, no inherited fds, killed after 60 s), deletes each page lp took and keeps the others in the FileWriter folder with a warning. Settings window: "CUPS printer" combo under the ports ("Default printer" plus `lpstat -e`, read when the window opens; typing a name also works), disabled unless a port is `cups`. Docs: `docs/serial.md` Print to CUPS section, readme.
- Verified (CUPS 2.4 with two cups-pdf printers on the sandbox): `fwtest` on the Printer port set to `cups`, release with `cupsprinter Second_PDF` (before the change to a job per page) and ASan/UBSan with the default printer (final code): 7/7 port checks, the log says the page was sent, the PNG is gone, cups-pdf made a one-page PDF whose image is 1360x1760 at 164x164 ppi (fitted to A4). Host harness (ASan/UBSan, the `cups_print` code copied from the source): three FF-separated pages gave three jobs in order on the default printer and on `Second_PDF`; `NoSuchPrinter` kept all three PNGs. Earlier, one `lp` of two files made one job whose PDF had only the first page, hence a job per page. FileWriter `fwtest` unchanged (8/8, 1360x1584). Settings window on Xvfb: list shows Default printer, PDF, Second_PDF; picking works; greyed out after switching the port to FileWriter Printer. Release, ASan and the four warning builds: 0 warnings.
- Confirmed by the user (2026-12-11), on their own machine: Print to CUPS prints, and the FileWriter Printer still works.

### CD-ROM: second drive's unit table entry lost when the table grows (`49a43553`)

User, 2026-12-11: "fix the bug" (found while picking a unit for the sound input driver).

- Done: `InsertNewDriverUnit` (`src/core/cdrom.cpp`), used for each CD drive after the first, grew a full unit table but wrote the new entry into the old table (`unitTableAddr`) instead of the new one, so the new entry stayed empty while the handle went past the end of the old table into the system heap, which was then freed. Now written into `newUnitTableAddr`.
- Confirmed before the fix (release, IIci ROM, System 7.6.1, two 1 MB HFS images as CD drives, gdb filling the free entries 48-63 at the call so the table had to grow): table 64 -> 74 entries, returned unit 73, new table's entry 73 = 0 (want the driver handle 0x2130); the second CD made a "This disk is unreadable" dialog and the Mac hung (clock stopped, Eject and Return did nothing). That guest was stopped (its disk was the throwaway copy). After: entry 73 = 0x2130, both CDs mounted, shut down from the menu.

### Sound input: the host's microphone as the Mac's "Built-in" input device (`3e7d3628`)

User, 2026-12-11: "What's the simplest way to implement audio input?"; then "yes" to proving the device appears first, and "start on the next steps" (recording, and an off-by-default setting).

- Done: pref `soundinput` (off by default; Audio/Video tab "Enable sound input (microphone)"). `rom_patches.cpp`: a `.SoundIn` DRVR (Status, Control, Read, locked) at `.Sony` + 0xe00, installed in `InstallDrivers` in the highest free unit table entry from 48 and opened; `PatchAfterStartup` checks Gestalt `'snd '` bit 3 (Sound Input Manager present) and calls `SPBSignInDevice` (`0x030C0014`, 68k stub at + 0xf00, name "Built-in" at + 0xf20). New `src/core/sound_in.cpp` replaces the unused SheepShaver stub in `audio.cpp` (which claimed 44.1 kHz stereo and two input sources): Status/Control per Inside Macintosh: Sound ch. 3 (csCode 2, selector in csParam; up to 18 bytes inline, else to the caller's buffer). Core selectors plus `init`/`clos` (open/close the host device), `user` (interrupt routine), `paus`, `lmet`/`lmac` (level), `agc `, `gain` (applied), `twos`, `cont`; rates 11025, 11127.27, 22050, 22254.55 (default), 44100 (any rate >= 4000 Hz accepted), 8 or 16 bits, 1 or 2 channels, `NONE` compression; one source (`sour`/`snam` unknown), no Options dialog (`optd` 0), no play-through. Read stays in progress; `SoundInInterrupt()` (60 Hz, `emul_op.cpp`) pulls host samples in pieces of up to 4096 bytes into an internal buffer, calls the interrupt routine (A0 SPB from `ioMisc`, A1 buffer, D0 peak if metering, D1 size), copies to `ioBuffer`, updates `ioActCount`, and completes through a deferred task that calls IODone. KillIO stops and dequeues a queued completion (the Device Manager ends the Read with abortErr). Host side (`audio_sdl3.cpp`): `SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_RECORDING)` at the Mac's rate and channels, S16, open from `init` to `clos`; no device gives silence at the recording's pace. Microphone `ICN#` drawn for the device. Test app `claude/cputest/sitest.s`/`.py`.
- Verified (release, System 7.6.1): Sound control panel lists "Built-in" (microphone icon) under Sound In, IIci and Quadra 650 ROMs; pref off: no device, Gestalt bit 5 clear (0x1c0d vs 0x1c2d). `sitest` with SDL's disk driver fed a 440 Hz tone: settings 22254.55 Hz/8/mono/offset; sync 8-bit 0.5 s (31 ticks): 440 Hz, mean 127.5, peak 63; 16-bit: 440 Hz, peak 16002; async 1 s: 44 interrupt calls with 22254 bytes, completion routine ran; 5 s stopped after 30 ticks: abortErr, 11366 bytes. Same through PipeWire (loopback source, tone 12000): peaks 47 and 12001, 440 Hz; ASan/UBSan with both: no reports. Sound control panel Alert Sounds > Add... (PipeWire, sound on): Record showed the level meter, Play gave 2.9 s of 440 Hz on the output, Save named it "MicTest"; the System file's `snd ` "MicTest" is 2.99 s, 22254.55 Hz, 8-bit, mean 127.5, peak 47, 440 Hz. Options... does nothing (no driver dialog). Settings window checkbox reads and toggles the pref. Release, ASan and the four warning builds: 0 warnings.


### Sound input: reset on Mac restart (`93375bc4`)

User, 2026-12-11: "double check the work you did to ensure you didn't create any bugs or breakages."

- Done: `SoundInReset()` (`sound_in.cpp`, called from `M68K_EMUL_OP_RESET` next to `AudioReset`) closes the host recording device and clears the driver's state. Before, a Mac restart (Special > Restart) left `si.dt` pointing into the old system heap, so the reinstalled driver's Open skipped allocating its deferred task and buffer.
- Confirmed before the fix (release, IIci ROM, System 7.6.1): `sitest` from Startup Items passed, then after Special > Restart its second run crashed ("unexpectedly quit ... error of type 3"). After: the second run passes every check (release and ASan/UBSan, no reports). Also checked: `sitest` with the JIT on, Quadra 650 ROM, 68040: all checks pass; `lp` with CUPS not running fails in about 0.01 s, so Print to CUPS doesn't stall the Mac's Close. Release, ASan and the four warning builds: 0 warnings.

### Right button sends Control-click (`09fb2f03`)

User, 2026-12-11: "change right click to control + click".

- Done: `video_sdl3.cpp`: the right button now presses the Mac's Control key (0x36) and then its (only) mouse button, instead of sending ADB button 2, which System 7 ignores. The button press is held back until `ADBKeysPending()` (new, `adb.cpp`) says the Mac has taken the Control key (at most ~10 refreshes), because `ADBInterrupt()` handles queued button events before key events. Release: button up, then Control up. The Mac's button stays down while either host button holds it (`mac_button_down`); Control is shared with the real Ctrl keys through `ctrl_keys_down` (bit 2), so a held Ctrl key isn't released by a right click. Middle button unchanged. Keyboard Shortcuts window lists "Right click Control-click". System 7.6.1 has no contextual menus (Mac OS 8 or a third-party add-on), so there the right button acts as a Control-click and nothing more.
- Verified (release, IIci ROM, System 7.6.1, `hardcursor true`, gdb reading the Mac's KeyMap at 0x174 and MBState at 0x172): right button held: Control bit set (KeyMap byte 7, 0x08, the same as the real Ctrl key) and button down; released: both clear; left button: button only; right held then left pressed, right released: button stays down until left goes up. Guest shut down from the menu after the clicks (release and ASan/UBSan, no reports). An ad hoc test app reading GetNextEvent modifiers was dropped: its first version wrote past its A5 area and left the Finder unable to run menu commands (the guest, on a throwaway disk copy, had to be stopped); the second also blocked shutdown, while the same build with `sitest` and right clicks shut down cleanly. Release, ASan and the four warning builds: 0 warnings.

### Gamepad: mouse button, Control-click and pointer movement (`09fb2f03`)

User, 2026-12-11: "would it be messy to add in the ability to bind gamepads to mouse movement and (left/right) mouse buttons?"; X-Wing's joystick support uses the mouse button; a SNES pad (D-pad only) must work too; "proceed" on: Mouse button and Control-click as bindings, a pointer source (left stick, right stick or D-pad) with a mouse mode and a joystick mode.

- Done: bindings 128 (`GAMEPAD_MOUSE_BUTTON`) and 129 (`GAMEPAD_CONTROL_CLICK`) in `gamepad_unix.h`, accepted by `gamepad_get_bindings`, offered at the top of Remap Controller's drop-downs. `video_sdl3.cpp`: the Mac's one button is held by any of `CLICK_LEFT`, `CLICK_RIGHT`, `CLICK_PAD`, `CLICK_PAD_CONTROL` (`mac_button_down`); the right-click code became `control_click_press/release/flush` for both the mouse and the pad (Control bits `CLICK_* << 1` in `ctrl_keys_down`); `video_gamepad_click`, `video_main_screen`, `video_pointer_bounds` (the Mac's CrsrPin at 0x834, else the main screen) for `gamepad_sdl3.cpp`. New prefs `gamepadpointer`, `gamepadpointermode`, `gamepadpointerspeed` (600). `gamepad_tick()` runs at each 60 Hz refresh: mouse mode adds deflection x speed x time to `ADBGetMousePosition()` (new), with a 20% dead zone and a squared curve for sticks, a D-pad ramp from 1/4 to full speed over 1 s, clamped to CrsrPin; joystick mode maps -1..1 to 0..width-1 of the main screen (2000 dead zone) and moves only when the source's position changes, ignoring where it rests at start-up. The source's controls skip their bindings (`gamepad_moves_pointer`); Remap Controller shows "Moves the pointer" for them. Input tab: Moves the pointer, Pointer mode, Pointer speed. Docs: readme Gamepads.
- Verified (release, IIci ROM, System 7.6.1, 640x480, a virtual Xbox 360 pad on uinput (`/dev/uinput` and `/dev/input/event1` made with mknod, SDL with `SDL_JOYSTICK_DISABLE_UDEV=1`), the Mac's Mouse (0x830), MBState and KeyMap read from emulator memory): left stick, mouse mode, 600 px/s: full right 0.5 s = 299 px, full down 0.25 s = 149, half left 1 s = 84 (0.375^2 x 600), inside the dead zone nothing, clamped at 0,0 and 639,479; A (Mouse button): button down/up; B (Control-click): Control and button down, both up. D-pad source, default bindings: 0.25 s = 50 px, held to the bottom edge, no arrow keys sent, A still sends Space. Joystick mode, left stick: full right 639,240, half up y 128, corners 0,0 and 639,479, released 320,240; the real mouse then moved the pointer to 200,200 and it stayed. No source: D-pad sends Up Arrow, unbound stick sends nothing, the mouse's right button still gives Control + button. Settings window: the three settings, "Moves the pointer" on the D-pad rows, choosing Mouse button saved `south 128`. ASan/UBSan with right stick, clicks and Control-clicks: no reports, shut down from the menu. Release, ASan and the four warning builds: 0 warnings.


### Emulated HP ScanJet IIc scanner, scanning through SANE (`dd895eec`)

User, 2026-12-11: "is it possible to make it so a new scanner can be presented to MacOS as a compatible scanner?"; uploaded `ScanJet-II.img.sit` (HP DeskScan II 2.4) as the Mac software; with no real scanner, "just use the test device to do the work" (SANE's `test` backend).

- Done: `scsi.cpp` rewritten from an empty bus to a SCSI Manager with one target: phases free, arbitrated, selected, transfer; `SCSISelect` succeeds only at the scanner's ID; `SCSICmd` passes the CDB to the scanner; `SCSIRead`/`SCSIWrite` run the TIB (scInc, scNoInc, scAdd, scMove, scLoop, scNop, scStop; scComp returns scCompareErr) and move data as they go, checked against the Mac's RAM, at most 64 MB and 1M TIB steps per call; a short read zero-fills the rest; `SCSIComplete` returns the status and message. `emul_op.cpp` passes the CDB, TIB and status/message pointers. New `scanjet.cpp`: an HP ScanJet IIc (INQUIRY type 3, "HP", "C1750A", "3503") speaking SCL over SCSI WRITE/READ: escape parser, parameter table with defaults and ranges, inquiries (present value, minimum, maximum, device parameters, model `ESC*s10E` = "1750A"), downloads (tone map type 1, used with `u K -1`; halftone patterns type 0 8x8 and type 5 16x16, used with `a J -1`; colour matrix type 2 ignored), start scan, REQUEST SENSE. A scan asks the host for the area at the resolution and scale asked, resizes it, applies brightness, contrast, mirror, the ScanJet's polarity (darkness unless inverse) and the tone map; line art is above 127, halftone above the pattern cell (downloaded, or a 4x4 Bayer matrix). New `scanner_host.h` and `src/Unix/scanner_sane.cpp`: each scan opens the SANE device (the pref, or the first found), sets mode, the nearest resolution and the area (clamped to its glass), reads 1/8/16-bit grey or RGB and closes it; the image is 8-bit on a white canvas covering the whole area asked. `ENABLE_SANE` (ON; `HAVE_SANE` when `sane-backends` is found, stubs otherwise). Prefs `scanner` (unset none, `auto` first found, or a SANE device) and `scannerid` (default 2). Ports tab: Scanner (None, First scanner found, devices after Find Scanners) and Scanner SCSI ID. `scsitest` builds its INQUIRY TIB at run time into its own memory (it wrote to Mac address 0x1000, harmless only on an empty bus) and has a scanner phase (`SCSI_SCANNER=<id>`). Readme Scanner section; plan.md test notes.
- Verified (release and ASan/UBSan, IIci ROM, System 7.6.1, DeskScan II 2.4 installed by hand, SANE `test:0`): DeskScan finds the ScanJet at ID 2 (its SCSI Address Check shows it); Preview and Final work. Grey Final of the grid pattern: 539 x 559, 98.46% the same as `scanimage` at that resolution (1 px resampling shift). Colour Final: 564 x 559, one monotonic tone curve (DeskScan's auto tone map) in 95% of samples. "Black and White Drawing" Final: first came out dithered, because `a J -1` was clamped to 0 and the downloaded pattern (64 bytes of 0x99) was ignored; after the fix it matches `scanimage` grey thresholded at brightness 102 in 100% of the overlapping area. DeskScan raising brightness changes the tone map (darkness values at the bottom go to 0), not the pattern, so the tone map works on darkness and the pattern compares the processed sample. `scsitest`: scanner off 19/19; scanner at ID 2 26/26 (release and ASan). UBSan found `transfer()` passing a null `data()` to memcpy for a 0-byte read; fixed. ASan/UBSan clean through Preview, line art Final and Save. Settings window: Find Scanners lists the SANE test devices, and choosing one, then the ID, saves `scanner` and `scannerid`. 0 warnings in the release, ASan/UBSan and the four warning builds. Every guest was shut down from the Special menu, except one throwaway `scsitest` guest that hung before the INQUIRY fix (killed, image deleted).
- Not testable here: a real scanner (its resolutions, warm-up and speed).

### Disk driver: Prime stays within the disk and the Mac's memory; drive fields initialised (`6243f55a`)

User, 2026-12-11: "what shape is disk.cpp in?"; "go ahead" on the review's first three fixes.

- Done (`disk.cpp`): `DiskPrime` returns paramErr when a request runs past the end of the disk (its HFS partition, or the whole flat image) or when its buffer isn't wholly in the Mac's RAM or a monitor's frame buffer (`buffer_ok`). Before, the position was never checked, so in a partitioned image a read or write past the HFS partition reached the next one (and a write straddling the end did half of it before failing), and the buffer went to `Sys_read`/`Sys_write` unchecked, so a request could read or write host memory past the Mac's RAM (in direct addressing, the ROM copy just after it). Flat images already couldn't grow (`Sys_write` stops at the image's end). A 0-byte request skips the buffer check, as before. Both `disk_drive_info` constructors now set every field; before, `num_blocks`, `start_byte` and `to_be_mounted` were left uninitialised, and a 400K image (held back until after start-up) got garbage written into its drive queue size by `DiskOpen`. New test app `disktest` (plan.md test notes).
- Confirmed before the fix (release, IIci ROM, System 7.6.1): `disktest` on a partitioned image (1 MB HFS partition, then one starting with "NEXT"): reading past the partition end returned noErr and "NEXT", writing past it replaced "NEXT" with the app's "BADL", writing 1024 bytes at the last block, and reading or writing 512 bytes straddling the end of RAM all returned noErr (8 failed checks). gdb on a `-O0` build with a 400K image: `DiskOpen` had `start_byte` 12461288 and `num_blocks` 11623952 for it.
- Verified after: `disktest` 13/13 in the release (direct addressing), the banks-addressing build (frame buffer at 0xa0000000) and ASan/UBSan (no reports); reading the last block, the last 512 bytes of RAM and the frame buffer still work; the next partition keeps "NEXT". gdb: the 400K drive has 0 blocks in `DiskOpen`, 800 when `DiskMountVolume` inserts it. Every guest shut down from the Special menu (the first gdb attempt exited during `DiskOpen`, before boot, on a throwaway disk copy). Release, ASan/UBSan and the four warning builds: 0 warnings.

### Disk driver: a partition running past the end of a truncated image (`b6a63da3`)

User, 2026-12-11: "go ahead and take care of those two, i don't care about multi-partition images" (the partition map's size against the file, and the partition type `strcmp`).

- Done (`disk.cpp`, `find_hfs_partition`): the HFS partition's block count is cut to the blocks the file holds after the partition's start (0 if it starts past the end); left alone when the size can't be read (`SysGetFileSize` 0). The `strcmp` of the partition type needed no change: comparing with the literal "Apple_HFS" stops at its terminating zero, so it reads at most 10 bytes, inside the 512-byte block buffer.
- Confirmed before the fix (`-O0` build under gdb, IIci ROM, System 7.6.1): the `disktest` image cut to 1764 blocks (the 2048-block partition at block 64 holds 1700): `DiskOpen` gave the drive 2048 blocks. Cut to 1088 blocks (under 800K, so inserted after start-up), a Read at the file's end failed with readErr.
- Verified after: gdb shows 1700 blocks; the Mac still mounts the volume ("DiskTest"). `disktest` 13/13 in the release and ASan/UBSan (with the truncated image as a third disk; no reports). User: a 512 MB file copied between a 550 MB image, other drives and the Unix folder kept its MD5 (on the previous commit, the Prime checks). Every guest shut down from the Special menu. Release, ASan/UBSan and the four warning builds: 0 warnings.

### Floppy and CD drivers: I/O buffers checked against the Mac's memory (`47607370`)

User, 2026-12-11: "(check them)" on `sony.cpp` and `cdrom.cpp` passing guest buffers to the host unchecked; "go for it".

- Done: `MacBufferOK()` (`macos_util.cpp`, moved from `disk.cpp`'s `buffer_ok`): a buffer must lie wholly in RAM or in a monitor's frame buffer. `SonyPrime` and `CDROMPrime` return paramErr otherwise (0-byte requests skip the check, as in `DiskPrime`); floppy Control 'SC' (format and write, 1.44 MB from csParam+2) returns paramErr when its 1.44 MB isn't all there, after the existing offline and write-protect checks. 'SC' still always writes 2880 blocks: it isn't in Inside Macintosh: Devices, so the length was left as it was. New test app `fdcdtest` (plan.md test notes).
- Confirmed before the fix (`-O0` build under gdb, IIci ROM, System 7.6.1, 1.44 MB HFS floppy and CD images): the floppy Write and Read with a buffer at RAM end-256 reached `Sys_write`/`Sys_read` and returned noErr; 'SC' reached `Sys_write` with data at RAM end-1474048 (its last 512 bytes past RAM); the CD Read reached `Sys_read` with a buffer at RAM end-256. gdb skipped the 'SC' write and the CD read (`jump`), so nothing past RAM was touched (4 failed checks).
- Verified after: `fdcdtest` 15/15 and `disktest` 13/13 in the release, ASan/UBSan (no reports) and the banks-addressing build; reads and writes in RAM and the frame buffer and 'SC' from RAM still work. Every guest shut down from the Special menu. Release, ASan/UBSan and the four warning builds: 0 warnings.

### Version 3.0

- The version is now 3.0 by the user's request (2026-12-11), done the same way as the 2.8 bump (`e2dc595c`). `VERSION_MAJOR` is 3, `VERSION_MINOR` is 0 and `VERSION_STRING` reads "Basilisk68k V3.0 SDL3" (`src/core/version.h`). `project(basilisk68k VERSION 3.0)` is in `src/Unix/CMakeLists.txt`. Not tagged or released.
- The banner, the About dialog and the slot ROM board revision ("V3.0", the same length as before) take the version from `VERSION_MAJOR` and `VERSION_MINOR`.
- plan.md's status now names `v2.8` as the latest release and lists the changes since it.
- Verified: `./build_release` and warning builds wb-1 to wb-4 give 0 warnings; `--help` prints "Basilisk68k V3.0" in all five, and CMake reports project version 3.0.

### Version 3.2.5

- The version is now 3.2.5 by the user's request (2026-12-28): `src/core/version.h` (new `VERSION_PATCH`), `project()` in `src/Unix/CMakeLists.txt`, and the three places that print the number. Later tagged `v3.2.5` at `ec55b108` and released as the Latest GitHub release (2026-12-28).

### Version 3.2

- The version is now 3.2 by the user's request (2026-12-27), done the same way as the 3.0 bump (`7bc28778`): `src/core/version.h` and `project()` in `src/Unix/CMakeLists.txt`. Later tagged `v3.2` at `582b0f79` and released as the Latest GitHub release (2026-12-27).
- Verified: the release build gives 0 warnings, `--help` prints "Basilisk68k V3.2" and CMake reports project version 3.2.

### Shared folder, serial port and sound input: I/O buffers checked against the Mac's memory (`df444696`)

User, 2026-12-11: "audit the codebase for bugs and mistakes, then report back", then "go for it" on confirming and fixing the findings.

- Audit: cppcheck (with the build's compile commands) and a GCC `-fanalyzer` build with extra warnings over the project's own code, then reading the code that takes buffers, lengths or names from the Mac: the SCSI Manager and ScanJet, the FileWriter parser, the shared folder's paths, Ethernet, the video driver's palette and gamma calls, sound output, cue sheets and the gdb stub. These were clean. The analyzer's other reports were false alarms.
- Wrong finding, withdrawn: the serial port's `read_pending`, `write_pending` and `cum_errors` are not set in the constructors, but `SerialOpen` sets them before the port is marked open, and every other entry point checks `is_open` first. Not changed.
- Done:
  - `MacSourceOK()` (`macos_util.cpp`) is `MacBufferOK()` plus the ROM, for buffers the host only reads. The Resource Manager writes its empty resource file from ROM: seen when the Finder made the shared folder's Desktop file (16 and 30 bytes from 0x401aa10).
  - The shared folder's `fs_read`/`fs_write`, the serial port's `prime_in`/`prime_out` and sound input's `SoundInPrime` now return paramErr when the buffer isn't wholly in RAM or a frame buffer. Writes may also come from ROM. The shared folder checks before it seeks, so a refused call leaves the file position alone. 0-byte requests are not checked.
  - Correction to `6243f55a` and `47607370`: the disk and floppy drivers' writes, and floppy 'SC', now accept a source in ROM (`MacSourceOK`); reads still need RAM or a frame buffer.
  - New test app `iobuftest`; `disktest` gained ROM checks (plan.md test notes).
- Confirmed before the fix (`-O0` build under gdb, IIci ROM, System 7.6.1; gdb skipped the host reads and the sound input copy past RAM):
  - Shared folder: a write from 0x3ffff00 (RAM end 0x4000000), a read into it and a read into ROMBase all reached `extfs_write`/`extfs_read` and returned noErr.
  - Modem port: the write from 0x3ffff00 reached `write()`, and the far end got the ROM's first bytes.
  - Sound input: the recording was copied to 0x3ffff00, 512 bytes.
  - Disk driver (release): a write from ROMBase returned paramErr.
  - The serial read past RAM was not seen reaching the host: the test's first version used `_Control` csCode 1 for KillIO, which left `.AIn` busy. The Mac was freed by clearing that driver's queue in its DCE, then shut down from the menu. The test now uses `_KillIO`.
- Verified after:
  - `iobuftest` 28/28, `disktest` 15/15 and `fdcdtest` 15/15 in the release, ASan/UBSan (no reports) and the banks-addressing build (ROM at 0x40800000; `fdcdtest` not run there).
  - `serialtest` (echo) bad 0; `sitest` records the 440 Hz tone, sync and async, as before.
  - Every guest shut down from the Special menu.
  - Release, ASan/UBSan and the four warning builds: 0 warnings.

### `CLKNOMEM` leaves D0 alone: multi-byte XPRAM reads and writes on the IIci ROM

User, 2026-12-20: "fix the basilisk68k bug", for the bug recorded in `bugs.md` on 2026-12-12 (found with ELinks).

- Cause, recorded in `bugs.md`: the IIci ROM's `_ReadXPRam` and `_WriteXPRam` loop over the bytes. They keep the next byte's clock-chip command in D0 across calls to ClkNoMem. The ROM's own ClkNoMem never touches D0, but the `CLKNOMEM` emul op (`src/core/emul_op.cpp`) ended with `r->d[0] = 0;`, so every byte after the first used the wrong command. This was inherited from upstream Basilisk II.
- Seen again, 2026-12-20, in NetScorch68k on the IIci (`modelid 5`, System 7.6.1). Its `FE_UTCTime` calls `ReadLocation`, which is `_ReadXPRam` with D0 `0x000C00E4`, 12 bytes from 0xE4. XPRAM 0xE4-0xEF were all zero, but a gdb breakpoint on the trap showed the `MachineLocation` buffer holding leftover stack bytes after it ran. Its GMT offset read as 0x4055 on one call and 0x4FA378 on the next, so the clock was off by up to about 60 days and every HTTPS certificate was "not yet valid". The Quadra 650 ROM reads XPRAM through `READ_XPRAM2` and was not affected.
- Fix: the `r->d[0] = 0;` line is removed. D0 is left as the ROM routine leaves it.
- Verified after:
  - NetScorch68k's expired-certificate page on the IIci shows the Mac's UTC time correctly (19:22 UTC, matching the host), and HTTPS pages load. The Quadra 650 is still correct (19:24 UTC).
  - PRAM: the IIci now saves its settings to the right bytes. Before the fix, byte 0x01 had been left as 0xFF; it is now 0x80 (DynWait), and 0x02-0x03, 0x56-0x58 and 0xB8-0xB9 now hold the System's own values. A second IIci boot kept them. Between the IIci and the Quadra 650, only 0x58 and the default startup device (0x78-0x7B) change, because each ROM writes its own value into the shared XPRAM file. This is likely also the cause of the Quadra 900 note ("Closed by decision"), where every write decoded as register 0x01, but that was not retested, as the ROM is dropped.
  - IIci and Quadra 650 boot and shut down from the Special menu.
  - Release and the four warning builds: 0 warnings, built with the sandbox's g++ 13.3.0 and SDL3 3.2.31, since GCC 16.2.0 was not installed.
  - Not run: `cputest`. This sandbox has no `macemutest` user, ROM or disk image set up for it, and the change touches no CPU code.

### `CLKNOMEM` reads keep D2's upper bytes: no grey-screen wait on the IIci

User, 2026-12-20, testing the v3.05 build: "I can't boot on the newest basilisk68k", then "IICI won't boot, quadra does", "it sat on a grey screen for ages, then booted" and "it does it every boot, that hang is new and unwanted". A regression from the D0 fix above.

- Cause: the IIci ROM checks PRAM very early in boot, before RAM is set up (ROM offset 0xB2FE). It reads the 4 signature bytes at 0x0C one at a time, shifting D2 left 8 bits before each read, and compares D2 with 'NuMc'. The ROM's ClkNoMem shifts the byte into D2's low 8 bits only, but the `CLKNOMEM` emul op set all of D2 to the byte. A gdb breakpoint on the compare (0x400B320 with 64 MB) showed D2 = `0x00000063`. So the check failed at every boot, and the ROM reset PRAM: signature, 0x20-0xFF to zero, and its defaults, including the default startup device at 0x76-0x7B (`0001 FFFF FFDF`, SCSI ID 0). It then waited on a grey screen for about 22 s for that SCSI disk before falling back to the emulator's disks. Before the D0 fix, the reset's own multi-byte writes went wrong, so the startup device was never written and there was no wait. The Quadra 650 ROM was not affected. This is the PRAM reset noted for the Quadra 900 ROM ("Closed by decision").
- Fix: every `CLKNOMEM` read (XPRAM, PRAM and the clock) sets only D2's low byte (`set_clk_read_byte`), as the ROM routine does. The later `_ReadXPRam` check at ROM offset 0xC616 already passed.
- Verified after (IIci, 25 MHz cap, 64 MB):
  - The signature check passes, and PRAM is no longer reset: after a boot, 0x0C-0x0F hold 'NuMc' and 0x78-0x7B hold the emulator's `0000 0000`.
  - No grey-screen wait, with the PRAM saved by an earlier IIci boot and with no PRAM file. Measured on screen grabs once a second: about 22 s of grey before the fix, none after. The build before the D0 fix had none either.
  - The clock is still right: a folder made on the IIci was dated 20:29:21 UTC, against 20:29:23 on the host.
  - The Quadra 650 still boots. Every guest was shut down from the Special menu (over AppleBridge).
  - Release and the four warning builds: 0 warnings (g++ 13.3.0, SDL3 3.2.31).
  - Not run: `cputest` (no CPU code touched; not set up in this sandbox).
