/*
 *  extra_screens_sdl3.h - Mac screens 2 and 3, each in its own window
 *
 *  Basilisk68k (C) nerdistmonk (R.Shaklfrd) and Claude
 */

#ifndef EXTRA_SCREENS_SDL3_H
#define EXTRA_SCREENS_SDL3_H

#include "my_sdl.h"

#include <stdint.h>
#include <vector>

// Extra screens need a frame buffer the Mac can address directly
#ifdef DIRECT_ADDRESSING
#define EXTRA_SCREENS_SUPPORTED 1
#else
#define EXTRA_SCREENS_SUPPORTED 0
#endif

// Number of Mac screens from the "monitors" pref, 1 to 3 (always 1 when unsupported)
int extra_screens_monitors_pref(void);

/*
 *  Settings window
 */

// Opens, updates and redraws the test-pattern windows for screens 2 to count;
// closes the others. Called once per settings window frame.
void extra_screens_preview(int count);

// Stores the open windows' positions in the screen2pos/screen3pos prefs
void extra_screens_store_positions(void);

// Closes every pattern window (settings closed without starting the emulator)
void extra_screens_preview_close(void);

#ifndef STANDALONE_GUI

/*
 *  Emulator
 */

// Adds the extra screens to VideoMonitors, reusing the settings window's pattern windows
void extra_screens_init(int max_depth, int depth, bool fullscreen);

// Saves the window positions and closes the extra screens
void extra_screens_exit(void);

// Number of extra screens running
int extra_screens_active(void);

// Mac VBL: track the screens' places on the Mac desktop and redraw changed windows
void extra_screens_vbl(void);

// Handles events for the extra windows (redraw thread); true when consumed.
// Pointer motion that has left its window (a drag holds the pointer in the window
// where it started) is passed to whichever emulator window is under it; motion
// that lands on the main window is rewritten for it and returned unconsumed.
// Where window positions are unknown (Wayland, windowed) the pointer carries on across
// the Mac desktop instead, so the windows must sit as the Monitors panel arranges them.
bool extra_screens_handle_event(SDL_Event &event, SDL_Window *main_win);

// Global Mac position of the main screen's top-left corner
void extra_screens_main_offset(int &x, int &y);

// Fullscreen toggle, applied to every extra window
void extra_screens_set_fullscreen(bool fullscreen);

// Emulation thread: extra screen i's place on the Mac desktop (x, y) and its pixels
// as w x h XRGB8888 values; false if the Mac has not put the screen on its desktop
bool extra_screens_capture(int i, int &x, int &y, int &w, int &h, std::vector<uint32_t> &pixels);

#endif

#endif
