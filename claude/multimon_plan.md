# Multiple monitor support

Status: planning only. Nothing has been changed in the source tree. This is the "Video: multiple monitor support" item in `plan.md` (Planned work).

## Request

The user asked for:
- A toggle in the Audio/Video tab that turns on a second screen.
- The second screen shown in its own window, with its own resolution dropdown.
- The Mac told that a second monitor exists, so it appears in the Monitors control panel.

## Already in place (inherited from Basilisk II)

The Mac side was written for several monitors. It has never been run with more than one.

- `VideoMonitors` (`src/video.cpp:48`) is a list of `monitor_desc`. Each one gets its own slot ID from `next_slot_id`, starting at 0x80 (`src/video.cpp:45`, `:108`).
- The slot ROM builds one video sResource per monitor (`src/slot_rom.cpp:355`) and lists each under its slot ID in the sResource directory (`src/slot_rom.cpp:434`). All monitors are sResources on the one emulated card. They are not separate NuBus cards.
- The video driver's Open, Control and Status calls find the monitor by `dCtlSlotId` (`src/video.cpp:489-492`, `:698-703`, `:959-964`). Modes, depth, palette and gamma are kept per monitor.
- Unverified: whether System 7 opens a driver and makes a GDevice for each video sResource on one card. This is the first thing to prove (Phase 1).

## What has to change

### SDL video driver (`src/SDL/video_sdl3.cpp`, 2347 lines)

The bulk of the work. The driver assumes one window. It has 48 file-level `static` variables, among them:
- `the_buffer`, `the_buffer_copy`, `the_buffer_size` (`:91-93`): the Mac frame buffer and its copy.
- `sdl_renderer`, `sdl_texture`, `sdl_update_video_rect` (`:125-128`).
- `sdl_window`, the redraw thread (`:95-98`), and `drv` (`:462`), the one display driver object.

These move into a per-window structure. `SDL_monitor_desc` (`:282`) already exists per monitor and is the natural owner. `VideoInit` creates one monitor (`:1272-1273`); it would create a second when the toggle is on.

### Frame buffer allocation

- `vm_acquire_framebuffer()` (`:221-238`) keeps one static mapping (`fb_mapping`), sized once for the largest mode, so a mode switch reuses it in place (`2ce1c047`). It needs one mapping per monitor.
- Direct addressing (the default build) maps the buffer into the Mac's address space with `Host2MacAddr(the_buffer)` (`:408`), so each buffer must sit below 4 GB (`VM_MAP_32BIT`). Two buffers are fine.
- Banks addressing has one `MacFrameBaseHost` and `MacFrameSize` (`:404-405`) for the UAE memory bank. A second buffer needs a second bank, or the second screen is not offered in banks builds.
- VOSF (`ENABLE_VOSF`, off by default) tracks dirty pages for one buffer (`mainBuffer`, `src/CrossPlatform/video_vosf.h:75`). Either extend it or not offer a second screen with VOSF.

### Mouse

- The Mac has one desktop, and each screen has a place on it, set in the Monitors control panel. ADB takes one absolute position (`ADBMouseMoved`, `src/adb.cpp:234`).
- A pointer in window 2 must be turned into desktop coordinates. The offset comes from that screen's GDevice rectangle (`gdRect`), read from the Mac's device list in low memory. It changes whenever the user rearranges the screens.
- Click-to-grab confines the pointer to one window (`SDL_SetWindowMouseGrab`). Moving between screens while grabbed needs a design (see Open questions).

### VBL

- The 60 Hz interrupt calls `VideoInterrupt()` and `DoVBLTask(0)` (`src/emul_op.cpp:456-463`). VBL tasks tied to the second screen's slot may not run. Check this in Phase 1. It probably matters little, since the cursor is drawn on the main screen's VBL.

### Prefs and settings window

- `screen` (`src/prefs_items.cpp:43`) holds one mode. A second pref is needed, for example `screen2`, with an on/off pref or "empty means off".
- Audio/Video tab: the toggle and a second resolution dropdown.
- Window title for the second window.

## Phases

### 1. Prove the Mac side
- Hard-code a second `SDL_monitor_desc` that only allocates a frame buffer and draws nothing.
- Boot System 7 on the IIci and Quadra 650 ROMs. Success: the Monitors control panel shows two screens, and windows dragged to the second screen write into the second buffer (check by dumping it).
- If the Mac does not accept two sResources on one card, stop and rethink (for example, a second emulated slot).

### 2. Per-window SDL driver
- Move the window, renderer, texture, buffers and redraw state into the per-monitor structure.
- One redraw thread drawing both windows, or one each. Decide in this phase.
- Single-screen behaviour must not change. Boot and compare screenshots against the current `master`.

### 3. Mouse mapping
- Read each screen's `gdRect` and convert window coordinates.
- Grab behaviour per the user's answer.

### 4. Prefs and GUI
- New prefs, the Audio/Video tab toggle and dropdown, and docs (`readme.md`, `--help`).

### 5. Verification
- Xvfb and headless sway, both ROMs, JIT on and off.
- Mode switches on each screen. Rearranging in Monitors. Moving the menu bar to the second screen. Restart and Shut Down.
- ASan/UBSan boot with two screens.

## Open questions for the user

Ask one at a time in the reply text, not with `ask_user`, recommended option first.

1. Mouse between screens: should the pointer move between windows freely (no grab), or should grab confine it to both windows' combined area, or something else?
2. Fullscreen (Ctrl-Return): which window goes fullscreen, or both on different host displays?
3. Second screen depth: always the same as the main screen, or its own depth setting?
4. Banks and VOSF builds: support the second screen there too, or leave it out?
5. Limit to two screens, or allow more?
