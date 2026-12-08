# basilisk68k plan

This file lists open items only. Finished work is in `completed.md`.

Basilisk68k (68k) is the only emulator in this repo. It is Linux x86_64 only, built with GCC and CMake, and uses SDL3 and Dear ImGui (vendored in `src/imgui`).

## Status

- Version 2.6 is released: tag `v2.6` at `d88a38f5`, the Latest GitHub release (2026-12-08). Earlier releases: `v2.4` (`efd71093`, 2026-12-05), `v2.2` (`5f30c44e`, 2026-12-04) and `v2.0` (`7fcf9488`, 2026-12-03).
- Since the tag, not yet released: the serial port rework (`f33c6a9b`), the JIT fix that keeps the CPU's CCR across compiled FBcc/FScc (`3504d21f`; StyleWriter II error type 4 on the Quadra 650 ROM), the CD-ROM work (`25aaa298`: drives added by hand, digital CD audio, bin/cue rework and in every build; see Open items 1), the SCSI pass-through removal (`f948a358`) the floppy work (`4a4e3478`: no phantom drives, Floppy column, Show device files) and the settings window dialog fix (`1f90d518`). The version is still 2.6. See `completed.md`.
- The last code change is `1f90d518`.
- Supported machines: the IIci ROM as `modelid 5` (68030 with FPU) and the Quadra 650 ROM as `modelid 14` (68040). The settings window calls them "Mac IICI (System 7.0+)" and "Quadra 650 (System 7.5+)". `modelid 14` is the Quadra 900's ID, so Mac OS identifies it as a Quadra 900 (Gestalt machine type 20).
- The Quadra 900 ROM is dropped by the user's choice (see `completed.md`, Closed by decision). Do not spend time on it.

## Resume

1. `cd /root/basilisk68k && git status && git log --oneline -15`.
2. Read Working rules, Open decisions and Open items.
3. Ask the open decisions one at a time, in the reply text, not with `ask_user` (the user cannot see text written before an `ask_user` prompt). Explain each one first. Do not start any behaviour change before an answer.
4. To build and run, follow Environment.

`plan.md` is the durable record. Session checkpoints are not in the repo and may not exist in a new session.

## Open decisions

None.

## Open items

From the review of code that had never been run (2026-12-08, after the user asked what else had been overlooked the way TUN/TAP was). The user chose serial first, and it is done (`f33c6a9b`). The rest, in the suggested order; each needs a plan agreed with the user first, as serial had:

