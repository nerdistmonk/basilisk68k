# Warning audit (2026-12-29)

A survey of the whole tree against the warning standard in `CLAUDE.md`. The audit changed
no source. Fixed bugs are recorded in `completed.md`.

Scope (owner, 2026-12-29): `src/imgui` and `src/libslirp` are upgradable vendored code, so
they get the warning checks only and are otherwise left as is. `src/uae_cpu` is no longer
vendored and counts as part of the emulator.

- Code audited: `ec55b108`.
- Compiler: GCC 16.2.0, prebuilt from `nerdistmonk/MonkDevKit` (`gcc-gdb-bin.md`), at
  `/opt/gcc-16.2.0`.
- SDL3: built from the `release-3.2.x` branch. SANE support on.
- Flags: `-O2 -Wall -Wextra -Wshadow -Wduplicated-cond -Wduplicated-branches
  -Wlogical-op`, passed through `CMAKE_C_FLAGS`/`CMAKE_CXX_FLAGS` so that libslirp and
  ImGui get them too. `ENABLE_STANDALONE_GUI=ON`.
- Builds: default; `ENABLE_JIT_COMPILER=OFF`; `ADDRESSING=banks` (all three give the same
  103 unique warnings); and a fourth with `-fanalyzer` added.

## Summary (unique file, line and warning type)

| Area | Basic flags | `-fanalyzer` |
|---|---|---|
| Emulator code, `uae_cpu` included | 0 | 26 |
| libslirp (vendored) | 103 | 9 |
| ImGui (vendored) | 0 | 29 |

## `-fanalyzer`: emulator code (26)

`gencpu`, `gencomp` and `readcpu` are build-time generator tools, not part of the
running emulator. `core/extfs_desktop.cpp` has no findings.

| Where | Warning | Verdict |
|---|---|---|
| `core/extfs.cpp:304` | infinite-recursion (`retire_fsitem`) | False, tested |
| `core/extfs.cpp:418,436` | malloc-leak (`opendir`) | False, tested |
| `core/timer.cpp:207` | malloc-leak `new(32)` | Exception path only |
| `core/ether.cpp:102` | fd-leak `s` | Exception path only |
| `Unix/xpram_unix.cpp:46` | fd-leak | Exception path only |
| `Unix/rpc_unix.cpp:519,699,716,930` | va-list-leak | Exception path only |
| `Unix/rpc_unix.cpp:716` | malloc-leak `str` | Exception path only |
| `core/bincue.cpp:263` | null-dereference `text` | False, from reading |
| `SDL/extra_screens_sdl3.cpp:696,704,709` | null-dereference | False, from reading |
| `uae_cpu/cpu_emulation.h:72` | uninitialized `std::string` | False, from reading |
| `Unix/sys_unix.cpp:652` | fd-use-without-check | Real path, harmless |
| `uae_cpu/gencpu.c:68,88,89,90` | possibly-NULL | Only if out of memory |
| `uae_cpu/compiler/gencomp.c:107,131,132,133` | possibly-NULL | Only if out of memory |
| `uae_cpu/readcpu.cpp:798` | possibly-NULL `table68k` | Only if out of memory |

- **`retire_fsitem`:** each recursive call is on a child, so the depth is that of the folder
  tree. An ASan/UBSan harness retired a 4096-folder-deep chain: only the other items
  were left, with no reports.
- **`for_each_mac_entry`:** the same harness left it by every path 1000 times; the number of
  open descriptors did not change.
- **Exception path only (8):** the analyzer assumes calls such as `close` and `recv` can
  throw. Recompiled with `-fno-exceptions`, all eight are gone. (`timer.cpp` then reports
  two possibly-NULL results of `new`, which only that flag makes possible.)
- **`bincue.cpp:263`:** `text` is the data of a `std::vector` with at least one element.
- **`extra_screens_sdl3.cpp`:** `dst` comes from a successful `SDL_LockTexture` or from a
  vector sized for the screen.
- **`cpu_emulation.h:72`:** `host_to_mac` returns a default-constructed, so initialised,
  string.
- **`sys_unix.cpp:652`:** if reopening a floppy device fails, `read` gets -1, fails, and the
  drive reports no disk. The next call tries to open it again.
- **Generator allocations:** unchecked `malloc`, in tools that run only during the build.
- **Generators at run time:** `gencpu`, `gencomp` and `build68k` built with ASan/UBSan
  (leak detection off) generated the CPU sources with no reports.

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

`imgui.cpp` runs out of memory at full strength (over 5 GB). It was analyzed alone with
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

## Open runtime findings (ASan/UBSan)

Seen on 2026-12-27 and not reproduced in this audit (no ROM or disk image was set up). The
code involved has not changed, apart from line numbers.

| Where | Finding |
|---|---|
| `libslirp/src/tcp_input.c:155,263`, `misc.c:15-27` | UBSan misaligned access (vendored). No malfunction seen on x86-64. |
| `SDL/video_sdl3.cpp`, `VideoExit()` | LeakSanitizer: the monitor description and its mode list (1144 bytes, once per run) are never freed, as `VideoMonitors` is not deleted. |

## Not done

- ASan/UBSan emulator runs and fuzzing on `ec55b108`.
- The extra, case-by-case flags (`-Wformat=2` and the rest).
