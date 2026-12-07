# basilisk68k plan

This file lists open items only. Finished work is in `completed.md`.

Basilisk68k (68k) is the only emulator in this repo. It is Linux x86_64 only, built with GCC and CMake, and uses SDL3 and Dear ImGui (vendored in `src/imgui`).

## Status

- Version 2.2 is released: tag `v2.2` at `5f30c44e`, the Latest GitHub release (2026-12-04). It carries the CPU and FPU work since `v2.0` (`7fcf9488`, 2026-12-03). The source is now version 2.4 (`src/core/version.h`, `src/Unix/CMakeLists.txt`), not released yet.
- The last code change is `a1eee48d` (tap button fixes and Ports tab notes, after the TUN/TAP rework `a63929f8`; see `completed.md`).
- Supported machines: the IIci ROM as `modelid 5` (68030 with FPU) and the Quadra 650 ROM as `modelid 14` (68040). The settings window calls them "Mac IICI (System 7.0+)" and "Quadra 650 (System 7.5+)". `modelid 14` is the Quadra 900's ID, so Mac OS identifies it as a Quadra 900 (Gestalt machine type 20).
- The Quadra 900 ROM is dropped by the user's choice (see `completed.md`, Closed by decision). Do not spend time on it.

## Resume

1. `cd /root/basilisk68k && git status && git log --oneline -15`.
2. Read Working rules, Open decisions and Open items.
3. Ask the open decisions one at a time, in the reply text, not with `ask_user` (the user cannot see text written before an `ask_user` prompt). Explain each one first. Do not start any behaviour change before an answer.
4. To build and run, follow Environment.

`plan.md` is the durable record. Session checkpoints are not in the repo and may not exist in a new session.

## Open decisions

- **Stable Ethernet address (from the review, see below).** The Mac's address is `fe:fd` plus the emulator's PID (`ether_unix.cpp`, near line 428), so the guest gets a new DHCP lease, and a new AppleTalk node, on every launch. A stable address (for example a pref, or one derived from the prefs file) would fix this. It is a behaviour change, so ask the user first.

## Open items

From the first outside review of v2.4 (Defender TD5, "basilisk68k vs. Basilisk II on Linux", 2026-12-07; it tested `78fc64e6`, before the TUN/TAP rework). Setup: System 7.6.1, `modelid 5` (68030 + FPU), 64 MB, the reviewer's MPW SC builds of netlib `paranoia.c` run through ToolServer, compared with kanjitalk755's Basilisk II `cd4d150`. Our own paranoia test (Retro68, FPU instructions directly) never calls SANE, which is why it missed the first item.