1. **Real CD drives: committed as `25aaa298` (2026-12-08); waiting for the user's test on their SATA drive.** Plan agreed: (1) confirm at runtime, (2) drive detection, (3) digital audio through SDL, (4) permission hint and docs. The user's choices: include the audio work although only the fake drive can test it (their SATA drive has no discs); drives are added by hand with an **Add CD Drive...** button on the Volumes tab, not automatically; names shown and saved as the serial ports do (`sr0: <by-id name>` in the list, the `/dev/disk/by-id/...` path saved). Assumed, not objected to: an existing `cdrom /dev/cdrom` line stays until removed; a drive already in the list (by real path) is not offered again.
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
   - Fixed (uncommitted): `bincue.cpp` disc layout and player rewritten. Cue parser skips REM/TITLE/PERFORMER/SONGWRITER/CATALOG/CDTEXTFILE/ISRC anywhere, ignores unknown keywords after FILE, takes CRLF, blank lines and a BOM, applies FLAGS to the control bits, and only reads regular files up to 1 MB (so disk images and devices are not read). Each disc frame maps to a file sector or silence (PREGAP/POSTGAP); TOC and Sub-Q use real-disc addresses (+150). `pread` on one fd. A reader thread per player fills a 2 s ring; the audio callback only copies; one `std::mutex` guards everything; left/right volume applied per channel and returned exactly; close joins the thread and frees everything. `cdrom.cpp` position type 0 adds 150. `WITH_BINCUE` and the `BINCUE` define removed (bin/cue in every build), `InitBinCue`/`ExitBinCue` removed. Real drives: `open_cdaudio` (TOC and `CDROMREADAUDIO` callbacks in `sys_unix.cpp`, the reader on its own fd, reopened after a failed read); all analogue ioctls (`CDROMPLAYMSF`, PAUSE, RESUME, STOP, VOLCTRL, VOLREAD, SUBCHNL) gone; eject stops the drive's player. Docs: `docs/cdrom.md`, readme CD-ROM section, `WITH_BINCUE` dropped from the readme.
   - Verified: harness (all of 1-13 fixed; TSan clean apart from the harness's own flags; ASan no leaks; drive path with failing reads, TOC reloads and close while playing); emulator ASan build: ripper-style `mixed.cue` and the fake drive give the same TOC as each other, positions 2 s into track 2, volume 128/64 back exactly, block 2198 at 00:31:23, and the SDL disk capture shows track 2 at full level, the scan at 0.6 into track 3, then track 3 at left 128/255 and right 64/255; no ASan/UBSan reports. Fake drive log: only `CDROMREADAUDIO` for audio. Sound off: play/status/scan give -50 as bin/cue always did. Release and the four warning builds: 0 warnings.
   - Step 4, done (user: yes): a CD drive that can't be opened for EACCES gets the serial ports' hint after `WARNING: Cannot open ...`, naming the device's group (`Sys_open`, CD drives only, so once per drive per launch). Confirmed first with a `root:cdrom` 660 `/dev/sr0` node and `macemutest` outside the group: only "Permission denied"; after: the hint names `cdrom`. Docs updated.
   - Also fixed (user asked): GCC's `-Wmaybe-uninitialized` on `default_id` in `VideoInit` (`video_sdl3.cpp`), seen only in the `-O1` ASan/UBSan build; a false positive, the search now sets it in one place after the loop, same result (the 640x480 run came up at 640x480).
   - Still to do: the user's real drive (detection, Add CD Drive, empty drive, tray) on their machine.
   - User, 2026-12-08: their SATA drive shows in the Add CD Drive list. They have no discs; suggested checks without one: saved by-id name, empty drive at boot (no icon, no warning), tray open/close while the Mac runs, idle CPU with the drive listed. User: "it seems fine". Next from them: a game's bin/cue, to hear its CD soundtrack (asked: disc found, music right speed and tracks, glitches, terminal output, and whether the cue has one FILE per track, which is not supported).

   Original notes: (`src/Unix/sys_unix.cpp`, `SysAddCDROMPrefs` and the `CDROM*` ioctls). `/dev/cdrom` is always added, plus devfs leftovers (`/dev/.devfsd`, `/dev/cdroms`; devfs left Linux in 2006). Audio CDs from a real drive play with `CDROMPLAYMSF`, which sends sound down the drive's analogue cable to the sound card; modern PCs and USB drives have none, so the audio is probably silent. Not confirmed: there is no drive here. Bin/cue images are fine (they play through SDL).
2. **Real floppy drives: committed as `4a4e3478` (2026-12-08).** The user's choices: fix the phantom drives and the read-only flag, leave disk detection after start-up as is (`DISK_INSERT_CHECK` 0; `SysMediaArrived` has no callers), and add a **Floppy** column next to CD-ROM in the volume list.
   - Confirmed first: with no `floppy` prefs, `SonyInit` added `/dev/fd0` and `/dev/fd1`, so the Mac had two floppy drives (`-5` in the drive queue, `cdtest`) with nothing behind them; strace showed 4 failed opens per run, no polling. Read-only: with `floppy /dev/fd/0` (a descriptor, but a name starting `/dev/fd`), gdb on the ASan build showed `is_floppy` true, fd 8, `FDGETDRVSTAT` returning -25 (ENOTTY), then `stat.flags` read uninitialised.
   - Done: `SysAddFloppyPrefs` removed (with its devfs `/dev/floppy` scan), so there are no floppy drives unless the prefs name some; `SysIsReadOnly` returns the open's read-only state when `FDGETDRVSTAT` fails; Floppy column (`volume_t::floppy`, saved as `floppy` prefs, exclusive with CD-ROM). Also found while testing it, on the committed build too: the CD-ROM checkbox could not be clicked (the row's full-width Selectable took the click); fixed with `ImGuiSelectableFlags_AllowOverlap`. Readme Floppy Disks section.
   - Verified (release): no `-5` drives without floppy prefs; a 1.4 MB HFS image as `floppy` mounts with the floppy icon (one `-5` drive); gdb: `SysIsReadOnly` returns `false` (the open's state) for `/dev/fd/0`; on Xvfb the Floppy and CD-ROM boxes tick and clear each other, rows still select and drag, and Save Settings wrote `floppy` and `cdrom` lines.
   - USB floppy drives (user, 2026-12-08: "do the show device files button instead, option a sounds complex and messy", over an Add Floppy Drive list found by USB subclass 4, UFI): the file browser takes a `device_option`; **Add...** on the Volumes tab sets it, giving a **Show device files** checkbox that also lists block devices (labelled "device"; symlinks followed, so `/dev/disk/by-id` works). The volume list shows "Device" for a block device's size instead of "0 bytes". Checked on Xvfb with a fake `/dev/sdz` and `/dev/disk/by-id/usb-TEAC_FD-05PUB_FAKE-0:0`: hidden with the box clear, listed with it ticked, double-click added it (Size "Device"), Floppy ticked, Save Settings wrote `floppy /dev/disk/by-id/usb-TEAC_FD-05PUB_FAKE-0:0`. Not tried with a real drive. Then (user's suggestion): ticking the box goes to `/dev/disk/by-id` (`/dev` if there is none) and clearing it goes back to the folder it was ticked in; checked on Xvfb the same way. Original notes: (`SysAddFloppyPrefs`). `/dev/fd0` and `/dev/fd1` are always added (devfs `/dev/floppy` otherwise). USB floppy drives appear as `/dev/sdX`. PC drives cannot read 400K/800K Mac disks, so only 1.4 MB disks could ever work.
3. **SCSI pass-through: removed by the user's choice in `f948a358` (2026-12-08).** See `completed.md`, Closed by decision.

Left from serial: parity on a real wire is unverified (see `completed.md`, Serial port rework).

## Observed, not investigated

None.

## Inherited TODO items

None left. Each item from the old Basilisk II `TODO` file is done (`completed.md`) or left as is (`unimplemented.md`).

