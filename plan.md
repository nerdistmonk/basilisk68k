# basilisk68k plan

BasiliskII (68k) is the only emulator in this repo. It is Linux-only, built with GCC, and uses SDL3 and GTK3. SheepShaver, SDL1/SDL2 and GTK2 code are removed. The previous version of this file is in git at `17522d52`.

## Status

- `master` is at `ad53edfc`. One uncommitted change, the autoconf modernization (open decision 4), is waiting for the user's commit instruction. Recent work, newest first: `005c681f` (word accessors read through `memcpy`), `03212c2a` (accessor speed record), `8f70cedb` (guest ISN limit recorded), `5b27b6bf` (disabled FINIT block removed), `eff5ceb7` (`datarootdir` declared), `4bf49d92` (`HAVE_PTHREADS` guards, librt probes and GLib alias renames), `825ae24b` (standalone link and CRITICAL fixes), `cd1f310c` (no-pthread fallback removed). Details are in the Verification log.
- Earlier cleanup: `0e28a4bb` (PowerPC, i386, dead JIT and spcflags code, the `--with-sdl3` no-op and SDL version guards) and `04595a5a` (dead SPARC, MSVC and `POWERPC_ROM` code, disabled `&& 0` / `#if 0` blocks, the non-Linux prefs arm, always-true `USE_SDL_AUDIO` guards, the About label fix, `--help` fixes, the man page date and the README link). The user ran `0e28a4bb` and reports it works (see User report). The GCC 16 build fix is `074c1f03`.
- Build state, uncommitted on top of `ad53edfc`: `autogen.sh` reports 0 autoconf warnings (it was 31, open decision 4). A clean in-tree rebuild with `--without-gtk` gives 0 warnings and 0 errors. At `005c681f` the host clean rebuild and the `gcc:16.2.0` container build were both 0 warnings and 0 errors. The container build has not been rerun for the autoconf change.
- Recent commits: `44acc71b` and `7d03e48f` (docs), `074c1f03` (GCC 16 build fix), `604d10c1` and `c06869d8` (OSS/ESD removal), `868ca3fc` (missing-ROM handling), `2975ad6d` (ROM lookup decision), `934a2c4c` (ROM lookup falls back to the executable's directory), `e3699cea` (36 build warnings fixed).
- Done: step 1 (`25aca163`), step 5 (GTK3 parity, accepted by the user), and step 7 (`7f5b16f5`, which went ahead before steps 5 and 6, at the user's direction).
- In progress: step 6, the SDL3 backend. System 7 boots under Xvfb with audio off.
- Not started: steps 3, 8 and 9. Step 3 scope is set to full parity.
- Dropped: step 2, the SheepShaver merge (cancelled by the user). Moot: step 4.

## Resume

1. `cd /root/basilisk68k && git status && git log --oneline -15`.
2. Read Working rules and Open decisions.
3. Ask the open decisions one at a time, with `ask_user`. Do not start Step 3 or any behaviour change before an answer.
4. To build and run, follow Environment.

`plan.md` is the durable record. Session checkpoints are not in the repo and may not exist in a new session.

## Open decisions

Items 1 to 4 are decided. Item 4 is implemented but not committed. Ask one at a time, recommended option first.

1. **Step 3 (CMake) scope**, decided: full parity (SDL3, GTK3 UI, bincue and the generator chain). The step text was written before the merge, so re-check it against this scope when starting.
2. **Small fixes**, five made (`04595a5a`), none open:
   - `--help` labels `--break` as `OFFSET`, not `ADDRESS` (`src/Unix/main_unix.cpp:295`). The value is a ROM offset (`src/rom_patches.cpp:46`). Fixed, by the user's choice (`04595a5a`). The man page already said `offset`.
   - `--help` `[default=...]` now shows the built-in default, not the value from the prefs file. Fixed, by the user's choice (`04595a5a`). `usage()` resets the prefs list and loads only the defaults (`src/Unix/main_unix.cpp:298-301`).
   - The man page date was "January, 2002". Changed to "November, 2026", by the user's choice (`04595a5a`). It is the `.TH` line in `src/Unix/BasiliskII.1:1`.
   - Root `README.md` linked Raspberry Pi users to `vaccinemedia/macemu`. Removed, by the user's choice (`04595a5a`). The repo exists, but it is a fork of upstream that still includes SheepShaver.
   - About text: fixed, in `04595a5a`. `ABOUT_VIDEO` and `ABOUT_AUDIO` in `src/Unix/prefs_editor_gtk3.cpp:105-106` were swapped, so the dialog read "Built with SDL 3 audio and video". By the user's choice it now reads "Built with SDL 3 video and audio".
3. **Dead code left after the removal**, decided by the user:
   - Disabled `&& 0` and `#if 0` blocks at `src/uae_cpu/compiler/compemu_support.cpp:80` and `:5611`, and `src/Unix/sysdeps.h:215`. Removed, by the user's choice (`04595a5a`).
   - The non-Linux `#else` at `src/Unix/prefs_unix.cpp:237`. Removed, by the user's choice (`04595a5a`). See Other removals.
   - i386 (32-bit x86) code paths. Removed, by the user's choice (`0e28a4bb`). See Other removals.
   - `USE_NEW_RTASM` old-generator arms. Removed, by the user's choice (`0e28a4bb`). See Other removals.
   - The disabled `#if defined(NATMEM_OFFSET) && 0` block in `src/uae_cpu/compiler/codegen_x86.cpp` used the i386 `struct sigcontext` fields. Removed, by the user's choice (`0e28a4bb`). See Other removals.
   - The `__m68k__` host guard in `src/Unix/sysdeps.h:185`. Removed, by the user's choice (`0e28a4bb`). The host is never m68k, so the term was redundant. See Other removals.
   - The `ENABLE_EXCLUSIVE_SPCFLAGS` mutex arm in `src/uae_cpu/spcflags.h`. Removed, by the user's choice (`0e28a4bb`). The macro is never defined, so the arm never compiled. See Other removals.
   - Windows (`_WIN32`) arms in the vendored `src/libslirp/` are left as vendored, by the user's choice. Vendored `src/Unix/m4/gettext.m4` and `src/Unix/config.guess` are upstream tooling, and are left alone.
   - Always-true `#ifdef USE_SDL_AUDIO` guards. Removed, by the user's choice (`04595a5a`). See Other removals.
   - The `--with-sdl1` and `--with-gtk=2` error guards in `configure.ac`. Kept, by the user's choice. Each exits with an error for a removed option.
- No-pthread fallback. Removed, by the user's choice (`cd1f310c`, `4bf49d92`). `configure.ac` fails without pthreads, and `src/dummy/{serial,ether,audio}_dummy.cpp` are deleted. The `HAVE_PTHREADS` guards in code are removed. The `timer_create` timer path (and its `STR_TIMER_*` strings) is removed. The dead `timer_create` and librt `shm_open`/`timer_create` configure probes are removed, so `-lrt` is no longer linked. `clock_gettime` and `clock_nanosleep` probes are kept, since they are used.
4. **Autoconf obsolete macros**, decided by the user: modernize the macros in `configure.ac`. Implemented, not committed.
   - The 31 warnings came from 9 macros: `AC_LANG_CPLUSPLUS` (11), `AC_TRY_RUN` (9), `AC_TRY_COMPILE` (5), and one each of `AC_CONFIG_HEADER`, `AC_PROG_CC_C99`, `AC_HEADER_STDC`, `AC_TYPE_SIGNAL`, `AC_HEADER_TIME` and `AC_LANG_C`. They were not compiler warnings.
   - Replaced: `AC_CONFIG_HEADER` with `AC_CONFIG_HEADERS`, `AC_TRY_COMPILE` with `AC_COMPILE_IFELSE`, `AC_TRY_RUN` with `AC_RUN_IFELSE` (the cross-compile actions are kept), and `AC_LANG_SAVE`/`AC_LANG_CPLUSPLUS`/`AC_LANG_RESTORE` with `AC_LANG_PUSH`/`AC_LANG_POP`.
   - Removed: `AC_PROG_CC_C99` and `AC_HEADER_STDC`, which had no effect here. `AC_TYPE_SIGNAL` and `AC_HEADER_TIME` are removed, so `RETSIGTYPE` and `TIME_WITH_SYS_TIME` are no longer defined. `src/CrossPlatform/sigsegv.cpp:49-50` already falls back to `void`. `src/Unix/sysdeps.h` now includes `<sys/time.h>` when `HAVE_SYS_TIME_H` is set, then `<time.h>`. On Linux this is the same set of headers as before.
   - Verified: `autogen.sh` gives 0 warnings. The configure cache matches the baseline except the removed `ac_cv_type_signal`. The Makefile `DEFS` and `CPUSRCS` match, so JIT stays enabled.
   - Follow-up, not done: `BII_CROSS_SOCKLEN_T` (`src/Unix/configure.ac:80-83`) is still declared with `AC_ARG_VAR`, but nothing reads it. It was already a no-op, because the old code passed it as a fifth argument that `AC_TRY_COMPILE` ignores. Removing it would change `./configure --help`.

Open verification, no decision needed:
- `--enable-vosf` (video on SEGV signals, SDL3 backend only, off by default) builds but was not run. Decision: keep as an opt-in, unverified option.
- slirp: the user reports guest internet access works on `0e28a4bb` (see User report), so guest DHCP and TCP are verified by the user.
- Accessor speed after `9f4f4f88` is measured, with no regression. A microbenchmark (GCC 13.3, `-O2 -fwrapv`) shows 0 mismatches over 2M random put/get cases, including misaligned offsets. The old and new loops have the same 25 instructions. The timing gap in the first run came from measurement order, and it disappeared when the order was swapped (about 1.93–1.97 ns/iter for both). No whole-emulator timing was taken. The user closed this item (`03212c2a`).
- Word accessors (`005c681f`): `do_get_mem_word` and `do_get_mem_word_unswapped` now read through `memcpy`. Checked: 4M equivalence cases with 0 mismatches, objdump of the standalone copies unchanged, host clean rebuild 0 warnings and 0 errors, `gcc:16.2.0` container build 0 warnings and 0 errors, and a headless `--nogui` run with no ROM exits 1. No runtime boot check was run for this commit, and the user has not verified it.
- Open question, not checked: whether an odd guest PC can reach `GET_OPCODE` (`src/uae_cpu/newcpu.h:113`), which calls `do_get_mem_word_unswapped`.


Recorded limits, left as they are by user choice (details in `unimplemented.md`, emulator and GDB sections):
- Guest TCP ISNs are predictable. libslirp uses a counter (`src/libslirp/src/tcp_subr.c:50`, marked `/* wrong */`), not an RNG, and the shim has no RNG. Left as vendored, by the user's choice. Recorded in `8f70cedb`.
- Sony and Disk warnings `SonyStatus(43)`, `SonyControl(100)` and `DiskControl(100)`. The codes are unknown (`src/sony.cpp:471-472,537-538`, `src/disk.cpp:434-435`).
- gdb: Z2–Z4 watchpoints are not implemented. STOP blocks until an interrupt. The window is not pumped while halted. The SIGSEGV path calls `gdb_stub_shutdown` from a signal handler (accepted risk; a lock-window self-deadlock is not ruled out).

Repo:
- After the flatten (`f53a9e6a`), merges from `upstream` conflict on every moved file. No merge plan exists.

## Steps

Phase 1 is steps 1–7, Phase 2 is step 8, Phase 3 is step 9.

| # | Step | Status | Commit or note |
|---|---|---|---|
| 1 | Drop non-Linux platforms | Done | `25aca163` |
| 2 | Merge SheepShaver into BasiliskII | Dropped | See Step 2 notes below |
| 3 | Port BasiliskII to CMake, GCC only | Not started; scope set to full parity | Autotools is removed once CMake reaches parity (user decision). Generator chains become custom commands: `build68k` → `cpudefs.cpp`, `gencpu` → `cpuemu.cpp`, `gencomp` → `compemu.cpp`. No CMake files exist yet. |
| 4 | Direct addressing as the SheepShaver default | Moot | `85901388` touched only SheepShaver, which `7f5b16f5` removed |
| 5 | GTK3 config parity with GTK2 | Done, parity accepted by the user | No parity tests exist. The SCSI tab is merged into Ports, by the user's choice. See the User report in the Verification log. |
| 6 | Finish the SDL3 backend | In progress | `9e0d344a` removed SDL1, X11, fbdev and `--disable-sdl-video`. See Verification log. |
| 7 | Remove GTK2 and SDL2 code | Done | `7f5b16f5`, at the user's direction |
| 8 | Port the config GUI from GTK3 to SDL3 | Not started | Chosen over Qt6. Start after the step 5 parity tests exist. |
| 9 | AU/X MMU support | Not started | Depends only on Phase 1 |

### Step 2 notes

The user cancelled the SheepShaver merge. Old design notes are in `git show f4f9b083:plan.md`. The uncommitted PPC work is archived in the session folder (`files/step2-archive/`), not in the repo.

Kept from step 2, in `909e4c44`:
- Interrupt flags use GCC `__atomic` builtins instead of the `intflag_lock` mutex. `TakeInterruptFlag` is one atomic fetch-and. `intlev()` and `SPCFLAGS_TEST` use atomic loads.
- `tick_inhibit` is an atomic bool.

Earlier notes report ThreadSanitizer runs with no races on these, and a 68040 config with sound on (PipeWire). Those runs were not repeated.

## Decisions made

These are the user's decisions. Do not reverse them without asking.

- **Platform.** Linux only. Removed: MacOSX, Windows, BeOS, AmigaOS and BSD directories, branches, keycode sections and build logic. A non-Linux configure host gets `AC_MSG_ERROR`. Done in `25aca163`.
- **Also removed.** SPARC, ia64, alpha, mips, s390 and hppa code; native-68k everywhere; `HAVE_IPA`; `tests/`; macOS JIT variants; `powerrom_cpu/`; `freebsd-i386.ld`; `cxmon/`; `DerivedData/` and the Xcode block; the sheep_net driver (`src/Unix/Linux/NetDriver/`).
- **Kept.** The sparsebundle code, with the macOS locking stripped. `build/` in `.gitignore`. The Timothy J. Wood credit at `sigsegv.cpp:7`. The copyright headers at `prefs_unix.cpp:4` and `prefs_editor_gtk3.cpp:3`.
- **README.** Acknowledgements restored, alphabetical from Bassotto to Sliczniak. The Windows-contact paragraph stays removed. The file stays UTF-8. Its baseline was ISO-8859-1.
- **Video.** SDL3 is the only backend. `--with-sdl1` exits with an error.
- **Audio.** SDL3 is the only audio backend. `--enable-sdl-audio` and `--with-esd` are removed, along with `src/Unix/audio_oss_esd.cpp` and `src/Unix/m4/esd.m4`. The `dsp` and `mixer` prefs are removed. An old prefs file with these keys prints `WARNING: Unknown preferences keyword`. The dummy audio, serial and ethernet stubs are removed. Builds without pthreads are refused at configure time. The About macros in `prefs_editor_gtk3.cpp` assume SDL audio, so the `no audio` branch is removed. Committed in `c06869d8` and `604d10c1`.
- **Ethernet.** The `ether` dropdown lists `tap*` names, plus `slirp` when built with it. An unknown device prints a warning, not a dialog. sheep_net was removed rather than also listing `tun` and `vde`.
- **Hotkeys.** The Ctrl-Tab suspend hotkey is removed. Ctrl-Tab now sends Tab (0x30) to the guest. The suspend and resume stubs are gone. Under SDL, `frameskip 0` behaves like 1.
- **Video depth.** `VIDEO_DRV_DEPTH` uses only `SDL_GetPixelFormatDetails`. The `SDL_VERSION_ATLEAST` SDL1/SDL2 branch in `video_vosf.h` is removed.
- **Phase 2.** The config GUI targets SDL3, not Qt6.
- **Layout.** `BasiliskII/` was flattened into the root (`f53a9e6a`). The local directory is `basilisk68k`.
- **ROM lookup.** With no `rom` line, the ROM is read from the launch directory, then from the executable's directory (`open_default_rom()`, `src/Unix/prefs_unix.cpp:254`). An explicit `rom` path never falls back. The GUI Start check uses the same lookup (`cb_start`, `src/Unix/prefs_editor_gtk3.cpp:410`). Done in `934a2c4c`. The function moved to `prefs_unix.cpp` in `825ae24b`, see Verification log.
- **Missing ROM.** Two paths. In GUI mode, a missing `rom` file never reaches `ErrorAlert`: `PrefsEditor()` runs first (`src/Unix/main_unix.cpp:315`), shows the info bar "You must select a valid ROM file first.", and waits. A bad-size ROM reaches `ErrorAlert` (`src/Unix/main_unix.cpp:583`), which shows a modal dialog. When headless (`--nogui`), it prints the error and exits 1. Earlier decision (`868ca3fc`): keep the modal in GUI mode, print when headless. Decided: the message names the file. With a `rom` line it prints the configured path (`ERROR: Cannot open ROM file: /path/to/rom`). With no `rom` line it prints the default name (`ERROR: Cannot open ROM file: ROM`). It does not list the searched directories. The message is built at `src/Unix/main_unix.cpp:575` from `STR_NO_ROM_FILE_ERR` (`src/user_strings.cpp:67`).
- **Unrecognized option exit status.** Decided by the user: an unrecognized option exits 1 (it was 0). `usage()` takes a status argument. `--help` still exits 0 (`usage(argv[0], 0)` at `src/Unix/main_unix.cpp:357`). Verified on the GTK3 build: `--bogus` prints `Unrecognized option '--bogus'` and exits 1; `--help` exits 0. g++-14 and GCC 16.2.0 builds have 0 warnings.
- **`--nogui` parsing.** Decided by the user: fix the parsing. A bare `--nogui` is headless wherever it appears. An optional `true` or `false` right after it is consumed. Any other next argument is left for the option parser (`src/Unix/main_unix.cpp:382-397`). Verified on the GTK3 build under Xvfb as `macemutest`: `--nogui --config F`, `--nogui true --config F` and `--config F --nogui` all print the ROM path error and exit 1. `--nogui --bogus` prints `Unrecognized option '--bogus'` and exits 1. g++-14 and the GCC 16.2.0 container build both have 0 warnings.
- **PowerPC host.** Removed, by the user's choice ("why are we keeping powerpc for? this is a linux x64 only emulator"). The PowerPC code in `src/CrossPlatform/sigsegv.cpp`, `src/Unix/sysdeps.h`, `src/uae_cpu/compiler/compemu_support.cpp` and `configure.ac`, and `src/Unix/ldscripts/linux-ppc.ld`, is gone. Committed in `0e28a4bb`. See Other removals.
- **Dead old-system code.** Removed, by the user's choice: the SPARC asm in `src/uae_cpu/m68k.h` and `gencpu.c`, `MSVC_INTRINSICS`, the `POWERPC_ROM` guards, `src/Unix/Linux/runtool.c` and `src/Unix/ldscripts/linux-x86_64.ld`. In `04595a5a`. See Other removals.
- **Disabled code blocks.** Removed, by the user's choice: the `RECORD_REGISTER_USAGE` profiler and its helpers in `compemu_support.cpp` (enabled only under `&& 0`), the disabled `sbrk` branch of `do_alloc_code` with `CODE_ALLOC_*`, and the `#if 0` x86 `testandset` in `sysdeps.h`, and the non-Linux `#else` arm of `src/Unix/prefs_unix.cpp`, which duplicated the Linux arm. In `04595a5a`. See Other removals.
- **Always-true SDL audio guards.** Removed, by the user's choice: the `#ifdef USE_SDL_AUDIO` guards in `bincue.cpp`, `bincue.h`, `emul_op.cpp` and `main_unix.cpp`, and the `USE_SDL_AUDIO || USE_SDL_VIDEO` guard on the `my_sdl.h` include in `prefs_editor_gtk3.cpp`. `configure.ac` always defines both macros, so the guarded code always compiled. In `04595a5a`. See Other removals.
- **About text.** `ABOUT_VIDEO` and `ABOUT_AUDIO` were swapped in `src/Unix/prefs_editor_gtk3.cpp`. The user chose to fix the labels, so the About dialog reads "Built with SDL 3 video and audio". In `04595a5a`.
- **i386 host code.** Removed, by the user's choice. The i386 assembler and codegen, the i386 arms in the JIT, fpu, `sigsegv`, `sysdeps.h` and `vm_alloc.cpp`, and the i386 logic in `configure.ac` and `config.h.in` are gone. The emulator is x86_64 only, so this code was never compiled. Committed in `0e28a4bb`. See Other removals.
- **32-bit JIT pointer.** The 64-bit JIT conversion was never done, by the user's choice. The JIT keeps its 32-bit assumption, and it is now checked. `alloc_code()` already asserts that code buffers are below 4 GB (`src/uae_cpu/compiler/compemu_support.cpp:5554`). The new assert at `:5076` checks that the PC pointer passed to `set_const(PC_P, ...)` (`:5077`) fits in 32 bits. A search of `src/` found no other host pointer cast to 32 bits (the one `(int)(intptr_t)` in `src/Unix/gdb_stub.cpp:563` is a file descriptor). Verified under gdb with JIT on: the assert line runs and passes (`0x40800186`). Committed in `0e28a4bb`.
- **Step 3 scope.** Full parity: the CMake build covers SDL3, the GTK3 UI, bincue and the generator chain, before Autotools is removed. The user chose this over a default-build-only port.
- **`--help` defaults.** `[default=...]` shows the built-in value, not the prefs file's value, by the user's choice. `usage()` resets the prefs list and loads only the defaults. It runs both before and after `PrefsInit`, so the reset covers both call sites. In `04595a5a`.
- **Man page date and README link.** The man page date is now "November, 2026" (the sandbox date), not "January, 2002". The README's Raspberry Pi link to `vaccinemedia/macemu` is removed. Both by the user's choice, in `04595a5a`.
- **configure.ac error guards.** Kept, by the user's choice. `--with-sdl1` and `--with-gtk=2` still exit with an error, so an old script gets a clear message.
- **`--with-sdl3` flag.** Removed, by the user's choice, in `0e28a4bb`. It was a no-op, since `WANT_SDL_VERSION_MAJOR=3` was hard-coded. The `AC_ARG_WITH` line, the hard-coded assignment and the `SDL major-version` summary line are gone from `src/Unix/configure.ac`. Autoconf does not reject unknown options: `./configure --with-sdl3` now prints `WARNING: unrecognized options: --with-sdl3` and continues. Verified: `autogen.sh` regenerates `configure`, reconfigure without the flag reports `sdl3 >= 3.0... yes` and `SDL support ... : video audio`, and `make clean && make -j8` exits 0 with 0 warnings.
- **`--enable-fpe=x86` (x87 FPU core).** Kept, by the user's choice. `fpu/fpu_x86.cpp` runs 68881/68040 FP ops on the host x87 FPU, for correct infinities, NaNs and flags. It is opt-in, and `auto` never selects it (`src/Unix/configure.ac:37`). Every x86-64 CPU has an x87, so it is valid on the only supported platform.

- **`HAVE_SIGCONTEXT_SUBTERFUGE` (pre-2.4 i386 sigcontext workaround).** Removed, by the user's choice, in `0e28a4bb`. It was undefined on this x86-64 host (`config.h`), so the path never ran. Removed: the i386 `struct sigcontext` arm and the duplicate `sigsegv_do_install_handler` in `src/CrossPlatform/sigsegv.cpp`; the probe, the `sigcontext` recovery branch and the `BII_CROSS_HAVE_SIGCONTEXT_SUBTERFUGE` cross-compile variable in `src/Unix/configure.ac`. Verified: `autogen.sh` regenerated `configure` and `config.h.in`, and the macro is gone from `config.h`. `make clean && make -j8` exits 0 with 0 warnings and 0 errors. Startup with `--nogui` and a missing ROM passes the handler install and prints `ERROR: Cannot open ROM file: /tmp/sc-test/missing.rom`, exit 1. The recovery mode is still `siginfo`.
- **Word accessors.** `do_get_mem_word` and `do_get_mem_word_unswapped` read through `memcpy` (`005c681f`, `src/Unix/sysdeps.h:253-257`), by the user's choice. Earlier UBSan misaligned-access findings were fixed in `9f4f4f88`.

## Working rules

These come from the user's instructions. Follow them in every session.

- Ask before any behaviour change. Use `ask_user`, one question per call, recommended option first.
- Do not delegate work to sub-agents. Do the work directly.
- Toolchain: GCC and CMake only. No Clang tooling (clang-format, clang-tidy).
- Platform: Linux only. Do not add macOS or Windows code paths.
- Do not add features the user did not request. State assumptions. If a design detail is unclear, ask. Avoid hardcoded control assignments in remapping features.
- Confirm each bug at runtime (ASan/UBSan or gdb) before changing code.
- Commit and push only on explicit instruction. Use `git -c user.name=nerdistmonk -c user.email=5949983+nerdistmonk@users.noreply.github.com`. Add the trailer `Co-authored-by: copilot-swe-agent[bot] <198982749+Copilot@users.noreply.github.com>`.
- Close background processes cleanly. Stop emulators by literal PID. Do not use `pkill`, `killall` or `kill $VAR`.
- Run BasiliskII as `macemutest`, not root.

## Environment

- Compiler: GCC 16.2.0 is the reference compiler for verification. Source: the Docker Hub official image `gcc:16.2.0` (`docker pull gcc:16.2.0`). The GNU tarball from mirrorservice.org was unreachable from the sandbox, so the image was used instead. The user's build reports GCC 16.2.1, which has not been tested. The host's `g++-14` (GCC 14.2.0) is used for the local build (`CXX=g++-14`, `-std=gnu++20`). The default `g++` is GCC 13.3.0.
- SDL3 3.4.20 is at `/opt/sdl3`. Every configure run needs `PKG_CONFIG_PATH=/opt/sdl3/lib/pkgconfig`. Without it, configure fails with `SDL 3.0 or newer is required`.
- Build: `cd src/Unix && NO_CONFIGURE=1 ./autogen.sh && CXX=g++-14 PKG_CONFIG_PATH=/opt/sdl3/lib/pkgconfig ./configure && make clean && make -k -j8`. Skip `autogen.sh` if `configure` exists. Add `--enable-standalone-gui` for the standalone GUI. Expect 0 errors, 0 warnings and 0 undefined references (`e3699cea`).
- GCC 16 check (container), on a scratch copy so build output stays out of the repo: `rm -rf /tmp/gcc16 && cp -a /root/basilisk68k/src /tmp/gcc16`, then `docker run --rm -v /tmp/gcc16:/src -v /opt/sdl3:/opt/sdl3 -w /src/Unix gcc:16.2.0 bash -c 'ln -sf "$(command -v g++)" /usr/local/bin/g++-14; make clean; make -k -j2'`. The symlink is needed because this tree was configured with `CXX=g++-14`. Start the Docker daemon first if `docker info` fails.
- `configure` and `Makefile` are gitignored and generated. Regenerate them with `autogen.sh`. After any `configure.ac` edit, regenerate and reconfigure before trusting a build. A stale `configure` kept linking `-lrt` until it was regenerated.
- Run as `macemutest`. The SCHED_FIFO tick thread fails as root, and `chrt -f` is refused even as root in this sandbox.
- Start Xvfb on `:99` before any run. A killed emulator makes the next boot print "may not have been shut down properly". That is expected.
- Boot with audio off:
  `runuser -u macemutest -- env DISPLAY=:99 HOME=/home/macemutest/bii-home XDG_RUNTIME_DIR=/tmp/runtime-macemutest /root/basilisk68k/src/Unix/BasiliskII --config <prefs>`
- The prefs file must be readable by `macemutest`, so put it in `/tmp`. The System 7 test prefs (recreate in `/tmp`): `rom /home/macemutest/roms/IICI.ROM`, `disk /home/macemutest/bii-hdd/system7-test.img`, `ramsize 67108864`, `cpu 4`, `fpu true`, `ignoresegv true`, `nogui true`, `nocdrom true`, `nosound true`.
- `--nogui` is headless on its own. An optional `true` or `false` after it is consumed (`src/Unix/main_unix.cpp:382-397`). Without `--nogui`, the GTK prefs window blocks a headless run.
- TUN/TAP needs `CAP_NET_ADMIN`. Create `/dev/net/tun` (char 10:200, mode 666), then run with `setpriv --reuid=1001 --regid=1001 --clear-groups --inh-caps +net_admin --ambient-caps +net_admin -- <command>`. Without the capability, a blocking "Cannot attach to Ethernet card" dialog appears.
- Screenshot: `import -window root -display :99 <file>`.
- ROMs are in `/home/macemutest/roms/`: `IICI.ROM`, `Q900.ROM`, `mac_oldworld_rom4mb.rom`, `newworld86.rom`. HDD images are in `/home/macemutest/bii-hdd/`.
- The sandbox has no ALSA device. With `nosound false`, the emulator fails with "No audio device found".
- Full GUI testing needs Xorg and Wayland (sway). PipeWire is the preferred sound system. Only Xvfb has been used so far.
- Sandbox results are not the user's results. The user tests on another machine, with their own build.

## Verification log

"Runtime" means run under Xvfb as `macemutest`. "Build" means compile-only.

### User report (user's machine, not the sandbox)
- The user built basilisk68k with no issues (GCC 16.2.1 per the earlier log) and reports sound working with SDL3 audio. Not reproduced in the sandbox.
- The user ran the latest build (`0e28a4bb`) on their machine. It boots, sound works, guest internet works, and Bryce 3D renders graphics repeatedly with no sign of instability. Bryce is the user's chosen 68040 stress test, so this is their JIT boot check. The sandbox has ROMs now (see Environment). Its one 45 s JIT boot run is recorded under Other removals (i386).
- Keyboard in the SDL3 build, on the user's machine: "fully functional" (user report).
- GTK3 parity (Step 5), accepted by the user. A key diff against `d1ded420:BasiliskII/src/Unix/prefs_editor_gtk.cpp` shows only `dsp`, `mixer` (audio, `c06869d8`) and `fbdevicefile` (fbdev, `9e0d344a`) missing, both removed on purpose. The GTK2 editor had seven panes and the GTK3 UI (`src/Unix/ui/prefs-editor.ui`) has six. The SCSI IDs (`scsi0`–`scsi6`) moved from their own tab into the Ports pane, under a "SCSI Ports" frame. The user chose to keep this merged layout as parity.

### Build
- Autoconf modernization (uncommitted, on `ad53edfc`): `autogen.sh` gives 0 warnings. The in-tree configure cache matches the baseline except the removed `ac_cv_type_signal`. A clean in-tree `make` gives 0 warnings, 0 errors, and no `-lrt`. Headless `--nogui` with no ROM exits 1. A JIT boot under Xvfb as `macemutest` (`--jit true --fpu true`, IIci ROM, System 7 image) ran 45 s with exit 124 and no crash. Its log matches the older `macemutest` binary apart from timestamps. Without `--fpu true`, both binaries dump CPU state at boot, so that is not a regression.
- `005c681f` (word accessors): host clean rebuild with `--without-gtk`, after regenerating `configure`, gives 0 warnings and 0 errors, and no `-lrt` in the link. The `gcc:16.2.0` container build gives 0 warnings and 0 errors.
- Default SDL3 build: 0 errors and 0 warnings after `e3699cea` (clean rebuild). Before that, 79 warnings at `0293b6ff`. Standalone GUI: 91 warnings at `0293b6ff`, not rechecked since.
- OSS/ESD removal (`c06869d8`): 0 errors and 0 warnings after a clean rebuild with SDL3 audio only. `config.h` has `USE_SDL_AUDIO 1` and no ESD. `--help` shows no `sdl-audio` or `esd` options.
- GCC 16 (committed in `074c1f03`): `gcc:16.2.0` container, default C++20, no-GTK SDL3 build, clean: 0 errors and 0 warnings.
- Dead-code removals (`04595a5a`), `gcc:16.2.0` container, `make clean && make -j8`: the log shows `g++ (GCC) 16.2.0`, `EXIT 0`, and 0 errors and 0 warnings. The container's `g++-14` is a symlink to GCC 16.2.0. The copy matched the working tree. Before the fix, the same build failed with `PATH_MAX` undeclared (`main_unix.cpp:94`) and warned at `tinyxml2.h:155` (`-Wtemplate-id-cdtor`) and `extfs.cpp:704` (`-Wdeprecated-enum-enum-conversion`). The user's exact version, GCC 16.2.1, was not available. The Ubuntu PPA route failed: Launchpad is unreachable and `gcc-16` is not in noble's archive.
- GTK3 with `-std=gnu++20` (GCC 14 host, scratch copy of `src/`): clean, 0 errors and 0 warnings, and it links. `prefs_editor_gtk3.cpp` was compiled.
- Non-pthread build: forced with `ac_cv_search_pthread_create=no` before the fallback was removed. It linked with 3 `-Wreturn-type` warnings in `src/dummy/audio_dummy.cpp:112-120`, which is undefined behaviour reachable from `AudioSetInfo` (`src/audio.cpp:203`). Configure now refuses no-pthread builds, and the stubs are deleted. The normal GCC 16.2.0 build is 0 warnings after the change.
- `--enable-vosf`: 0 errors and 0 undefined references. Not run.
- Preprocessing after `7f5b16f5`: 56 of 57 68k sources match HEAD. The one difference was an empty `migrate_screen_prefs()` in `src/SDL/video_sdl3.cpp`, a no-op for 68k. It was removed in `9e0d344a`.
- Pre-existing, not fixed: the `distribution` makefiles use `cvs export`, which does not match this git repo.

### Boot and display
- Runtime: System 7 boots to the colour desktop with audio off (`7f5b16f5`, and rechecked after `9e0d344a`, `f86ccd6b` and `0293b6ff`).
- Dead-code removal (`04595a5a`): an Xvfb boot of System 7 (`IICI.ROM`, a 512 MB disk copy, 32 MB RAM, `nosound`, `nogui`) shows a black 640x480 window at 98% CPU. An older binary (`/home/macemutest/bin/BasiliskII`) gives the same black window under the same prefs, so this is a sandbox display issue, not a regression. It is not a boot proof. The user reported the build running on their machine.
- Missing ROM, headless, on the GCC 16.2.0 build (the message is built at `src/Unix/main_unix.cpp:575`): an explicit `rom` path that does not exist prints `ERROR: Cannot open ROM file: /tmp/does-not-exist/MyMac.ROM`. No `rom` line with no ROM in the launch directory prints `ERROR: Cannot open ROM file: ROM`. Both exit 1. Built with 0 warnings on g++-14 and on the GCC 16.2.0 container. Run under Xvfb as `macemutest` on the GTK3 scratch build (the GCC 16.2.0 container was compile-only).
- Missing ROM, GTK3 build (`/tmp/gtk-build`, host `g++-14`, Xvfb as `macemutest`): `--config F --nogui true` and `--config F --nogui` (flag last) both print `ERROR: Cannot open ROM file.` and exit 1. No hang. `--nogui --config F` is rejected: `--config` is `Unrecognized option`, usage prints, and the process exits 0 at the time (`usage()` called `exit(0)`). Fixed later: unrecognized options now exit 1. GUI with no `nogui`: the Settings window opens and waits. No ErrorAlert appeared before the timeout (exit 124). Clicking Start shows the info bar "You must select a valid ROM file first." and the window keeps waiting.
- OSS/ESD removal (`c06869d8`): headless boot to the desktop under Xvfb. The GTK Audio/Video tab shows only "Enable sound output". The old `dsp` and `mixer` lines print `WARNING: Unknown preferences keyword`.
- `9e0d344a`: `--display` is gone from `--help` and applies only to GTK windows (`src/Unix/main_unix.cpp:489`). `--disable-sdl-video` and `--enable-xf86-dga` are unknown options, so configure warns and ignores them. A legacy `fbdevicefile` line still loads and prints `WARNING: Unknown preferences keyword 'fbdevicefile'`.
- About text (`04595a5a`): the labels were swapped, so the string read "Built with SDL 3 audio and video". The fix is at `src/Unix/prefs_editor_gtk3.cpp:105-106`. Compiled with `-DENABLE_GTK`: 0 errors and 0 warnings. `strings` on the object shows "Built with SDL 3 video and audio". The About dialog was not opened.
- `--help` `--break` label (`04595a5a`): now `--break OFFSET` and "set ROM breakpoint at hexadecimal ROM offset" (`src/Unix/main_unix.cpp:295`). The parser reads hex (`main_unix.cpp:364-371`). Incremental `make -j8` in `src/Unix` exits 0 with no warnings, and `./BasiliskII --help` shows the new text.
- `--help` defaults (`04595a5a`): with a prefs file that sets `ramsize 7777777`, `--help` and the unrecognized-option path (`--bogus`) both show `[default=8388608]`, the built-in value from `src/prefs_items.cpp:113`. Incremental `make -j8` exits 0 with no warnings.
- Man page date and README link (`04595a5a`): `.TH` now reads "November, 2026" (`src/Unix/BasiliskII.1:1`). `man` is not installed here, so the change was checked by reading only. The README Raspberry Pi link is removed. `grep -rn vaccinemedia` finds no matches except this plan. `gh api repos/vaccinemedia/macemu` confirms the repo exists, is a fork of `kanjitalk755/macemu`, and last pushed on 2024-12-05.
- Version string: "Basilisk II V1.0 SDL3" (`src/include/version.h:27`).

### Input
- Mouse and ADB: the `#ifdef POWERPC_ROM` arm in `src/adb.cpp` is removed (`f86ccd6b`). The header it included does not exist, and the macro was defined nowhere. Runtime: xdotool moves the Mac cursor.
- Keycodes (`9c586a4d`): `src/SDL/keycodes` is now one SDL scancode to Mac keycode table, used by every SDL driver. It was keyed by X11 codes before, so keys were mistranslated (f, F10 and Escape were wrong). Runtime check (Xvfb, `keycodes true`): f→3, F10→109, Escape→53, a→0, Home→115, Left→59, Insert→114, Pause→113, PrintScrn→105, Right→60, Up→62, KP Enter→76.

### Network
- Runtime: `ether slirp` boots System 7 to the desktop (`0293b6ff`). `ether eth0` prints `WARNING: Unknown Ethernet device type eth0, Ethernet disabled`, and boot continues. `ether tun` with a stub `etherconfig` boots to the desktop with `CAP_NET_ADMIN`.
- slirp: vendored libslirp 4.9.7 (`src/libslirp/`) with a glib-free shim (`compat/glib-compat.c`). Glue is `src/Unix/slirp_glue.cpp`. Checked by a clean build with no libslirp warnings, an ASan/UBSan harness with 0 failures, and an emulator smoke test where a hostfwd accepts a TCP connect.
- Port forwards (`redir`) listen on `127.0.0.1` by default. The old code bound `0.0.0.0`, so this is a behaviour change. `redir_lan` opts into the LAN: it binds to `redir_lan_addr`, which defaults to `0.0.0.0` (`src/prefs_items.cpp:52-53,109`; bind logic at `src/Unix/ether_unix.cpp:837-844`). Added in `f451a745`. `README` documents both prefs.
- sshpty: `openpty` is now required. The `_getpty`, `/dev/ptc`, `_CRAY` and `HAVE_NEWS4` arms are removed. Build only.

### gdb stub
The stub replaces cxmon (`f32f0127`). Details are in the GDB section of `unimplemented.md`.
- Enabled by `--gdb-port` or the Network pane. Listens on `127.0.0.1`. Halts at reset until gdb connects. The wire is big-endian, so gdb needs `set endian big`.
- Runtime, checked: `?`, `g`/`G`, `P` (`873b778d`), `m`/`M`, `Z0`, `s`, `c`, Ctrl-C (`S02`), `k`, disconnect while halted, bad checksum (`-`), out-of-range `m` (`E01`), and no listener when the port is unset.
- Z1 hardware breakpoints (`2d3544b4`) are stored apart from Z0. Clearing a Z0 keeps a Z1 at the same address.
- Reset-PC breakpoint (`7579aaf2`): a plain `c` reports `S05` at `0400002a` with PC unchanged. The next `c` runs on. `s` from reset executes one instruction.
- SIGSEGV path (`f32f0127`, with `ignoresegv false`): halted with a client, running, and with no `--gdb-port`. Each case prints `Caught SIGSEGV`, the client gets `W00`, and the process exits without hanging. `ignoresegv` defaults to true (`src/prefs_items.cpp:138`).
- ASan/UBSan: 0 ASan errors and 0 frames in `gdb_stub`. The pre-existing UBSan findings were misaligned x86 accessors in `sysdeps.h` and a negative shift in `readcpu.cpp` `handle_merges`. Both are fixed in `9f4f4f88`.

### Standalone GUI
- `main()` in `prefs_editor_gtk3.cpp` now calls `gtk_init()` after `PrefsInit` (`0293b6ff`). Before, it aborted at startup with `Gtk-ERROR: Can't create a GtkStyleContext without a display connection` (exit 133). The embedded GUI was never affected, because `main_unix.cpp:489` calls `gtk_init()`.
- Runtime: the GUI opens. Start launches BasiliskII from the GUI's directory with `--gui-connection`, and the child boots System 7 to the desktop.
- `934a2c4c`: with no `rom` line and the ROM beside the executable, Start passes the ROM check and logs `Reading ROM file...`. Runtime under Xvfb, clicked with xdotool. Only the audio-missing warning dialog appears.
- `934a2c4c` broke the standalone link. `PrefsEditor()` called `open_default_rom()`, which was defined only in `main_unix.cpp`, and `GUI_OBJS` does not include `main_unix.o`. `make BasiliskIIGUI` failed with exit 2. Fixed in `825ae24b`: `open_default_rom()` and `ROM_FILE_NAME` moved to `src/Unix/prefs_unix.cpp:251-270`, which the GUI links. Verified with `make BasiliskIIGUI` exit 0, and the default and `--without-gtk` builds exit 0 with 0 warnings.
- GTK CRITICAL warnings (`GLib-GIO-CRITICAL: g_application_get_is_remote` and three `Gtk-CRITICAL` `GTK_IS_APPLICATION` assertions). Cause: the standalone `main()` in `src/Unix/prefs_editor_gtk3.cpp` never created a `GtkApplication`, so `g_application_get_default()` returned NULL. The single-instance check and the app menubar were inert. Fixed in `825ae24b`: `main()` now calls `gtk_application_new` and `g_application_register` (`prefs_editor_gtk3.cpp:1467-1468`), the same pattern as `main_unix.cpp:495-501`. Verified under `xvfb-run` inside `dbus-run-session`: 0 CRITICAL messages, and a second instance prints `Another instance of Basilisk II is running, quitting...` and exits 0. `xvfb-run` alone does not start a session bus, so the single-instance check does not trigger without `dbus-run-session`.
- Deprecated GLib aliases (`4bf49d92`): `Deprecated pre-processor symbol` warnings at `prefs_editor_gtk3.cpp:1414, 1532, 1533, 1538` are fixed. They now call `g_main_loop_quit`, `g_main_loop_new(NULL, ...)`, `g_main_loop_is_running` and `g_main_context_iteration(NULL, ...)`. The GLib header `/usr/include/glib-2.0/glib/deprecated/gmain.h` defines each deprecated macro as exactly that call, so behaviour is unchanged. Verified in a scratch copy: `--enable-standalone-gui` build exit 0 with 0 warnings; default embedded build exit 0 with 0 warnings; under Xvfb in `dbus-run-session`, 0 CRITICAL and the second instance exits 0. The Start → child RPC wait loop was not run.
- Missing ROM (`868ca3fc`, `ErrorAlert`): with `--nogui` and a display, the message prints and the process exits 1. Missing and bad-size ROMs were both tested. In GUI mode with a 100-byte ROM, the dialog shows "Invalid ROM file size..." with a Quit button.
- The `SheepShaverGUI.app` bundle branch is removed.

### Other removals
- PowerPC host code (`0e28a4bb`, by the user's choice, x86_64 only): the `powerpc` arms of `src/CrossPlatform/sigsegv.cpp` (instruction decoder, `powerpc_skip_instruction`, the Linux `SIGSEGV_*` defines and the sigcontext subterfuge arm). The shared `transfer_type_t`/`transfer_size_t` enums stay, because the x86 decoder uses them. In `src/Unix/sysdeps.h`: `__powerpc__` is dropped from `CPU_CAN_ACCESS_UNALIGNED`, and the PowerPC `testandset` asm and its `__GNUC__` wrapper are removed. In `compemu_support.cpp`: the `TARGET_POWERPC` arm is removed, and `TARGET_X86`/`TARGET_X86_64` are renumbered to 1 and 2 (used only by name). In `configure.ac`: `HAVE_POWERPC` and the `linux*:powerpc` linker-script case are removed. `src/Unix/ldscripts/linux-ppc.ld` is deleted. The README `ignoresegv` list now reads Linux/x86. Verified: the `-E -P` output of `sigsegv.cpp` (18256 lines) and `compemu_support.cpp` (15583 lines) is identical to HEAD. `autoconf` on the new `configure.ac` gave the same 36 warnings as HEAD at the time. It gives 31 now (open decision 4). The clean g++-14 build of `src/Unix` exits 0 with 0 warnings. The GCC 16.2.0 container build (`gcc:16.2.0`, copy of the tree) exits 0 with 0 warnings. The binary starts with `--nogui` and no ROM, prints `ERROR: Cannot open ROM file: ROM`, and exits 1.
- i386 host code (`0e28a4bb`, by the user's choice, x86_64 only). `src/uae_cpu/compiler/codegen_x86.{h,cpp}` lose the i386 assembler and codegen arms. `compemu_support.cpp` and `compemu.h` gate on `__x86_64__` only. `newcpu.h`, `spcflags.h`, `fpu/core.h`, `fpu/mathlib.h`, `fpu/types.h` and `m68k.h` lose their i386/X86 arms. `src/CrossPlatform/sigsegv.cpp` loses the ix86 decoder, its enum arm and the skipper gate. `src/CrossPlatform/vm_alloc.cpp` sets `MAP_BASE` to 0. Its i386 condition was already false on x86_64. In `src/Unix/sysdeps.h`, the i386 gates are removed. In `configure.ac`, `HAVE_I386`, the `linux*:i?86` linker-script block, the frame-pointer block and the i386 CPU arm are removed. `config.h.in` loses the `HAVE_LINKER_SCRIPT` stanza. `src/Unix/ldscripts/linux-i386.ld` is deleted (`git rm`). In `src/Unix/main_unix.cpp`, `memory_mapped_from_zero` and `can_map_all_memory` are removed. They ran only when `HAVE_LINKER_SCRIPT` was set, and x86_64 builds never set it. Verified: `autoconf` regenerated `configure`. Reconfigured with `--with-sdl3 --without-gtk`, and the generated `Makefile` matches a baseline configure exactly. The `g++-14` clean build of `src/Unix` exits 0 with 0 warnings. `.text` of 115 objects was compared with a pre-i386 baseline: only `compemu_support.o` differs, and only in `assert(r == 0)` immediates in `raw_lea_l_brr_indexed`. Those are `__LINE__` values from `codegen_x86.cpp`, which shifted after the removal. Same size. The GCC 16.2.0 container build (`gcc:16.2.0`, copy of the tree) exits 0 with 0 warnings. Runtime under Xvfb as `macemutest`, JIT on, `IICI.ROM` with the System 7 disk, 45 s: exit 124 (timeout), no crash and no abort.
- `USE_NEW_RTASM` old JIT x86 generator (`0e28a4bb`, by the user's choice). `codegen_x86.cpp` always defined `USE_NEW_RTASM` as 1, so the old body was never compiled. That body held about 150 `LOWFUNC`s and the `isbyte`/`isaccum`/`optimize_*` helpers. The `#define`, the `#if`/`#else`/`#endif` and the old body are removed. The dead `#if` sites are reduced to their new arms, and `codegen_x86.h` and `compemu*` lose the macro. Verified: all 199 `LOWFUNC` names in `codegen_x86.cpp` are unique, and the file is 2751 lines. The GCC 16.2.0 container build (`gcc:16.2.0`, `make clean && make -j8`) exits 0 with 0 warnings. A headless `--nogui` run with no ROM prints `ERROR: Cannot open ROM file: ROM` and exits 1. No sandbox JIT boot was run for this change. The user's run of `0e28a4bb` covers it.
- Disabled `#if defined(NATMEM_OFFSET) && 0` block in `codegen_x86.cpp` (`0e28a4bb`, by the user's choice). It used the i386-only `struct sigcontext` fields (`sc.eip`, `sc.cr2`) and the `veccode`/`in_handler` vector-handler helpers, so it never compiled on x86_64. About 240 lines are removed, and the file is now 2509 lines. Verified: no `&& 0`, `sigcontext`, `veccode` or `in_handler` references remain in `codegen_x86.cpp`, and the `#if`/`#endif` count is balanced (9 each). The GCC 16.2.0 container build (`gcc:16.2.0`, `make clean && make -j8`) exits 0 with 0 warnings and 0 errors. No sandbox JIT boot was run for this change. The user's run of `0e28a4bb` covers it.
- Dead `ENABLE_EXCLUSIVE_SPCFLAGS` arm and `__m68k__` guard (`0e28a4bb`, by the user's choice). The macro is never defined, so `spcflags.h` keeps only the `__atomic` `SPCFLAGS_SET`/`SPCFLAGS_CLEAR`, and its `#else` arm (`B2_mutex` locks, `#include "main.h"`, `#undef HAVE_HARDWARE_LOCKS`) is gone. The three `ENABLE_EXCLUSIVE_SPCFLAGS && !HAVE_HARDWARE_LOCKS` blocks that created and freed `spcflags_lock` in `newcpu.cpp` are removed. In `sysdeps.h`, `CPU_CAN_ACCESS_UNALIGNED` is gated on `__x86_64__` only, since the host never defines `__m68k__`. Verified: no references to the removed names remain. The preprocessed output of all 66 translation units that include `spcflags.h` or `sysdeps.h` is byte-identical before and after. The GCC 16.2.0 container build (`make clean && make -j8`) exits 0 with 0 warnings and 0 errors. No sandbox JIT boot was run for this change. The user's run of `0e28a4bb` covers it.
- Dead old-system code (`04595a5a`): the SPARC V8/V9 asm in `src/uae_cpu/m68k.h` (about 650 lines, plus the `SPARC_ASSEMBLY` define in `gencpu.c`), `MSVC_INTRINSICS` (`m68k.h:28`), the `POWERPC_ROM` guards in `serial.h` and `xpram.h` (the `dt_store` member had no users), and the unreferenced `src/Unix/Linux/runtool.c` and `src/Unix/ldscripts/linux-x86_64.ld`. Verified: the preprocessed output of all 16 compared translation units matches HEAD. The generated `cpuemu.cpp`, `compemu.cpp`, `cputbl.h` and `comptbl.h` are byte-identical to HEAD. The clean g++-14 build and the GCC 16.2.0 container build each show 0 warnings.
- Disabled code blocks (`04595a5a`): `RECORD_REGISTER_USAGE`, the `do_alloc_code` sbrk branch and the `sysdeps.h` `#if 0` `testandset` are removed. The 115 translation units of `src/Unix` were preprocessed with `-E -P` before and after. The only differences are the empty `flush_reg_count`/`record_register` stubs and their calls, and the `do_alloc_code` signature. The clean g++-14 no-GTK build and the GCC 16.2.0 container build each exit 0 with 0 warnings. `gencpu.c` and `gencomp.c` include `sysdeps.h`, but the change removed only a disabled block, so generator output is not expected to change. It was not compared again.
- Non-Linux prefs arm (`04595a5a`): the `#else` arm of `src/Unix/prefs_unix.cpp` and its outer `#ifdef __linux__` are removed. The arm was unreachable because g++ predefines `__linux__` (checked with `g++-14 -dM -E`). Every symbol it defined (`PREFS_FILE_NAME`, `UserPrefsPath`, `LoadPrefs`, `SavePrefs`) is also defined in the Linux arm. The `-E -P` output of `prefs_unix.cpp` is identical to HEAD (25511 lines). The clean g++-14 no-GTK build exits 0 with 0 warnings. The GCC 16.2.0 container build was not rerun. This is the same kind of removal as `0293b6ff`.
- Always-true `USE_SDL_AUDIO` guards (`04595a5a`): ten guard sites are removed. Six are in `src/bincue.cpp`, one in `src/include/bincue.h` (the externs), one in `src/emul_op.cpp`, one in `src/Unix/main_unix.cpp`, and one `||` guard on the `my_sdl.h` include in `src/Unix/prefs_editor_gtk3.cpp`. `configure.ac:468` and `:472` always define `USE_SDL_VIDEO` and `USE_SDL_AUDIO`. The stale comment at `src/dummy/audio_dummy.cpp:31` is updated. The `-E -P` output against HEAD is identical for `emul_op.cpp` and `main_unix.cpp`. `bincue.cpp` differs only in leading whitespace, and `prefs_editor_gtk3.cpp` only in one `__LINE__` value. The clean g++-14 no-GTK build exits 0 with 0 warnings. The GCC 16.2.0 container build exits 0 with 0 warnings. `bincue.cpp` is opt-in (`--with-bincue`), so the default build does not compile it. Compiled alone with g++-14 and `-Wall`, it has the same three warnings as HEAD and no new ones. `prefs_editor_gtk3.cpp` needs `-DENABLE_GTK` (or `STANDALONE_GUI`) to compile, because that define gates the prototypes in `src/include/prefs_editor.h:25` and `:39-40`. With it, the file compiles with 0 errors and 0 warnings, the same as HEAD. Without it, HEAD and the working tree both fail on `cb_swap_opt_cmd` and `cb_infobar_show`, so the failure is not from this change.
- Always-true SDL version guards (`0e28a4bb`, by the user's choice): `src/include/my_sdl.h` includes only SDL3, so `SDL_VERSION_ATLEAST(3, 0, 0)` was always true. The wrappers are removed from `src/SDL/audio_sdl3.cpp` and `src/SDL/video_sdl3.cpp`. In `src/bincue.cpp`, the SDL3 arms are kept and the SDL2 arms are deleted: `AudioStreamPut`, `SDL_NewAudioStream`, the `SDL_DestroyAudioStream` to `SDL_FreeAudioStream` define, and one format-name arm. `player_lock` is now a plain `static SDL_Mutex *`. Verified: 0 warnings in the g++-14 tree, the GTK3 copy and the GCC 16.2.0 container. The `audio_sdl3.o` disassembly differs only in two `__LINE__` immediates, and `video_sdl3.o` is identical. `bincue.cpp` is opt-in (`--with-bincue`), so it was compiled alone with g++-14: 0 warnings, the same size as HEAD, and its disassembly differs only in one `__LINE__` immediate. The `--with-sdl3` flag and `WANT_SDL_VERSION_MAJOR` are removed (see Decisions made).
- `src/Unix/xpram_unix.cpp`: the dead `#else // __linux__` branch is removed (`0293b6ff`). Linux preprocessed output matches HEAD line for line.
- sigsegv: the ia64, sparc, alpha, mips and hppa removals. Build only.
- 32-bit JIT pointer assert (`0e28a4bb`, by the user's choice): `src/uae_cpu/compiler/compemu_support.cpp:5076-5077` asserts that `comp_pc_p` fits in 32 bits before `set_const(PC_P, ...)`. The clean g++-14 build of `src/Unix` exits 0 with 0 warnings. Runtime under Xvfb as `macemutest` with JIT on, System 7 disk and `IICI.ROM`: the process ran 45 seconds with no abort. Under gdb, the assert line runs and passes, with `comp_pc_p` at `0x40800186`.
- UAE cores: the MSVC, WIN32 and AMIGA removals. Build and generator diffs only. `uae_cpu_2021` was selected only for ARM hosts, in `configure.ac`. That selection and the code were removed in `f32f0127`, so it was never built on x86_64.
- cxmon: `main.cpp` lost an `#include <stdlib.h>`, not verified. The default build never used cxmon.
- Stale SDL2, X11, DGA, fbdev and SheepShaver wording is cleaned from `README`, the man page, comments and `user_strings_unix.{h,cpp}`. `STR_NO_XVISUAL_ERR` is now `STR_NO_VIDEO_MODES_ERR`. Build only.

### Cleanup commits after `0e28a4bb`
- `cd1f310c`: no-pthread fallback removed. Configure refuses builds without pthreads.
- `825ae24b`: standalone link fix (`open_default_rom()` and `ROM_FILE_NAME` moved to `prefs_unix.cpp`), and a `GtkApplication` in the standalone `main()`, which clears the GTK CRITICAL warnings.
- `4bf49d92`: `HAVE_PTHREADS` guards and librt probes removed. `shm_open` and `timer_create` removed (no users). Deprecated GLib aliases replaced.
- `eff5ceb7`: `datarootdir` declared in `src/Unix/Makefile.in`, fixing the configure warning.
- `5b27b6bf`: disabled `#if 0` FINIT block removed from `raw_fp_cleanup_drop()`.
- `8f70cedb`: guest ISN limit recorded, not fixed (see Recorded limits).
- `03212c2a`: accessor speed record. The apparent 4% gap came from measurement order. 0 mismatches over 2M cases. The user closed the item.
- `005c681f`: word accessors read through `memcpy`. See Open verification.

### Documentation (committed)
- `f80b489`: created `unimplemented.md` (emulator) and `gdb-unimplemented.md` (debugger). Later merged into one `unimplemented.md` on GitHub, and `gdb-unimplemented.md` was deleted.
- `61865f96`: `README` prefs lookup order, tunconfig path, ROM read from the current directory, and frameskip default 6. `INSTALL` gets the `./autogen.sh` note and the `PKG_CONFIG_PATH` note. The man page gets `--config`, `--gdb-port`, the ethernet line and the FILES entries.

## Repo notes

- `origin` is `nerdistmonk/basilisk68k`. `upstream` is `kanjitalk755/macemu`, kept for reference only. It still has `BasiliskII/`.
- Use `git log --all` without a path filter. Path-filtered logs miss the history from before the flatten (`f53a9e6a`). `git log -- '*keycodes'` shows only the flatten commit.
- `g_resource.cpp` is generated by a rule in `src/Unix/Makefile.in:255`. It is not tracked. Do not edit it.
- The Makefiles do not track header dependencies. Run `make clean` after header edits.
- The standalone GUI uses the `.guio` pattern rule (`src/Unix/Makefile.in:171`) over `GUI_SRCS` (`src/Unix/Makefile.in:44`).
- `cxmon/` was used only by `--enable-jit-debug`. Both were removed in `f32f0127`.
- Lesson: an `#ifdef SHEEPSHAVER` block can sit next to a 68k definition. Removing the block removed the `VIDEO_DEPTH_*` enum in `src/CrossPlatform/video_blit.h`, and it was restored. Check each removed block against `git show <commit>:<file>`.
- Line endings: `src/Unix/tinyxml2.cpp` is CRLF. `src/Unix/tinyxml2.h` is ASCII.
