# Warning audit (2026-12-27)

A survey of the whole tree, vendored code included, against the warning standard in
`CLAUDE.md`. **The audit itself changed no source. The 20 emulator `-fanalyzer` findings
have since been checked; see also the folder move bug below.**

- Code audited: `586a4b4f`.
- Compiler: GCC 16.2.0, built from `nerdistmonk/MonkDevKit` (`formula.md`), installed at
  `/opt/gcc-16.2.0`.
- Flags: `-O2 -Wall -Wextra -Wshadow -Wduplicated-cond -Wduplicated-branches
  -Wlogical-op`, passed through `CMAKE_C_FLAGS`/`CMAKE_CXX_FLAGS` so that libslirp and
  ImGui get them too. `ENABLE_STANDALONE_GUI=ON`.
- Builds: default; `ENABLE_JIT_COMPILER=OFF`; `ADDRESSING=banks` (all three build and give
  the same 103 unique warnings); and a fourth with `-fanalyzer` added.

## Summary (unique file, line and warning type)

| Area | Basic flags | `-fanalyzer` |
|---|---|---|
| Project code | 0 | 31 |
| libslirp (vendored) | 103 | 9 |
| ImGui (vendored) | 0 | 29 |

(The chat report first gave 31 for ImGui; the deduplicated figure is 29.)

## `-fanalyzer`: project code (31)

`gencpu`, `gencomp` and `readcpu` are build-time generator tools, not part of the
running emulator.

| Where | Warning | Detail |
|---|---|---|
| `core/extfs.cpp:239` | use-after-free | use after `delete` of `c` |
| `core/extfs.cpp:240` | infinite-recursion | |
| `core/extfs.cpp:354` | malloc-leak | `opendir(dir_path)` |
| `core/extfs.cpp:372` | malloc-leak | `opendir(&path)` |
| `core/bincue.cpp:263` | null-dereference | `text` |
| `core/cdrom.cpp:200` | malloc-leak | `new[](512)` |
| `core/disk.cpp:126` | malloc-leak | `new[](512)` |
| `core/timer.cpp:207` | malloc-leak | `new(32)` |
| `core/ether.cpp:102` | fd-leak | `s` |
| `Unix/sys_unix.cpp:652` | fd-use-without-check | `read` on a possibly invalid descriptor |
| `Unix/xpram_unix.cpp:46` | fd-leak | `open(xpram_name)` |
| `Unix/rpc_unix.cpp:519,699,716,930` | va-list-leak | missing `va_end` |
| `Unix/rpc_unix.cpp:716` | malloc-leak | `str` |
| `SDL/extra_screens_sdl3.cpp:696,704,709` | null-dereference | |
| `uae_cpu/cpu_emulation.h:72` | uninitialized value | a `std::string` |
| `uae_cpu/gencpu.c:68` | possibly-NULL argument | `counts` |
| `uae_cpu/gencpu.c:88,89,90` | possibly-NULL dereference | `opcode_next_clev`, `opcode_last_postfix`, `opcode_map` |
| `uae_cpu/gencpu.c:91` | uninitialized value | `count` |
| `uae_cpu/compiler/gencomp.c:107` | possibly-NULL argument | `counts` |
| `uae_cpu/compiler/gencomp.c:131,132,133` | possibly-NULL dereference | as in `gencpu.c` |
| `uae_cpu/compiler/gencomp.c:134` | uninitialized value | `count` |
| `uae_cpu/readcpu.cpp:798` | possibly-NULL dereference | `table68k` |

## Checked: `core/extfs.cpp` (4), all false alarms

A scratch harness including the real `extfs.cpp`, under ASan, UBSan and LeakSanitizer with
GCC 16.2.0, reported nothing (2026-12-27).

- Lines 239, 240: `retire_fsitem` restarts from the list head after each recursive call,
  and `parent` is only set when an item is created, so there is no cycle. Run: 14,962 random
  creates and 14,938 retirements, checking the list after each step, and a 2000-deep chain.
- Lines 354, 372: `for_each_mac_entry` closes the directory on every path. Run: 1000
  rounds of full, early-stop and missing-directory listings; open descriptors unchanged.

## Fixed bug: `core/extfs.cpp`, folder move or rename

Not a compiler warning; found while reading the code. Confirmed and fixed on 2026-12-27.
Dates from upstream commit 92be3b67 (1999-12-22).

Before the fix, after a folder in the Shared folder is moved or renamed from the Mac, its subfolders can no
longer be found by their directory ID: `PBGetCatInfo` returns -120 (`dirNFErr`), for the
subfolder and for a file addressed through it. Looked up again by name, the subfolder has a
new ID. A guest test ran the same calls on the HFS boot volume, where all succeed and the ID
is unchanged.