## Planned work

None approved. The CPU core work is finished. The three fs-uae comparisons are finished and every difference they found is fixed (see `completed.md`, up to `42ea3ff9`). The FPU bug hunt is finished: see `completed.md`, from "FPU wrong-answer fixes from the bug hunt" on, and `unimplemented.md` for the limits left. The original steps 1–8 are finished, moot or dropped (see `completed.md`). The MMU port and A/UX support are dropped by the user's choice (see `completed.md`, Closed by decision). Known limits left by the user's choice are in `unimplemented.md`.

Any later CPU or FPU fix is made in the vendored UAE core, in place, in small verified pieces (as with the FPU, `ROL.L`, JIT checksum and fs-uae CPU fixes). Replacing the core with fs-uae's is off the table, by the user's choice (2026-12-03). The FPU keeps host long double arithmetic and its bugs are fixed one at a time; SoftFloat is declined (2026-12-03).

## Working rules

These come from the user's instructions. Follow them in every session.

- Ask before any behaviour change, one question at a time, in the reply text. Do not use `ask_user`: the user cannot see text written before its prompt.
- Answer discussion questions in plain prose. Explain things in plain terms; the user is not a programmer.
- Before blaming a cause for a user-reported bug, confirm the settings the user actually uses. Do not assume defaults.
- Stop promptly when told, and do not keep working on topics the user has dropped.
- Do not delegate work to sub-agents. Do the work directly.
- Toolchain: GCC and CMake only. No Clang tooling (clang-format, clang-tidy).
- Platform: Linux only. Do not add macOS or Windows code paths.
- Do not add features the user did not request. State assumptions. If a design detail is unclear, ask. Avoid hardcoded control assignments in remapping features.
- Confirm each bug at runtime (ASan/UBSan or gdb) before changing code.
- Commit and push only on explicit instruction. Use `git -c user.name=nerdistmonk -c user.email=5949983+nerdistmonk@users.noreply.github.com`. Add the trailer `Co-authored-by: copilot-swe-agent[bot] <198982749+Copilot@users.noreply.github.com>`.
- Close background processes cleanly. Stop emulators by literal PID. Do not use `pkill`, `killall` or `kill $VAR`.
- Shut a running Mac down with Special > Shut Down before quitting the emulator. Killing it is like pulling the power cord and can corrupt the disk image.
- fs-uae is the only reference for CPU and FPU behaviour. Don't use other emulators' code (ARAnyM is ruled out, see `completed.md`, Closed by decision) or manuals over it.
- The decisions recorded in `completed.md` are the user's. Do not reverse them without asking.
- Debug aids that are off but deliberate (FLIGHT_RECORDER, COUNT_INSTRS, PROFILE_COMPILE_TIME, PROFILE_UNTRANSLATED_INSNS, the MONITOR packet dumps in ether/serial) are not removal candidates unless the user asks.

## Environment