1. **SANE with the JIT on fails paranoia.** With the SANE build (software floating point through the Toolbox `_FP68K`/`_Elems68K` packages, pure integer 68k code) and the JIT on, paranoia reports inconsistent precision, `1/1.000..1 >= 1`, a non-monotonic sqrt and a NaN, then hangs. Basilisk II gives byte-identical output, so the fault is likely in JIT code we inherited. With the JIT off, basilisk68k completes (53 bits, "Satisfactory though flawed", 1 flaw), while Basilisk II's interpreter gets `pow` wrong and hangs. Reproduced here (2026-12-07, HEAD `7b0cf1e4`, IIci `modelid 5`, System 7.6, release build) with our own SANE build, `sh claude/cputest/paranoia/build-sane.sh` (see Environment). JIT off: "failures 0, serious defects 0, defects 0, flaws 1", "Satisfactory though flawed", the same as the reviewer's interpreter result. JIT on: "failures 3, serious defects 4, defects 1, flaws 1". The first difference is the radix search (Radix = 1, U1 = 0.5, then "MYSTERY: recalculated Radix = 2"), followed by `(1-U1)-1/2 < 1/2 is FALSE`, "Precision worse than 5 decimal figures", `1/1.000..1 >= 1`, `(1-U1) < 1` while `(1-U1) - 1 = 0`, a non-monotonic sqrt, sqrt rounding, and `0^0` giving NaN. It then stalls after milestone 100 (underflow thresholds) and has to be stopped by the host (ABRT). The start-up self-check (1+2, sqrt(2), pow(2,3), compares, 1/0, 0/0) is right with the JIT on too, so only last-bit results go wrong; a carry or extend flag (X) in compiled integer code inside Pack4 is the first suspect. Bisection with the `jitblacklist` pref (`JITBL=` in `run.sh`; separate ranges with `;`, since the parser does not step past a `,`), JIT on: every opcode kept out passes; compiling only 8000-ffff passes; only 0000-3fff passes; only 4000-7fff fails; keeping out 4000-4fff alone still fails. Keeping out 5000-5fff passes, then Scc/DBcc/TRAPcc, then Scc HI..EQ, then SEQ, then SEQ Dn alone (`57c0-57c7`). The SEQ Dn is in our runtime, not in SANE: `cmp()` in `sanert.c` does `seq; smi; svs` right after `_FP68K` returns, and FP68K (IIci ROM offset 0x70acc; it uses the FPU) sets the result with `move.w d1,ccr` just before its `rts`.
   - **Cause (confirmed):** `raw_reg_to_flags_FLAGGEN` (`compiler/codegen_x86.cpp`), the LAHF path used on every x86-64 host with `lahf_lm`, does `xchg al,ah` on the register that holds the cached FLAGTMP, and leaves it swapped. The register allocator still thinks the register holds FLAGTMP. So when one block reloads the flags from memory twice (a compiled flag reader, then an instruction that clobbers the host flags, then another reader), the second reload swaps the bytes back the wrong way and reads N, Z and C from the wrong byte. Odd reloads are right, even ones wrong. Blocks run in the interpreter a few times before they are compiled, which is why the start-up self-check passed.
   - Runtime check: `claude/cputest/cputest5.s` sets the flags with MOVE to CCR and calls `seq d1; smi d2; scs d3; rts` 1000 times per value. JIT off: `bad 0`. JIT on: with N set, the compiled SMI gives 0 on 989 of 1000 calls (`bad 4`); SEQ and SCS are right.
   - Proposed fix (not applied, needs the user's approval): swap the bytes back with a second `xchg al,ah` after the `sahf` (XCHG leaves the flags alone). Then rerun `cputest5` and SANE paranoia with the JIT on.
   - Seen while reading, not confirmed at runtime: `raw_flags_set_zero_FLAGREG` (ADDX/SUBX/NEGX when Z is needed) rebuilds Z with `and`/`xor`/`or`, which clear OF, and SAHF does not restore it, so V would read 0 afterwards. `raw_flags_init_FLAGGEN` assigns `FLAG_NREG1_FLAGGEN` twice instead of `FLAG_NREG3_FLAGGEN` (harmless today, the values match). `merge_blacklist` does not step past a `,`.
   - Side finding: in the two runs that kept 8000-ffff out of the JIT, the guest broke after paranoia quit, with repeated "Illegal instruction: 00e0 at 03fcfdca" in the log. Once the emulator segfaulted; once the guest froze with the Finder menu bar up and the emulator at 100% CPU. Not yet investigated (the A-line and F-line ranges are in 8000-ffff).
2. **The 68881 build reports defects on both emulators.** The reviewer's `-mc68881 -elems881` build reports 64-bit precision, guard-digit "SERIOUS DEFECT"s, `X*Y != Y*X`, and hangs at the `X^((X+1)/(X-1))` pow test, on both emulators (JIT off); only the sign of `0^0` differs. This conflicts with our Retro68 paranoia (1 flaw, no hang). Differences to check: `-elems881` uses the FPU's transcendental instructions (`FETOX`, `FLOGN`, ...) where our build uses Newlib software functions, and the reviewer's shim declares MPW's extended-returning math functions as `double`. Find out whether the defects come from the emulator or from the build, comparing with fs-uae (the source of truth) rather than real hardware. Also find out which sign of `0^0` is right.
3. **Bridged taps on hosts running Docker.** Docker sets the iptables FORWARD policy to DROP and loads `br_netfilter`, so bridged frames are filtered and the Mac gets nothing. The reviewer needed an accept rule in the `DOCKER-USER` chain. `docs/bridging.md` does not mention this; verify it, then add the rule (user's approval for the doc change).

Earlier (2026-12-04): the code survey is finished, and every removal it found is done (see `completed.md`, from "Old semaphore fallback removed" to "Unread `config.h` lines removed").

Kept after checking (2026-12-04): the `loff_t` and `caddr_t` checks. Both types are used widely (disk, CD, `vm_alloc.cpp`), and `sysdeps.h` supplies them when the C library hides them (glibc outside its default feature mode, musl outside `_GNU_SOURCE`). The ADDRESSING `fastest` fallback order in `src/Unix/CMakeLists.txt` is live: it picks banks when SIGSEGV recovery fails. The remaining CMake checks are live: `linux/if.h` and `linux/if_tun.h` (TUN/TAP), `openpty` (libc or libutil), `libm`, and the mmap and SIGSEGV probes.

Debug aids that are off but deliberate (FLIGHT_RECORDER, COUNT_INSTRS, PROFILE_COMPILE_TIME, PROFILE_UNTRANSLATED_INSNS, the MONITOR packet dumps in ether/serial) are not removal candidates unless the user asks.

## Observed, not investigated

- **JIT speed.** In the review's 20 MPW SC compiles, the interpreter is equal (12.6 s against 11.7–13.5 s), but with the JIT on Basilisk II is about 12% faster (2.7–3.0 s against 3.3 s). Not measured here.
- **A bridge on a spare card.** The reviewer bridged the tap onto a second, unused card, with no address on the host side, so the host's own connection is untouched. `docs/bridging.md` only covers moving the host's single wired card into the bridge. Could be offered as an alternative, if the user wants it.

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

## Environment

- No Docker; the user asked for that.
- Compiler: GCC 16.2.0 in `/opt/gcc-16.2.0` is the reference. If it is missing, build it (see Building GCC 16.2.0). The host's `g++-14` (GCC 14.2.0) also builds. The default `g++` is GCC 13.3.0. No `-std` flag is set, so the compiler default applies.
- SDL3 3.4.20 is at `/opt/sdl3`, built from the GitHub release tarball (it needed `libxtst-dev` and the X11, Wayland, ALSA and PipeWire dev packages). Every CMake configure needs `PKG_CONFIG_PATH=/opt/sdl3/lib/pkgconfig`. Without it, configure fails with `Package 'sdl3', required by 'virtual:world', not found`. The binary's RUNPATH is `/opt/sdl3/lib`.
- Release build: `PKG_CONFIG_PATH=/opt/sdl3/lib/pkgconfig CC=/opt/gcc-16.2.0/bin/gcc CXX=/opt/gcc-16.2.0/bin/g++ ./build_release`. The output is `build/release/basilisk68k`. `build_release` and `build_debug` set neither `PKG_CONFIG_PATH` nor a compiler, so pass both. Expect 0 errors and 0 warnings.
- fs-uae reference: `git clone --filter=blob:none https://github.com/nerdistmonk/fs-uae /tmp/fsuae`. Its generated CPU handlers are committed (`cpuemu_0.cpp` and up, named `op_XXXX_N_ff`).
- Warning builds: besides the release, every code change must give 0 warnings in four builds, configured with the manual-build command below into `/tmp/wb-1` (`-DCMAKE_BUILD_TYPE=Release -DENABLE_JIT_COMPILER=OFF`), `/tmp/wb-2` (`-DCMAKE_BUILD_TYPE=Release -DENABLE_STANDALONE_GUI=ON -DWITH_BINCUE=ON`), `/tmp/wb-3` (no build type, `-DCMAKE_C_FLAGS="-g -O2" -DCMAKE_CXX_FLAGS="-g -O2"`, with the same options as wb-2) and `/tmp/wb-4` (`-DCMAKE_BUILD_TYPE=Release -DADDRESSING=banks`; configure prints a CMake warning that the JIT is disabled, which is expected and not counted). Count with `cmake --build /tmp/wb-N -j2 2>&1 | grep -ci warning`. The generated CPU code is in `/tmp/wb-1/cpuemu.cpp` and the JIT's in `/tmp/wb-2/compemu.cpp`.
- Manual build (for options such as `-DENABLE_STANDALONE_GUI=ON` or `-DWITH_BINCUE=ON`): `PKG_CONFIG_PATH=/opt/sdl3/lib/pkgconfig cmake -S src/Unix -B build/<name> -DCMAKE_C_COMPILER=/opt/gcc-16.2.0/bin/gcc -DCMAKE_CXX_COMPILER=/opt/gcc-16.2.0/bin/g++ && cmake --build build/<name> -j$(nproc)`.
- A normal build runs against the system libstdc++: it needs `GLIBCXX_3.4.31`, and the system library has up to 3.4.33. Sanitizer builds need GCC 16's `libasan` and `libubsan`, so run them with `LD_LIBRARY_PATH=/opt/gcc-16.2.0/lib64`.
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
- Guest test apps for CPU and FPU fixes are in `claude/cputest/`. Each is a small 68k app that runs from Startup Items, stores its results in its A5 world, and waits; the host reads them from `/proc/<pid>/mem` and tells it to continue. `cputest` checks the fs-uae CPU fixes (50 checks), `cputest2` the second comparison's fixes (16 on the 68030, 17 on the 68040), `cputest3` the third's, including odd jump targets (64 and 67), `cputest4` odd exception vectors (18 and 16), `fputest2` packed decimal (78) and `fputest3` signed zero, infinity and .X padding (38, looped so the JIT compiles them), `fputest4` FPU flags and conversions (97), `fputest5` FPU rounding precision and mode (62) and `fputest6` FPU condition codes and exception flags (29). Needs `binutils-m68k-linux-gnu`, `hfsutils`, `xdotool`, ImageMagick and `bc`, plus `system7-fresh.img` and the ROMs above.
  - `claude/cputest/build.sh [out]` assembles the apps into MacBinary files (default `/tmp/cputest`), using `mkapp.py`.
  - `[ROM=Q650.ROM MODEL=14 CPU=4 JIT=true] claude/cputest/run.sh <emulator> <label> /tmp/cputest/fputest3.bin claude/cputest/fputest3.py` copies the emulator to `/home/macemutest/b68k/cputest-bin`, boots a copy of the image on its own Xvfb `:99` (do not start one first), prints the results (`bad 0` is a pass), and shuts the Mac down with `mac_shutdown.sh` (Special > Shut Down by mouse). The default is the IIci with the JIT off. Logs, results and a screenshot go to `$OUT` (default `/tmp/cputest`).
  - Baseline: every app gives `bad 0` on the IIci and the Quadra 650 with the JIT off and on, except: `fputest5` with the JIT off, 1 bad on the IIci and 2 on the Quadra 650 (check 37, and 61 on the 68040: the 2^-140 storage form, kept by the user's choice); and with the JIT on, `fputest4`, `5` and `6` give 30, 26 and 3 bad on the IIci and 30, 27 and 3 on the Quadra 650, all known (see `unimplemented.md`). `fputest5` and `fputest6` skip their 68040 checks on the IIci. The banks build (no JIT) gives the same results as the direct build with the JIT off (2026-12-04). Run the apps one at a time, never two at once: they share Xvfb `:99` and the disk image copy; the sandbox has 2 cores.
  - Clipboard: `[ROM=… MODEL=… CPU=… JIT=…] claude/cputest/cliprun.sh <emulator> <label> x11|wayland` puts known text on the Linux clipboard (`xclip` or `wl-copy`, from apt `xclip wl-clipboard`), boots `cliptest` and checks that the Mac reads it (GetScrap) and that the Mac's PutScrap reaches Linux. Expected: two `bad 0` lines. `wayland` starts its own headless sway and clicks with `vptr.c`, a small `zwlr_virtual_pointer_v1` client built from `wlr-virtual-pointer-unstable-v1.xml` (needs `libwayland-dev` and `wayland-scanner`). On Wayland, SDL3 sets the clipboard only after an input event, so the runner clicks the Mac desktop first.
  - Paranoia (Kahan's floating-point test, `claude/cputest/paranoia/`, `paranoia.c` unchanged): `sh claude/cputest/paranoia/build.sh` builds `paranoia.bin` and `paranoiadouble.bin` in `/tmp/cputest` with Retro68's Docker image (`docker pull ghcr.io/autc04/retro68`, 5.6 GB; start `dockerd` first). They are console apps; `main.c` keeps a copy of the report in memory, and the wrapper's `sqrt` uses FSQRT, since Newlib's is software. Run with `run.sh <emulator> <label> /tmp/cputest/paranoia.bin claude/cputest/paranoia/paranoia.py`. Expected (2026-12-04, IIci and Quadra 650, JIT off and on, all the same): `paranoia` (FPCR extended, the default) "flaws 1", the known result of double rounding with 11 extra bits; `paranoiadouble` (FPCR double) "flaws 0", "Rounding appears to conform to the proposed IEEE standard P754" and "Excellent". QEMU's 68030 says "except for possibly Double Rounding during Gradual Underflow" for `paranoiadouble`; fs-uae's SoftFloat agrees with us (one rounding into the double denormal range). kanjitalk755's Basilisk II (`21d64dd`, built with its defaults: IEEE FPU core, JIT, SDL3) gives "serious defects 1, flaws 2" for both apps on both machines, JIT off and on: it ignores the FPCR double precision, its FCMP subtracts, so equal infinities compare unordered (the serious defect and a flaw), and 0/0 gives the x86's negative NaN.
  - SANE paranoia (no Docker): `sh claude/cputest/paranoia/build-sane.sh` builds `/tmp/cputest/paranoiasane.bin` with Ubuntu's `gcc-m68k-linux-gnu` and `binutils-m68k-linux-gnu` (apt) and a small runtime in `paranoia/sane/` (headers, `crt0.s`, `link.ld`, `sanert.c`). Every floating-point operation, compare and conversion goes through `_FP68K`, and `log`/`pow` through `_Elems68K`; the app has no FPU instructions. The code is linked at 0 and `crt0.s` relocates it at start-up from a table appended to the image. `printf` formats numbers with SANE's binary-to-decimal. The report starts with a self-check of the SANE calls. Run with `WAIT=150 ABORT=1 run.sh <emulator> <label> /tmp/cputest/paranoiasane.bin claude/cputest/paranoia/paranoia.py`: `WAIT` is the number of 2 s polls, and `ABORT=1` asks a stalled app to stop (the next SANE call or `printf` returns to `main`) so the Mac can still be shut down from the menu. Expected: see open item 1. `mac_shutdown.sh` needs `bc`.
  - To add checks, copy an app and its reader: the app fills result slots, and the reader's `chk` lines compare them with the expected values. Keep the tag unique, since the reader finds the results by searching guest memory for it.
- Host tools are in `claude/tools/`:
  - `fpu-oracle/build.sh [fs-uae dir] [out]` builds host programs that print expected FPU results from fs-uae's SoftFloat and FPSR rules. The defaults are `/tmp/fsuae` (a clone of `nerdistmonk/fs-uae`) and `/tmp/fpu-oracle`; `CXX` overrides `/opt/gcc-16.2.0/bin/g++`. `oracle` covers `fputest4`, `oracle5` `fputest5`, and `oracle6` and `oracle7` the two halves of `fputest6`. `dh <seed> <count>` checks our packed decimal (`decimal.cpp`) against fs-uae on random values: `bad_in 0` is a pass, and about 0.35% `bad_out` is the approved ILOG departure. `rtest` checks the interpreter's rounding helper design (`0 differ` is a pass).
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