Cause: `fs_cat_move` and `fs_rename` swapped `id` and the children's `parent_id`, but the
children's `parent` pointers stayed on the old item, so their host paths were built from the
old location. Fix: `swap_identities()` swaps `id` and the `parent` pointers and leaves
`parent_id` alone.

The guest test (move, move back, rename) now gives the same results on the Shared folder as
on the HFS boot volume, in the release and ASan/UBSan builds, IIci ROM. Both builds have no
warnings, and `-fanalyzer` reports only the four findings above for this file.

## Checked: the other 16 emulator findings, no bug to fix

Checked on 2026-12-27 at `7932adfd`. No code changed.

- **10, only on an exception path:** `cdrom.cpp:200`, `disk.cpp:126`, `timer.cpp:207`,
  `ether.cpp:102`, `xpram_unix.cpp:46` and the five in `rpc_unix.cpp`. The analyzer assumes
  calls such as `close` and `recv` can throw. With `-fno-exceptions` added, all ten are gone.
  The buffers and descriptors are released on the normal paths.
- **`bincue.cpp:263`, false (from reading):** `text` is the data of a `std::vector` with at
  least one element.
- **`extra_screens_sdl3.cpp:696,704,709`, false (from reading):** `dst` comes from a
  successful `SDL_LockTexture` or from a vector sized for the screen.
- **`cpu_emulation.h:72`, false (from reading):** the path is `GetScrap` to `host_to_mac` in
  `clip_sdl3.cpp`, and the string it returns is default-constructed, so it is initialised.
- **`sys_unix.cpp:652`, real path, harmless:** if reopening a floppy device fails, `read`
  gets -1, fails, and the drive reports no disk. The next call tries to open it again.

A second GCC 16.2.0 build with the audit's flags at `7932adfd` (ImGui and libslirp left out)
gave the same 31 project findings and no others.

## `-fanalyzer`: libslirp (9)

| Where | Warning |
|---|---|
| `compat/glib-compat.c:125` | null argument (`copy`) |
| `compat/glib-compat.c:338` | null-dereference |
| `src/misc.c:109` (`sv[1]`), `src/misc.c:459` | fd-leak |
| `src/tcp_subr.c:524,530` | fd-leak |
| `src/udp.c:392` | fd-leak |
| `src/util.h:236` | fd-leak |
| `src/vmstate.c:411` | null-dereference (`curr_elem`) |

## `-fanalyzer`: ImGui (29)

| Where | Warning |
|---|---|
| `backends/imgui_impl_sdl3.cpp:155,172,178,191,642,644,656,716,728,747,749,779` | null-dereference |
| `backends/imgui_impl_sdlrenderer3.cpp:307` | null-dereference |
| `imgui.h:2288`, `imgui_internal.h:851` | null-dereference |
| `imgui.cpp:5550` | null-dereference (`hovered_root`) |
| `imgui.cpp:2457,2488,3316,3318,3345,15593,18236,18246`, `imgui_widgets.cpp:294` | va-list-leak |
| `imgui.cpp:2665` | FILE leak and malloc leak (two warnings) |
| `imgui_draw.cpp:5257,6106` | infinite-recursion |

`imgui.cpp` could not be analyzed at full strength: GCC needed more than 5 GB and was
killed (8 GB machine, no swap). It was redone alone with
`-fanalyzer-call-summaries --param=analyzer-max-enodes-per-program-point=2
--param=analyzer-bb-explosion-factor=2`, so it may have findings this run missed.

## Basic flags: libslirp (103)

| File (under `libslirp/`) | Warning | Lines |
|---|---|---|
| `compat/glib-compat.c` | unused-parameter | 236-240, 247, 248 |
| `compat/glib.h` | sign-compare | 37 |
| `src/ip6_icmp.c` | unused-parameter | 112, 364 |
| `src/ip6_input.c` | sign-compare | 41 |
| `src/ip_icmp.c` | sign-compare | 560, 797, 843, 849 |
| `src/ip_icmp.c` | logical-op (`or` of equal expressions) | 820 |
| `src/ip_input.c` | sign-compare | 86, 97 |
| `src/mbuf.c`, `src/mbuf.h` | sign-compare | 255, 279; 221 |
| `src/misc.c` | unused-parameter | 136 |
| `src/ncsi.c` | unused-parameter | 60, 61, 185, 186, 197, 198, 213, 214, 223, 224 |
| `src/ncsi.c` | sign-compare | 103, 147, 158, 299, 309 |
| `src/sbuf.c` | sign-compare | 175 |
| `src/slirp.c` | logical-op (`or` of equal expressions) | 1132 |
| `src/slirp.c` | sign-compare | 1222, 1418, 1740 |
| `src/slirp.c` | unused-parameter | 1498 |
| `src/socket.c` | sign-compare | 131, 133, 139, 145, 150, 161, 241, 272, 368, 376, 426, 448, 453, 459, 475 |
| `src/state.c` | unused-parameter | 29, 102, 145, 150, 203 |
| `src/stream.c` | sign-compare | 30, 35 |
| `src/tcp_input.c` | sign-compare | 235, 314, 319, 1111 |
| `src/tcp_output.c` | sign-compare | 117 |
| `src/tcp_subr.c` | unused-parameter | 282 |
| `src/tftp.c` | sign-compare | 413, 457 |
| `src/udp.c` | sign-compare | 91 |
| `src/util.c` | sign-compare | 477, 500 |
| `src/vmstate.c` | unused-parameter | 48, 49, 58, 59, 78, 79, 86, 87, 102, 103, 110, 111, 126, 127, 134, 135, 150, 151, 158, 159, 174, 175, 182, 183, 241, 247 |
| `src/vmstate.c` | shadow (`ret`) | 390 |