- No Docker; the user asked for that.
- Compiler: GCC 16.2.0 in `/opt/gcc-16.2.0` is the reference. If it is missing, build it (see Building GCC 16.2.0). The host's `g++-14` (GCC 14.2.0) also builds. The default `g++` is GCC 13.3.0. No `-std` flag is set, so the compiler default applies.
- SDL3 3.4.20 is at `/opt/sdl3`, built from the GitHub release tarball (it needed `libxtst-dev` and the X11, Wayland, ALSA and PipeWire dev packages). Every CMake configure needs `PKG_CONFIG_PATH=/opt/sdl3/lib/pkgconfig`. Without it, configure fails with `Package 'sdl3', required by 'virtual:world', not found`. The binary's RUNPATH is `/opt/sdl3/lib`.
- Release build: `PKG_CONFIG_PATH=/opt/sdl3/lib/pkgconfig CC=/opt/gcc-16.2.0/bin/gcc CXX=/opt/gcc-16.2.0/bin/g++ ./build_release`. The output is `build/release/basilisk68k`. `build_release` and `build_debug` set neither `PKG_CONFIG_PATH` nor a compiler, so pass both. Expect 0 errors and 0 warnings.
- fs-uae reference: the user uploads `fs-uae-main.tar.bz2` (the `nerdistmonk/fs-uae` repo no longer exists); extract it with `mkdir /tmp/fsuae && tar -xjf <upload dir>/fs-uae-main.tar.bz2 -C /tmp/fsuae --strip-components=1` (about 120 MB). Uploads are in `~/.copilot/uploads/<date>-<id>/`. Its generated CPU handlers are committed (`cpuemu_0.cpp` and up, named `op_XXXX_N_ff`).
- Warning builds: besides the release, every code change must give 0 warnings in four builds, configured with the manual-build command below into `/tmp/wb-1` (`-DCMAKE_BUILD_TYPE=Release -DENABLE_JIT_COMPILER=OFF`), `/tmp/wb-2` (`-DCMAKE_BUILD_TYPE=Release -DENABLE_STANDALONE_GUI=ON`), `/tmp/wb-3` (no build type, `-DCMAKE_C_FLAGS="-g -O2" -DCMAKE_CXX_FLAGS="-g -O2"`, with the same options as wb-2) and `/tmp/wb-4` (`-DCMAKE_BUILD_TYPE=Release -DADDRESSING=banks`; configure prints a CMake warning that the JIT is disabled, which is expected and not counted). Count with `cmake --build /tmp/wb-N -j2 2>&1 | grep -ci warning`. The generated CPU code is in `/tmp/wb-1/cpuemu.cpp` and the JIT's in `/tmp/wb-2/compemu.cpp`.
- gdb stub: the system `gdb` has no m68k support (`set architecture m68k` gives `Undefined item`). Use `gdb-multiarch` (`apt-get install gdb-multiarch`). The steps in `docs/gdb_userguide.md` were checked with gdb-multiarch 15.1.
- Manual build (for options such as `-DENABLE_STANDALONE_GUI=ON`): `PKG_CONFIG_PATH=/opt/sdl3/lib/pkgconfig cmake -S src/Unix -B build/<name> -DCMAKE_C_COMPILER=/opt/gcc-16.2.0/bin/gcc -DCMAKE_CXX_COMPILER=/opt/gcc-16.2.0/bin/g++ && cmake --build build/<name> -j$(nproc)`.
- A normal build runs against the system libstdc++: it needs `GLIBCXX_3.4.31`, and the system library has up to 3.4.33. Sanitizer builds need GCC 16's `libasan` and `libubsan`, so run them with `LD_LIBRARY_PATH=/opt/gcc-16.2.0/lib64`. If `/opt/gcc-16.2.0/lib64` has no `libasan` (the GCC 16 build in some sandboxes has no libsanitizer; configure then fails with "cannot find -lasan"), build the sanitizer build with `gcc-14`/`g++-14`, whose libraries are in the system. ASan's leak check ends the process before buffered stdout is written, so run with `ASAN_OPTIONS=detect_leaks=0` when the emulator's printed messages matter.
- CMake writes `config.h` and the generated CPU sources (`cpudefs.cpp`, `cpuemu.cpp`, `cputbl.h`, `cpustbl.cpp`, `compemu.cpp`, `compstbl.cpp`, `comptbl.h`) into the build directory. A `config.h` left in `src/Unix` by an old autotools build stops configure with an error. Delete it.
- Option probes (`src/Unix/cmake/tests/`) are run during configure and cached. Delete the build directory to rerun them.
- Run as `macemutest`. Root runs work since the real-time scheduling removal (see `completed.md`, 2.0 bug sweep), but `macemutest` cannot read `/root` and a non-root run is the normal case.
- Start Xvfb on `:99` before any run. A killed emulator makes the next boot print "may not have been shut down properly". That is expected.
- Boot with audio off:
  `runuser -u macemutest -- env DISPLAY=:99 HOME=/home/macemutest/bii-home XDG_RUNTIME_DIR=/tmp/runtime-macemutest /home/macemutest/b68k/basilisk68k --config <prefs>`. Copy `build/release/` into `/home/macemutest/b68k` first. `macemutest` cannot read `/root`.
- The prefs file must be readable by `macemutest`, so put it in `/tmp`. The System 7 test prefs: `rom /home/macemutest/roms/IICI.ROM`, `disk /home/macemutest/bii-hdd/system7-test.img`, `ramsize 67108864`, `ignoresegv true`, `nogui true`, `nocdrom true`, `nosound true`. The default `modelid 5` gives a 68030 with FPU, and any `cpu`/`fpu` lines are ignored. With an older binary, `cpu 3` and `fpu false`, the IIci ROM hangs on a black screen.
- `--nogui` is headless on its own. An optional `true` or `false` after it is consumed (`src/Unix/main_unix.cpp:241-253`). Without `--nogui`, the settings window blocks a headless run.
- `ether tapN` needs no capability once the tap exists and is owned by the user: as root, `ip tuntap add dev tap0 mode tap user macemutest; ip link set tap0 up`, then run the emulator unprivileged in the host network namespace (an `unshare -Urn` namespace gives the process `CAP_NET_ADMIN` and so does not test this). Check the data path with `strace -f -e trace=read,write -p <pid>` (guest AARP probes appear as writes to the tun fd) and by injecting a frame with an AF_PACKET socket on `tap0` (appears as a read). Legacy `ether tun` needs `CAP_NET_ADMIN`; create `/dev/net/tun` (char 10:200, mode 666), then run with `setpriv --reuid=1001 --regid=1001 --clear-groups --inh-caps +net_admin --ambient-caps +net_admin -- <command>`. Without the capability, a blocking "Cannot attach to Ethernet card" dialog appears.
- Xvfb, PipeWire and WirePlumber are installed. sway, grim, wlrctl and ImageMagick are not: `apt-get install sway grim wlrctl imagemagick` before GUI or screenshot work.
- Screenshot: Xvfb `import -window root -display :99 <file>`. Headless sway: `grim -o HEADLESS-1 <file>`. `swaymsg seat seat0 cursor` does not give the seat a pointer (`swaymsg -t get_seats` shows `capabilities: 0`), so clicks need a `zwlr_virtual_pointer_v1` client. `wlrctl pointer` moves are relative, and its virtual pointer lasts only as long as its process.
- Xvfb input: use `xdotool` with separate `mousedown`/`mouseup` and a short sleep. `xdotool click` and the first press after boot are often lost. With a 640x480 Mac screen centred on a 1280x1024 Xvfb, Special is at (552,281) and Shut Down at (568,411). Press on Special, move a pixel, check that the menu is open (the area under it turns white), drag down to Shut Down and release. Retry if the menu did not open.
- gdb on a running emulator: attach as root with `gdb -p <pid>`, then `p/x ReadMacInt32(<mac addr>)`. In gdb scripts, don't name a convenience variable `$pc`, `$sp` or `$fp`: they are host registers, and setting `$pc` crashes the emulator. Handle the emulator's signals with `handle SIGSEGV SIGUSR1 SIGUSR2 SIGALRM SIGPIPE SIGBUS nostop noprint pass`.
- ROMs are in `/home/macemutest/roms/`: `IICI.ROM`, `Q650.ROM` (run as `modelid 14`), `Q900.ROM` (dropped), `mac_oldworld_rom4mb.rom`, `newworld86.rom`. HDD images are in `/home/macemutest/bii-hdd/`. Boot from a copy of `system7-fresh.img`. A boot writes to the disk, and a booted image may stop booting.
- Benchmark: MacBench 2.0, uploaded by the user as `MacBench_2_0.sit` (extract with `unar`). Its `Results` folder holds real-machine scores (Processor: IIci 2.05, PowerBook 150 2.99, IIfx 4.60, Quadra 700 7.61, Quadra 950 10.14, Quadra 840AV 12.13). Copy the app onto an HFS image with `hcopy -m` (hfsutils) from MacBinary. The Processor test takes a few minutes with the speed limit on.
- Guest test apps for CPU and FPU fixes are in `claude/cputest/`. Each is a small 68k app that runs from Startup Items, stores its results in its A5 world, and waits; the host reads them from `/proc/<pid>/mem` and tells it to continue. `cputest` checks the fs-uae CPU fixes (50 checks), `cputest2` the second comparison's fixes (16 on the 68030, 17 on the 68040), `cputest3` the third's, including odd jump targets (64 and 67), `cputest4` odd exception vectors (18 and 16), `cputest5` JIT flag reloads before compiled Scc (15), `cputest6` V kept through the JIT's Z fix-up in ADDX/SUBX/NEGX and the bit ops (65), `fputest2` packed decimal (78) and `fputest3` signed zero, infinity and .X padding (38, looped so the JIT compiles them), `fputest4` FPU flags and conversions (97), `fputest5` FPU rounding precision and mode (62), `fputest6` FPU condition codes and exception flags (29) and `fputest7` FBcc and FScc leaving CCR alone in compiled code (40; fails with the JIT on before the fix, Quadra 650 ROM SANE's compare pattern). `serialtest` checks the Modem port (open, SerReset at 8 configs, SerSetBaud, write, read, close; 16 checks): run it with `SERIALA` set to one end of `socat -d -d pty,raw,echo=0,link=/tmp/serA,user=macemutest,mode=600 pty,raw,echo=0,link=/tmp/serB` and `SER_PEER=/tmp/serB`, or to a `|command` that echoes (`SER_ECHO=1`); `SER_NOCLOSE=1` leaves the port open for the quit test, and `STRACE=/tmp/<file>` runs the emulator under strace to see the terminal settings and child processes (see the headers of `run.sh` and `serialtest.py`). Needs `binutils-m68k-linux-gnu`, `hfsutils`, `xdotool`, ImageMagick and `bc`, plus `system7-fresh.img` and the ROMs above.
  - `claude/cputest/build.sh [out]` assembles the apps into MacBinary files (default `/tmp/cputest`), using `mkapp.py`.
  - CD (2026-12-08): `sh claude/cputest/build-fakecd.sh` builds `fakecd.so` (LD_PRELOAD fake SATA drive, `/dev/sr0` and `/dev/cdrom`; see the header of `fakecd.c` for its `FAKECD_*` settings) and a test disc in `/tmp/fakecd` (HFS data track "FakeCD", three 20 s tone tracks: 441 Hz, 882 Hz, 1323 Hz left only); `sh claude/cputest/build-bincue.sh` makes `mixed.bin` with `mixed.cue` (ripper style), `mixed-plain.cue`, `noTrack.cue` and `pregap.cue` from it. `cdtest` lists the drive queue and makes the CD driver's audio calls (TOC, play track 2, status, Q subcode, pause, resume, scan 1 s, play track 3 at volume 128/64 for 1 s, stop, play from block 2198). Run with `CDROM=<cue or device> [SOUND=1] [FAKECD=/tmp/fakecd/fakecd.so FAKECD_DATA=... FAKECD_AUDIO=... FAKECD_TRACKS=1500,1500,1500 FAKECD_STATE=... FAKECD_LOG=...] run.sh <emulator> <label> /tmp/cputest/cdtest.bin claude/cputest/cdtest.py`. With `SOUND=1` and `EMUENV="SDL_AUDIO_DRIVER=disk SDL_AUDIO_DISK_OUTPUT_FILE=/tmp/cdrun/cap.raw"` (a directory `macemutest` can write), `python3 claude/cputest/audiocap.py <capture> 44100` shows which tone played when, per channel (the capture runs at the Mac's output rate, 44100 Hz here, whatever `SDL_AUDIO_FREQUENCY` says). With an ASan build and the fake drive, add `verify_asan_link_order=0` to `ASAN_OPTIONS`.
  - SCSI (2026-12-08): `scsitest` checks the empty-bus SCSI Manager (SCSIReset, SCSIGet and SCSISelect for IDs 0-6, SCSIStat, SCSIMgrBusy, SCSICmd/Read/Complete with no target, SCSIMsgIn/MsgOut; 16 checks) and, with `SCSI_UNKNOWN=1`, the unknown selectors 7 and 20 (3 more): `[SCSI_UNKNOWN=1] run.sh <emulator> <label> /tmp/cputest/scsitest.bin claude/cputest/scsitest.py`. `EXTRAPREFS="line;line"` adds prefs lines to any run.
  - `[ROM=Q650.ROM MODEL=14 CPU=4 JIT=true] claude/cputest/run.sh <emulator> <label> /tmp/cputest/fputest3.bin claude/cputest/fputest3.py` copies the emulator to `/home/macemutest/b68k/cputest-bin`, boots a copy of the image on its own Xvfb `:99` (do not start one first), prints the results (`bad 0` is a pass), and shuts the Mac down with `mac_shutdown.sh` (Special > Shut Down by mouse). The default is the IIci with the JIT off. Logs, results and a screenshot go to `$OUT` (default `/tmp/cputest`).
  - Baseline (`cputest5` added 2026-12-07, `cputest6` and `fputest7` 2026-12-08; `fputest7` was checked on the IIci with the JIT on and the Quadra 650 with it off and on): every app gives `bad 0` on the IIci and the Quadra 650 with the JIT off and on, except: `fputest5` with the JIT off, 1 bad on the IIci and 2 on the Quadra 650 (check 37, and 61 on the 68040: the 2^-140 storage form, kept by the user's choice); and with the JIT on, `fputest4`, `5` and `6` give 30, 26 and 3 bad on the IIci and 30, 27 and 3 on the Quadra 650, all known (see `unimplemented.md`). `fputest5` and `fputest6` skip their 68040 checks on the IIci. The banks build (no JIT) gives the same results as the direct build with the JIT off (2026-12-04). Run the apps one at a time, never two at once: they share Xvfb `:99` and the disk image copy; the sandbox has 2 cores.
  - Clipboard: `[ROM=… MODEL=… CPU=… JIT=…] claude/cputest/cliprun.sh <emulator> <label> x11|wayland` puts known text on the Linux clipboard (`xclip` or `wl-copy`, from apt `xclip wl-clipboard`), boots `cliptest` and checks that the Mac reads it (GetScrap) and that the Mac's PutScrap reaches Linux. Expected: two `bad 0` lines. `wayland` starts its own headless sway and clicks with `vptr.c`, a small `zwlr_virtual_pointer_v1` client built from `wlr-virtual-pointer-unstable-v1.xml` (needs `libwayland-dev` and `wayland-scanner`). On Wayland, SDL3 sets the clipboard only after an input event, so the runner clicks the Mac desktop first.
  - Paranoia (Kahan's floating-point test, `claude/cputest/paranoia/`, `paranoia.c` unchanged): `sh claude/cputest/paranoia/build.sh` builds `paranoia.bin` and `paranoiadouble.bin` in `/tmp/cputest` with Retro68's Docker image (`docker pull ghcr.io/autc04/retro68`, 5.6 GB; start `dockerd` first). Docker is off-limits now (first line of this section), so these two can't be rebuilt without the user's approval. The SANE and MPW builds below need no Docker. They are console apps; `main.c` keeps a copy of the report in memory, and the wrapper's `sqrt` uses FSQRT, since Newlib's is software. Run with `run.sh <emulator> <label> /tmp/cputest/paranoia.bin claude/cputest/paranoia/paranoia.py`. Expected (2026-12-04, IIci and Quadra 650, JIT off and on, all the same): `paranoia` (FPCR extended, the default) "flaws 1", the known result of double rounding with 11 extra bits; `paranoiadouble` (FPCR double) "flaws 0", "Rounding appears to conform to the proposed IEEE standard P754" and "Excellent". QEMU's 68030 says "except for possibly Double Rounding during Gradual Underflow" for `paranoiadouble`; fs-uae's SoftFloat agrees with us (one rounding into the double denormal range). kanjitalk755's Basilisk II (`21d64dd`, built with its defaults: IEEE FPU core, JIT, SDL3) gives "serious defects 1, flaws 2" for both apps on both machines, JIT off and on: it ignores the FPCR double precision, its FCMP subtracts, so equal infinities compare unordered (the serious defect and a flaw), and 0/0 gives the x86's negative NaN.
  - SANE paranoia (no Docker): `sh claude/cputest/paranoia/build-sane.sh` builds `/tmp/cputest/paranoiasane.bin` with Ubuntu's `gcc-m68k-linux-gnu` and `binutils-m68k-linux-gnu` (apt) and a small runtime in `paranoia/sane/` (headers, `crt0.s`, `link.ld`, `sanert.c`). Every floating-point operation, compare and conversion goes through `_FP68K`, and `log`/`pow` through `_Elems68K`; the app has no FPU instructions. The code is linked at 0 and `crt0.s` relocates it at start-up from a table appended to the image. `printf` formats numbers with SANE's binary-to-decimal. The report starts with a self-check of the SANE calls. Run with `WAIT=150 ABORT=1 run.sh <emulator> <label> /tmp/cputest/paranoiasane.bin claude/cputest/paranoia/paranoia.py`: `WAIT` is the number of 2 s polls, and `ABORT=1` asks a stalled app to stop (the next SANE call or `printf` returns to `main`) so the Mac can still be shut down from the menu. Expected, IIci `modelid 5`, JIT off and on (2026-12-07, after the flag reload fix): "failures 0, serious defects 0, defects 0, flaws 1", "Satisfactory though flawed", the same report either way. The Quadra 650 (`modelid 14`) with the JIT on gives the same report (2026-12-08). Its ROM's SANE uses FPU instructions (the IIci's is software), so on that machine the JIT FPU compiler runs SANE's own code. `mac_shutdown.sh` needs `bc`. `JITBL=<ranges>` passes a `jitblacklist` (separate ranges with `,` or `;`) for narrowing JIT faults.
  - MPW paranoia (the review's build, `claude/cputest/paranoia/mpw/`, no Docker; 2026-12-08):
    - One-time setup:
      - `python3 ndif.py <user's mpw-gm.img_0.bin> /tmp/mpw/mpw.img` expands the user's MPW 3.5 image (78 MB). It is not in the repo.
      - `sh build.sh` assembles `launcher.bin`, `b2dtest.bin` and `powtest.bin` into `/tmp/cputest`. It also builds `replay` there when the fs-uae upload is extracted at `/tmp/fsuae`.
    - `mpwrun.sh <emulator> <label>` boots System 7 with the launcher in Startup Items. The launcher starts the MPW Shell, which runs `build.mpw` from its own Startup Items: MPW SC `-mc68881 -elems881`, link, run, quit. The output lands in `/tmp/cputest/paranoia.out-<label>.txt`. `VARIANT` picks the source:
      - unset: `../paranoia.c` with `shim.c`, the reviewer's build;
      - `64`: `paranoia64.c` with `shim64.c`, extended storage;
      - `pow00`: `pow00.c`, which prints what the shim and pow get for 0^0.
    - A run takes seconds. Expected on the IIci (`modelid 5`) and the Quadra 650, JIT off and on:
      - unset: the review's defects and the pow hang (build artifacts, see `completed.md`). The hang needs the Force Quit alert and a hand shutdown.
      - `64`: "No failures, defects nor flaws", "Excellent!".
    - `romtrace.sh <emulator> <label> /tmp/cputest/b2dtest.bin b2dread.py` (or `powtest.bin` with `powread.py`) runs the IIci ROM's SANE B2D (or XPWRY) on chosen values, with gdb logging every FPU op from that ROM range.
      - `check.py <trace> /tmp/cputest/replay` replays the ops through fs-uae's SoftFloat. Expected: B2D 1,260 ops, 0 mismatches; pow 4, 0.
      - `dec.py` prints one call's register history.
    - `unicorn-b2d.py <IICI.ROM>` runs the same B2D in Unicorn (pip, in a venv).
    - `guest.py <pid> <command>` reads a running guest: markers, PC histogram, stack, dump. It uses `nm`, so the emulator must not be stripped.
  - StyleWriter printing (`claude/cputest/stylewriter/`, 2026-12-08): `swrun.sh <emulator> <disk.img> <label>` boots a copy of a disk with a fake StyleWriter (`fakesw.py`, answering as the user's printer did) on the Printer port through a socat pty pair, prints with Finder's File > Print Desktop, and reports PASS (the driver sent page data), FAIL (it stopped after sending "A", the JIT CCR bug fixed in `3504d21f`) or UNKNOWN. Defaults: Quadra 650 ROM, `modelid 14`, JIT and JIT FPU on. It needs a disk with a StyleWriter desktop printer on the Printer Port, such as the user's StyleWriter II test disk (their upload `test.bz2`, not in the repo; ask for it). A PASS ends with the paper-size alert (the fake printer does not answer that query), then the Mac is shut down from the menu. After a FAIL the Mac is frozen; the script prints the PIDs to stop. Menu positions are for that disk (`PRINTY`, `SHUTY`). Checked with `3504d21f`: PASS, shut down cleanly.
  - To add checks, copy an app and its reader: the app fills result slots, and the reader's `chk` lines compare them with the expected values. Keep the tag unique, since the reader finds the results by searching guest memory for it.
- Host tools are in `claude/tools/`:
  - `fpu-oracle/build.sh [fs-uae dir] [out]` builds host programs that print expected FPU results from fs-uae's SoftFloat and FPSR rules. The defaults are `/tmp/fsuae` (the extracted fs-uae upload) and `/tmp/fpu-oracle`; `CXX` overrides `/opt/gcc-16.2.0/bin/g++`. `oracle` covers `fputest4`, `oracle5` `fputest5`, and `oracle6` and `oracle7` the two halves of `fputest6`. `dh <seed> <count>` checks our packed decimal (`decimal.cpp`) against fs-uae on random values: `bad_in 0` is a pass, and about 0.35% `bad_out` is the approved ILOG departure. `rtest` checks the interpreter's rounding helper design (`0 differ` is a pass).
  - `tree2hfs.py <dir> <img> <MB> <volume>` copies a tree extracted by `unar` (data files plus AppleDouble `.rsrc` files) onto a new HFS image, keeping type, creator and resource forks. Needs hfsutils.
- The sandbox has no ALSA device. With `nosound false`, the emulator fails with "No audio device found".
- Full GUI testing needs Xorg and Wayland (sway). PipeWire is the preferred sound system. Xvfb is used for boot tests. Headless sway works for Wayland runs: `WLR_BACKENDS=headless WLR_LIBINPUT_NO_DEVICES=1 WLR_RENDERER=pixman sway -c /dev/null`, with `XDG_RUNTIME_DIR` set. The socket is created root-only, so `chmod` it for `macemutest`. Xwayland is not installed here. Synthetic pointer input does not exercise pointer confinement reliably (see `completed.md`, Video, audio, network and input).
- Sandbox results are not the user's results. The user tests on another machine with their own build.

## Building GCC 16.2.0

First check whether it is already there: `/opt/gcc-16.2.0/bin/g++ --version` should print `g++ (GCC) 16.2.0`. If it does, skip this section.

The user uploads the source as `gcc-16.2.0.tar.7z`. It is a cut-down tree, not the upstream release. Missing: `gcc/testsuite` (including `selftests`), `libstdc++-v3/testsuite`, `gcc/ada`, the bundled gmp, mpfr, mpc and isl, and `gcc/version.cc`. A plain `configure && make && make install` fails in three places. The recipe below works around each one. No compiler source is changed.

1. Host packages: `apt-get install g++-14 cmake p7zip-full bison libgmp-dev libmpfr-dev libmpc-dev libisl-dev`. The system GMP, MPFR, MPC and ISL replace the missing bundled copies.
2. Extract to `/root/gcc16`: `7z x gcc-16.2.0.tar.7z -so | tar -x -C /root/gcc16`. The tree is `/root/gcc16/gcc-16.2.0`.
3. Add two stubs for the missing test suites, before configuring:
   - `mkdir -p /root/gcc16/gcc-16.2.0/gcc/testsuite/selftests`. Without it, the build stops with `No rule to make target '.../gcc/testsuite/selftests', needed by 's-selftest-c'`.
   - Create `/root/gcc16/gcc-16.2.0/libstdc++-v3/testsuite/Makefile.in` with a tab before `@true`:
     ```
     # Stub: the libstdc++ testsuite is missing from this source tree.
     .DEFAULT:
     	@true
     ```
     Without it, libstdc++'s configure aborts, `libtool` is never generated, and the build fails later. If that already happened, delete `build/x86_64-pc-linux-gnu/libstdc++-v3` and rerun make.
4. Configure out of tree, with the host GCC 14:
   ```
   mkdir /root/gcc16/build && cd /root/gcc16/build
   CC=gcc-14 CXX=g++-14 ../gcc-16.2.0/configure --prefix=/opt/gcc-16.2.0 \
     --enable-languages=c,c++ --enable-libsanitizer --disable-multilib \
     --disable-bootstrap --disable-nls --disable-libgomp --disable-libitm \
     --disable-libvtv --disable-libssp --disable-libquadmath
   ```
   The user asked for C, C++ and the sanitizers only. `--disable-bootstrap` skips the three-stage build.
5. Build only the needed targets. A plain `make` also builds `libada`, which fails because `gcc/ada` is missing:
   ```
   make -j$(nproc) all-gcc all-target-libgcc all-target-libbacktrace \
     all-target-libatomic all-target-libstdc++-v3 all-target-libsanitizer
   ```
6. Install the same subset:
   ```
   make install-gcc install-target-libgcc install-target-libbacktrace \
     install-target-libatomic install-target-libstdc++-v3 install-target-libsanitizer
   ```
7. Check: `/opt/gcc-16.2.0/bin/gcc -v` prints the configure line above. Compile a small heap overflow with `-fsanitize=address` and confirm ASan reports it.
8. Delete `/root/gcc16/build` afterwards. It is about 4.3 GB, and the disk has filled up before. The install is about 1.9 GB.

## Repo notes

- `origin` is `nerdistmonk/basilisk68k`. The `upstream` remote is `kanjitalk755/macemu`. basilisk68k is a separate project, and nothing is synced from upstream.
- Use `git log --all` without a path filter. Path-filtered logs miss the history from before the flatten (`f53a9e6a`).
- `src/imgui/` is vendored Dear ImGui v1.93.1, unmodified apart from the added `imconfig.h` and `LICENSE`. Do not edit it. Replace it by re-vendoring a release.
- The standalone GUI sources are compiled with `STANDALONE_GUI` for `basilisk68kGUI` (`BII_GUI_SOURCES` in `src/Unix/CMakeLists.txt`).
- `docs/` holds the user guides (`bridging.md`, `gdb_userguide.md`) and `credits.md`. `build_release` and `build_debug` copy `docs/credits.md` beside the binary, where the About box's "See 'credits.md'" points.