## Runtime findings (ASan/UBSan)

Seen in one run on 2026-12-27: Debug build, `ENABLE_JIT_COMPILER=OFF`,
`-fsanitize=address,undefined`, IIci ROM, `modelid 5`, `ether slirp`, headless sway.
AppleBridge connected over the network, then shut the Mac down. No ASan memory errors
were reported. Neither finding is fixed.

| Where | Finding | Detail |
|---|---|---|
| `libslirp/src/tcp_input.c:263` | UBSan misaligned access (vendored) | `tcpiphdr2qlink(ti)` gave an address that is not 8-byte aligned, as `struct qlink` requires (3 reports on the one line). No malfunction seen on x86-64. The same macro is used at lines 129-153 and 290 and in `tcp_subr.c:310`, which were not reported in this run. |
| `SDL/video_sdl3.cpp:1170` | LeakSanitizer leak (project) | The monitor description and its mode list (856 + 288 = 1144 bytes) are never freed; `VideoExit()` does not delete `VideoMonitors`. Allocated once per run. |

LeakSanitizer's total was 7240 bytes in 12 allocations. The other traces show no project
frame and have not been traced.

## Fuzzing: cue sheet reader

2026-12-27, `cae01fca`, `core/bincue.cpp`, ASan/UBSan, coverage-guided mutation of cue
sheets (32000 inputs, then reading and TOC calls on the accepted ones). No memory errors.
Only about 5% of inputs were accepted, so the code past the parser got much less testing.

**Fixed bug:** `parse_msf` in `bincue.cpp` overflowed a signed `int` when the minutes field
was huge, e.g. `INDEX 01 2147483647:00:00`. Times are now limited to 99:59:74, and each field
to four digits, so an oversized number cannot wrap to a small one. After the fix the same
batches (30000 inputs) gave no reports.

## Emulator test: CD images

2026-12-27, `9f95b07f`, IIci ROM, release and ASan/UBSan builds. A cue/bin with a
MODE1/2352 data track and a 10 s audio track: the volume mounts, a program runs from it, a
1 MiB file reads back intact, the TOC is correct, and the audio comes out as generated. A cue
sheet with a 100-minute index is not taken as a cue sheet; it is opened as a plain file
instead and appears as an empty "Audio CD 1". No new leaks. The libslirp misalignment below
was also reported at `misc.c:15-27` and `tcp_input.c:155`.

## Fuzzing: disk image layout

2026-12-27, `affef641`, ASan/UBSan, 100000 random partition maps and file sizes each through
`find_hfs_partition` in `disk.cpp` and in `cdrom.cpp`, and through `FileDiskLayout`. No
memory errors; `FileDiskLayout` gave no bad layouts.

**Fixed bug:** `disk.cpp` and `cdrom.cpp` built the partition's start block in a signed `int`,
so a value of `0x80000000` or more became a negative start. It is now unsigned; smaller
values give the same result as before. Only a damaged or crafted partition map reaches it.
After the fix the batches gave no reports. In the emulator (release, IIci ROM), System 7 boots
from a partitioned disk, a folder written to it is still there after shutdown, and a file on
a partitioned CD reads back intact. A disk claiming start `0xFFFFFFFF` gets the "unreadable"
dialog at startup and is left unchanged after Cancel.

## Not done

- ASan/UBSan runs beyond the one above (JIT on, `banks`, other machines and features), and
  fuzzing.
- Confirming the other compile-time findings at runtime. Analyzer reports are often false
  alarms; `CLAUDE.md` requires each bug to be reproduced before code is changed.
- The extra, case-by-case flags (`-Wformat=2` and the rest).

## To decide

- Suggested order: check the 31 project findings first (starting with `extfs.cpp`), and
  fix only what is real. Not yet agreed by the owner.
- `plan.md` says not to edit `src/imgui`, while `CLAUDE.md` applies the warning standard to
  vendored code too.
- An earlier pass left libslirp on its upstream warning settings (`completed.md`).
