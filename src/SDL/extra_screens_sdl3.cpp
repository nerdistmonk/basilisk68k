/*
 *  extra_screens_sdl3.cpp - Mac screens 2 and 3, each in its own window
 *
 *  Basilisk68k (C) nerdistmonk (R.Shaklfrd) and Claude
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation; either version 2 of the License, or
 *  (at your option) any later version.
 *
 *  This program is distributed in the hope that it will be useful,
 *  but WITHOUT ANY WARRANTY; without even the implied warranty of
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *  GNU General Public License for more details.
 */

/*
 *  NOTES:
 *    The settings window opens a test-pattern window for each extra screen, so
 *    the user can put it on a host monitor before starting. The emulator keeps
 *    those windows, which keeps their place on Wayland, where a program cannot
 *    position its windows. A screen sized 0 x 0 takes the size of the host
 *    monitor its window is on at startup.
 *
 *    The Mac draws each extra screen into its own frame buffer. It is converted
 *    to the window at the Mac VBL on the emulation thread, which owns the
 *    renderers. Events arrive on the redraw thread, which only passes on mouse
 *    positions and sets flags.
 */

#include "sysdeps.h"

#include <algorithm>
#include <cmath>
#include <stdio.h>
#include <string.h>
#include <string>
#include <unistd.h>

#include "my_sdl.h"
#include "prefs.h"
#include "extra_screens_sdl3.h"

#ifndef STANDALONE_GUI
#include <vector>
#include <cpu_emulation.h>
#include "main.h"
#include "adb.h"
#include "macos_util.h"
#include "video.h"
#include "vm_alloc.h"
#endif

#define DEBUG 0
#include "debug.h"

static const int MAX_EXTRA = 2;	// Screens 2 and 3

#ifndef STANDALONE_GUI
class extra_monitor;
#endif

struct extra_screen {
	SDL_Window *win;
	SDL_Renderer *ren;
	int req_w, req_h;		// Window size last asked for
	bool full;				// Fullscreen asked for
	int win_x, win_y;		// Windowed position, kept while fullscreen
	bool have_win_pos;
#ifndef STANDALONE_GUI
	extra_monitor *mon;
	uint8 *buf;				// Mac frame buffer
	uint32 buf_size;
	uint8 *copy;			// Frame buffer as last drawn
	SDL_Texture *tex;
	int tex_w, tex_h;
	uint32 pal[256];		// ARGB for indexed modes
	bool pattern;			// Still showing the test pattern (the Mac has not taken the screen yet)
	bool listed;			// The Mac has a GDevice for the screen
	bool full_redraw;		// Emulation thread
	bool redraw_req;		// Set by the redraw thread
	uint32 offset;			// Global Mac position of the top-left corner, x << 16 | y
#endif
};

static const char *const size_prefs[MAX_EXTRA] = { "screen2", "screen3" };
static const char *const pos_prefs[MAX_EXTRA] = { "screen2pos", "screen3pos" };

int extra_screens_monitors_pref(void)
{
#if EXTRA_SCREENS_SUPPORTED
	int n = PrefsFindInt32("monitors");
	return n < 1 ? 1 : n > 1 + MAX_EXTRA ? 1 + MAX_EXTRA : n;
#else
	return 1;
#endif
}

#if EXTRA_SCREENS_SUPPORTED

static extra_screen screens[MAX_EXTRA];

/*
 *  Shared helpers
 */

// Size from the screen2/screen3 pref, 0 = size of the host monitor
static void pref_size(int i, int &w, int &h)
{
	w = 640;
	h = 480;
	const char *s = PrefsFindString(size_prefs[i]);
	if (s && sscanf(s, "%d/%d", &w, &h) != 2)
		w = h = 0;
}

// Saved desktop position, if it is on a host monitor now
static bool pref_pos(int i, int &x, int &y)
{
	const char *s = PrefsFindString(pos_prefs[i]);
	if (s == NULL || sscanf(s, "%d/%d", &x, &y) != 2)
		return false;
	SDL_Point p = { x, y };
	return SDL_GetDisplayForPoint(&p) != 0;
}

static SDL_Rect display_bounds(SDL_DisplayID d)
{
	SDL_Rect b = { 0, 0, 640, 480 };
	if (d == 0)
		d = SDL_GetPrimaryDisplay();
	if (d)
		SDL_GetDisplayBounds(d, &b);
	return b;
}

// Mac screen size on a host monitor: 0 or too large takes the monitor's size
static void screen_size(int i, SDL_DisplayID d, int &w, int &h)
{
	SDL_Rect b = display_bounds(d);
	pref_size(i, w, h);
	if (w <= 0 || w > b.w)
		w = b.w;
	if (h <= 0 || h > b.h)
		h = b.h;
}

// The display the window will be created on
static SDL_DisplayID start_display(int i)
{
	int x, y;
	if (pref_pos(i, x, y)) {
		SDL_Point p = { x, y };
		return SDL_GetDisplayForPoint(&p);
	}
	return SDL_GetPrimaryDisplay();
}

static bool is_wayland(void)
{
	const char *d = SDL_GetCurrentVideoDriver();
	return d && strcmp(d, "wayland") == 0;
}

static SDL_Window *create_window(int i, int w, int h, SDL_WindowFlags flags)
{
	char title[64];
	snprintf(title, sizeof title, "Basilisk68k - Screen %d", i + 2);
	int x = SDL_WINDOWPOS_UNDEFINED, y = SDL_WINDOWPOS_UNDEFINED;
	if (pref_pos(i, x, y) && is_wayland()) {
		// Wayland ignores positions; this still chooses the monitor for fullscreen
		SDL_Point p = { x, y };
		x = y = SDL_WINDOWPOS_UNDEFINED_DISPLAY(SDL_GetDisplayForPoint(&p));
	}
	SDL_PropertiesID props = SDL_CreateProperties();
	SDL_SetStringProperty(props, SDL_PROP_WINDOW_CREATE_TITLE_STRING, title);
	SDL_SetNumberProperty(props, SDL_PROP_WINDOW_CREATE_X_NUMBER, x);
	SDL_SetNumberProperty(props, SDL_PROP_WINDOW_CREATE_Y_NUMBER, y);
	SDL_SetNumberProperty(props, SDL_PROP_WINDOW_CREATE_WIDTH_NUMBER, w);
	SDL_SetNumberProperty(props, SDL_PROP_WINDOW_CREATE_HEIGHT_NUMBER, h);
	SDL_SetNumberProperty(props, SDL_PROP_WINDOW_CREATE_FLAGS_NUMBER, flags);
	SDL_Window *win = SDL_CreateWindowWithProperties(props);
	SDL_DestroyProperties(props);
	if (win == NULL)
		printf("WARNING: Cannot create the window for screen %d: %s\n", i + 2, SDL_GetError());
	return win;
}

// Renderer driver the emulator uses
static const char *render_driver(void)
{
	const char *s = PrefsFindString("sdlrender");
	return s ? s : "opengl";
}

static SDL_Renderer *create_renderer(SDL_Window *win)
{
	SDL_Renderer *ren = SDL_CreateRenderer(win, render_driver());
	if (ren == NULL)
		ren = SDL_CreateRenderer(win, NULL);
	if (ren)
		SDL_SetRenderVSync(ren, 0);	// Presented from the emulation thread, which must not wait
	return ren;
}

static void store_position(int i)
{
	SDL_Window *win = screens[i].win;
	if (win == NULL)
		return;
	int x = 0, y = 0;
	// Wayland reports a fullscreen window at its monitor's origin, which is what's worth keeping
	if (screens[i].full && screens[i].have_win_pos && !is_wayland()) {
		x = screens[i].win_x;
		y = screens[i].win_y;
	} else
		SDL_GetWindowPosition(win, &x, &y);
	SDL_Rect b = display_bounds(SDL_GetDisplayForWindow(win));
	SDL_Point p = { x, y };
	if (!SDL_PointInRect(&p, &b)) {
		// Not a real position (Wayland): remember the monitor
		x = b.x;
		y = b.y;
	}
	char s[64];
	snprintf(s, sizeof s, "%d/%d", x, y);
	PrefsReplaceString(pos_prefs[i], s);
}

static void close_window(int i)
{
	extra_screen &s = screens[i];
	if (s.ren)
		SDL_DestroyRenderer(s.ren);
	if (s.win)
		SDL_DestroyWindow(s.win);
	s.ren = NULL;
	s.win = NULL;
	s.req_w = s.req_h = 0;
	s.full = s.have_win_pos = false;
}

// Grey test pattern with a border, the screen number and its size, in the
// renderer's logical coordinates
static void draw_pattern(SDL_Renderer *ren, int i, int mac_w, int mac_h)
{
	int w = 0, h = 0;
	SDL_RendererLogicalPresentation mode;
	SDL_GetRenderLogicalPresentation(ren, &w, &h, &mode);
	if (w == 0 || h == 0)
		SDL_GetCurrentRenderOutputSize(ren, &w, &h);
	if (w <= 0 || h <= 0)
		return;

	SDL_SetRenderScale(ren, 1, 1);
	SDL_SetRenderDrawColor(ren, 0, 0, 0, 255);
	SDL_RenderClear(ren);
	SDL_SetRenderDrawColor(ren, 0x80, 0x80, 0x80, 255);
	SDL_FRect r = { 0, 0, (float)w, (float)h };
	SDL_RenderFillRect(ren, &r);

	SDL_SetRenderDrawColor(ren, 255, 255, 255, 255);
	float t = (float)std::max(2, std::min(w, h) / 120);
	SDL_FRect edges[4] = {
		{ 0, 0, (float)w, t }, { 0, h - t, (float)w, t },
		{ 0, 0, t, (float)h }, { w - t, 0, t, (float)h } };
	SDL_RenderFillRects(ren, edges, 4);

	// The debug font is 8 x 8 pixels
	char digit[2] = { (char)('2' + i), 0 };
	float big = std::max(1.0f, std::min(w, h) / 2.0f / 8.0f);
	SDL_SetRenderScale(ren, big, big);
	SDL_RenderDebugText(ren, (w / big - 8) / 2, (h / big - 8) / 2 - 1, digit);

	char text[64];
	snprintf(text, sizeof text, "%d x %d", mac_w, mac_h);
	float small = std::max(1.0f, std::floor(std::min(w, h) / 240.0f));
	SDL_SetRenderScale(ren, small, small);
	SDL_RenderDebugText(ren, (w / small - 8.0f * strlen(text)) / 2, (h * 0.85f) / small, text);
	SDL_SetRenderScale(ren, 1, 1);
}

/*
 *  Settings window
 */

void extra_screens_preview(int count)
{
	for (int i = 0; i < MAX_EXTRA; i++) {
		extra_screen &s = screens[i];
		if (i + 2 > count) {
			if (s.win) {
				store_position(i);
				close_window(i);
			}
			continue;
		}

		// A preview window is the Mac screen's shape, small enough to leave room for the settings
		SDL_DisplayID d = s.win ? SDL_GetDisplayForWindow(s.win) : start_display(i);
		SDL_Rect b = display_bounds(d);
		int mac_w, mac_h;
		screen_size(i, d, mac_w, mac_h);
		float fit = std::min(1.0f, std::min(b.w * 0.4f / mac_w, b.h * 0.4f / mac_h));
		int w = std::max(64, (int)(mac_w * fit)), h = std::max(48, (int)(mac_h * fit));

		if (s.win == NULL) {
			SDL_Window *focus = SDL_GetKeyboardFocus();
			s.win = create_window(i, w, h, SDL_WINDOW_HIGH_PIXEL_DENSITY);
			if (s.win == NULL)
				continue;
			if (focus)
				SDL_RaiseWindow(focus);
			s.ren = create_renderer(s.win);
			if (s.ren == NULL) {
				printf("WARNING: Cannot create a renderer for screen %d: %s\n", i + 2, SDL_GetError());
				close_window(i);
				continue;
			}
			s.req_w = w;
			s.req_h = h;
		} else if (w != s.req_w || h != s.req_h) {
			SDL_SetWindowSize(s.win, w, h);
			s.req_w = w;
			s.req_h = h;
		}
		draw_pattern(s.ren, i, mac_w, mac_h);
		SDL_RenderPresent(s.ren);
	}
}

void extra_screens_store_positions(void)
{
	for (int i = 0; i < MAX_EXTRA; i++)
		store_position(i);
}

void extra_screens_preview_close(void)
{
	for (int i = 0; i < MAX_EXTRA; i++)
		close_window(i);
}

#else

void extra_screens_preview(int) {}
void extra_screens_store_positions(void) {}
void extra_screens_preview_close(void) {}

#endif

#ifndef STANDALONE_GUI

/*
 *  Emulator
 */

#if EXTRA_SCREENS_SUPPORTED

static int active;					// Extra screens running
static int frame_skip = 1;
static float mag = 1;
static bool scale_integer, scale_nearest;
static uint32 main_offset;			// Main screen's global position, x << 16 | y

static void make_texture(extra_screen &s, int w, int h);

class extra_monitor : public monitor_desc {
public:
	extra_monitor(int index, const std::vector<video_mode> &mode_list, video_depth depth, uint32 id)
		: monitor_desc(mode_list, depth, id), i(index) {}
	virtual void switch_to_current_mode(void);
	virtual void set_palette(uint8 *pal, int num);
	virtual void set_gamma(uint8 *, int) {}
private:
	int i;
};

// Emulation thread, from the Mac video driver
void extra_monitor::switch_to_current_mode(void)
{
	extra_screen &s = screens[i];
	const video_mode &mode = get_current_mode();
	memset(s.buf, 0, s.buf_size);
	set_mac_frame_base(Host2MacAddr(s.buf));
	if ((int)mode.x != s.tex_w || (int)mode.y != s.tex_h) {
		make_texture(s, mode.x, mode.y);
		if (!s.full)
			SDL_SetWindowSize(s.win, mag * mode.x, mag * mode.y);
	}
	s.full_redraw = true;
	D(bug("screen %d: %ux%u depth %d\n", i + 2, mode.x, mode.y, (int)mode.depth));
}

void extra_monitor::set_palette(uint8 *pal, int num)
{
	extra_screen &s = screens[i];
	if (num < 1)
		return;
	for (int c = 0; c < 256; c++) {
		const uint8 *p = pal + (c % num) * 3;
		s.pal[c] = 0xff000000 | p[0] << 16 | p[1] << 8 | p[2];
	}
	s.full_redraw = true;
}

static void make_texture(extra_screen &s, int w, int h)
{
	if (s.tex)
		SDL_DestroyTexture(s.tex);
	s.tex = SDL_CreateTexture(s.ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, w, h);
	s.tex_w = w;
	s.tex_h = h;
	if (s.tex == NULL) {
		printf("WARNING: Cannot create a texture for an extra screen: %s\n", SDL_GetError());
		return;
	}
	SDL_SetTextureBlendMode(s.tex, SDL_BLENDMODE_NONE);
	if (scale_nearest)
		SDL_SetTextureScaleMode(s.tex, SDL_SCALEMODE_NEAREST);
	SDL_SetRenderLogicalPresentation(s.ren, w, h,
		scale_integer ? SDL_LOGICAL_PRESENTATION_INTEGER_SCALE : SDL_LOGICAL_PRESENTATION_LETTERBOX);
}

// Window size fitting on its monitor, moved onto it where the system allows
static void fit_on_display(SDL_Window *win)
{
	if (is_wayland())
		return;
	int x, y, w, h;
	SDL_GetWindowPosition(win, &x, &y);
	SDL_GetWindowSize(win, &w, &h);
	SDL_Rect b = display_bounds(SDL_GetDisplayForWindow(win));
	int nx = std::max(b.x, std::min(x, b.x + b.w - w));
	int ny = std::max(b.y, std::min(y, b.y + b.h - h));
	if (nx != x || ny != y)
		SDL_SetWindowPosition(win, nx, ny);
}

// d: the monitor to fill; 0 for the one the window is on
static void extra_screen_fullscreen(int i, bool fullscreen, SDL_DisplayID d = 0)
{
	extra_screen &s = screens[i];
	bool is_full = s.full;
	s.full = fullscreen;
	if (fullscreen && !is_full) {
		s.have_win_pos = SDL_GetWindowPosition(s.win, &s.win_x, &s.win_y);
		if (is_wayland()) {
			// Without a position SDL lets the compositor choose the monitor (the focused one)
			if (d == 0)
				d = SDL_GetDisplayForWindow(s.win);
			SDL_SetWindowPosition(s.win, SDL_WINDOWPOS_CENTERED_DISPLAY(d), SDL_WINDOWPOS_CENTERED_DISPLAY(d));
		}
	}
	SDL_SetWindowFullscreen(s.win, fullscreen);
	SDL_SyncWindow(s.win);
	if (!fullscreen && is_full) {
		// As the main window does: back to the Mac screen's size, where it was
		SDL_SetWindowSize(s.win, mag * s.tex_w, mag * s.tex_h);
		if (s.have_win_pos && !is_wayland())
			SDL_SetWindowPosition(s.win, s.win_x, s.win_y);
		SDL_SyncWindow(s.win);
	}
}

static bool open_screen(int i, int max_depth, int depth, bool fullscreen)
{
	extra_screen &s = screens[i];
	SDL_DisplayID d = s.win ? SDL_GetDisplayForWindow(s.win) : start_display(i);
	int w, h;
	screen_size(i, d, w, h);

	if (s.win == NULL) {
		s.win = create_window(i, mag * w, mag * h, SDL_WINDOW_HIGH_PIXEL_DENSITY);
		if (s.win == NULL)
			return false;
	} else {
		SDL_SetWindowSize(s.win, mag * w, mag * h);
		SDL_SyncWindow(s.win);
		fit_on_display(s.win);
	}
	if (s.ren && strcmp(SDL_GetRendererName(s.ren), render_driver()) != 0) {
		SDL_DestroyRenderer(s.ren);
		s.ren = NULL;
	}
	if (s.ren == NULL && (s.ren = create_renderer(s.win)) == NULL) {
		printf("WARNING: Cannot create a renderer for screen %d: %s\n", i + 2, SDL_GetError());
		return false;
	}
	make_texture(s, w, h);
	if (s.tex == NULL)
		return false;

	// The chosen size and the standard sizes smaller in both directions, as for the main screen
	static const struct { int w, h; } sizes[] = {
		{ 512, 384 }, { 640, 480 }, { 800, 600 }, { 1024, 768 }, { 1152, 870 }, { 1280, 1024 }, { 1600, 1200 } };
	std::vector<video_mode> modes;
	uint32 id = 0x80;
	for (int k = -1; k < (int)(sizeof(sizes) / sizeof(sizes[0])); k++) {
		int mw = k < 0 ? w : sizes[k].w, mh = k < 0 ? h : sizes[k].h;
		if (k >= 0 && (mw >= w || mh >= h))
			continue;
		for (int dep = VDEPTH_1BIT; dep <= max_depth; dep++) {
			video_mode m;
			m.x = mw;
			m.y = mh;
			m.resolution_id = id;
			m.depth = (video_depth)dep;
			m.bytes_per_row = TrivialBytesPerRow(mw, (video_depth)dep);
			m.user_data = 0;
			modes.push_back(m);
		}
		id++;
	}

	// The largest mode is the first one
	uint32 page = getpagesize();
	s.buf_size = (TrivialBytesPerRow(w, (video_depth)max_depth) * (h + 2) + page - 1) & ~(page - 1);
	s.buf = (uint8 *)vm_acquire(s.buf_size, VM_MAP_DEFAULT | VM_MAP_32BIT);
	if (s.buf == VM_MAP_FAILED) {
		s.buf = NULL;
		printf("WARNING: Cannot allocate the frame buffer for screen %d\n", i + 2);
		return false;
	}
	memset(s.buf, 0, s.buf_size);
	s.copy = (uint8 *)calloc(1, s.buf_size);
	if (s.copy == NULL)
		return false;

	if (depth > max_depth)
		depth = max_depth;
	s.mon = new extra_monitor(i, modes, (video_depth)depth, 0x80);
	s.mon->set_mac_frame_base(Host2MacAddr(s.buf));
	for (int c = 0; c < 256; c++)
		s.pal[c] = c & 1 ? 0xff000000 : 0xffffffff;
	s.pattern = true;
	s.listed = false;
	s.full_redraw = true;
	s.offset = 0;
	VideoMonitors.push_back(s.mon);

	if (fullscreen)
		extra_screen_fullscreen(i, true, d);	// Not yet shown, so SDL can't tell its monitor
	draw_pattern(s.ren, i, w, h);
	SDL_RenderPresent(s.ren);
	printf("Screen %d: %d x %d\n", i + 2, w, h);
	return true;
}

static void close_screen(int i)
{
	extra_screen &s = screens[i];
	if (s.mon) {
		for (auto it = VideoMonitors.begin(); it != VideoMonitors.end(); ++it) {
			if (*it == s.mon) {
				VideoMonitors.erase(it);
				break;
			}
		}
		delete s.mon;
		s.mon = NULL;
	}
	if (s.tex)
		SDL_DestroyTexture(s.tex);
	s.tex = NULL;
	s.tex_w = s.tex_h = 0;
	close_window(i);
	if (s.buf)
		vm_release(s.buf, s.buf_size);
	s.buf = NULL;
	free(s.copy);
	s.copy = NULL;
}

void extra_screens_init(int max_depth, int depth, bool fullscreen)
{
	int n = extra_screens_monitors_pref() - 1;
	frame_skip = std::max(1, (int)PrefsFindInt32("frameskip"));
	scale_integer = PrefsFindBool("scale_integer");
	scale_nearest = PrefsFindBool("scale_nearest");
	mag = 1;
	const char *m = PrefsFindString("mag_rate");
	if (m && sscanf(m, "%f", &mag) == 1)
		mag = mag < 1 ? 1 : mag > 4 ? 4 : mag;
	else
		mag = 1;

	// Screen 3 needs screen 2, so stop at the first that fails
	active = 0;
	for (int i = 0; i < MAX_EXTRA; i++) {
		if (i < n && active == i && open_screen(i, max_depth, depth, fullscreen))
			active++;
		else
			close_screen(i);
	}
}

void extra_screens_exit(void)
{
	if (active) {
		static const char *const names[MAX_EXTRA + 1][MAX_EXTRA + 1] = {
			{ NULL }, { "screen2pos", NULL }, { "screen2pos", "screen3pos", NULL } };
		for (int i = 0; i < active; i++)
			store_position(i);
		SavePrefsItems(names[active]);
	}
	for (int i = 0; i < MAX_EXTRA; i++)
		close_screen(i);
	active = 0;
}

int extra_screens_active(void)
{
	return active;
}

/*
 *  Places of the screens on the Mac desktop
 */

// A Mac address in RAM; in 24-bit mode, master pointers carry flags in the high byte
static uint32 mac_ptr(uint32 a)
{
	if (a >= RAMSize)
		a &= 0x00ffffff;
	return (a != 0 && a < RAMSize && !(a & 1)) ? a : 0;
}

static uint32 deref(uint32 handle)
{
	handle = mac_ptr(handle);
	return handle ? mac_ptr(ReadMacInt32(handle)) : 0;
}

// Reads each GDevice's rectangle and matches it to a screen through its driver's slot ID
static void update_offsets(void)
{
	uint32 utable = mac_ptr(ReadMacInt32(0x11c));	// UTableBase
	int units = (int16)ReadMacInt16(0x1d2);		// UnitNtryCnt
	if (utable == 0 || units <= 0)
		return;
	uint32 gdh = ReadMacInt32(0x8a8);			// DeviceList
	for (int guard = 0; guard < 16; guard++) {
		uint32 gd = deref(gdh);
		if (gd == 0)
			break;
		int16 ref = ReadMacInt16(gd);			// gdRefNum
		int unit = ~ref;
		if (ref < 0 && unit < units) {
			uint32 dce = deref(ReadMacInt32(utable + 4 * unit));
			if (dce) {
				uint8 slot_id = ReadMacInt8(dce + dCtlSlotId);
				uint32 off = (uint16)ReadMacInt16(gd + 36) << 16 | (uint16)ReadMacInt16(gd + 34);	// gdRect left, top
				if (slot_id == VideoMonitors[0]->get_slot_id())
					__atomic_store_n(&main_offset, off, __ATOMIC_RELAXED);
				for (int i = 0; i < active; i++) {
					if (slot_id == screens[i].mon->get_slot_id()) {
						__atomic_store_n(&screens[i].offset, off, __ATOMIC_RELAXED);
						screens[i].listed = true;
					}
				}
			}
		}
		gdh = ReadMacInt32(gd + 30);			// gdNextGD
	}
}

static void unpack_offset(uint32 off, int &x, int &y)
{
	x = (int16)(off >> 16);
	y = (int16)(off & 0xffff);
}

void extra_screens_main_offset(int &x, int &y)
{
	unpack_offset(active ? __atomic_load_n(&main_offset, __ATOMIC_RELAXED) : 0, x, y);
}

/*
 *  Drawing
 */

static void convert_row(const extra_screen &s, const video_mode &mode, const uint8 *src, uint32 *dst)
{
	const int w = mode.x;
	switch (mode.depth) {
		case VDEPTH_1BIT:
		case VDEPTH_2BIT:
		case VDEPTH_4BIT:
		case VDEPTH_8BIT: {
			const int bits = 1 << mode.depth;
			const int mask = (1 << bits) - 1;
			for (int x = 0; x < w; x++) {
				int bit = x * bits;
				int v = (src[bit >> 3] >> (8 - bits - (bit & 7))) & mask;
				dst[x] = s.pal[v];
			}
			break;
		}
		case VDEPTH_16BIT:
			for (int x = 0; x < w; x++) {
				int v = src[2 * x] << 8 | src[2 * x + 1];
				int r = (v >> 10) & 31, g = (v >> 5) & 31, b = v & 31;
				dst[x] = 0xff000000 | (r << 3 | r >> 2) << 16 | (g << 3 | g >> 2) << 8 | (b << 3 | b >> 2);
			}
			break;
		case VDEPTH_32BIT:
			for (int x = 0; x < w; x++)
				dst[x] = 0xff000000 | src[4 * x + 1] << 16 | src[4 * x + 2] << 8 | src[4 * x + 3];
			break;
	}
}

static void refresh_screen(int i)
{
	extra_screen &s = screens[i];
	const video_mode &mode = s.mon->get_current_mode();
	const uint32 row_bytes = mode.bytes_per_row;
	const uint32 len = row_bytes * mode.y;
	bool full = s.full_redraw || __atomic_exchange_n(&s.redraw_req, false, __ATOMIC_ACQ_REL);
	s.full_redraw = false;

	// The test pattern stays until the Mac uses the screen (a white 8-bit screen is all zeros)
	if (s.pattern) {
		uint32 k = 0;
		while (!s.listed && k < len && s.buf[k] == 0)
			k++;
		if (k == len) {
			if (full) {
				draw_pattern(s.ren, i, mode.x, mode.y);
				SDL_RenderPresent(s.ren);
			}
			return;
		}
		s.pattern = false;
		full = true;
	}

	int y1 = 0, y2 = mode.y - 1;
	if (!full) {
		while (y1 < (int)mode.y && memcmp(s.buf + y1 * row_bytes, s.copy + y1 * row_bytes, row_bytes) == 0)
			y1++;
		if (y1 == (int)mode.y)
			return;
		while (y2 > y1 && memcmp(s.buf + y2 * row_bytes, s.copy + y2 * row_bytes, row_bytes) == 0)
			y2--;
	}
	memcpy(s.copy + y1 * row_bytes, s.buf + y1 * row_bytes, (y2 - y1 + 1) * row_bytes);

	SDL_Rect r = { 0, y1, (int)mode.x, y2 - y1 + 1 };
	void *pixels;
	int pitch;
	if (s.tex == NULL || !SDL_LockTexture(s.tex, &r, &pixels, &pitch))
		return;
	for (int y = y1; y <= y2; y++)
		convert_row(s, mode, s.copy + y * row_bytes, (uint32 *)((uint8 *)pixels + (y - y1) * pitch));
	SDL_UnlockTexture(s.tex);

	SDL_SetRenderDrawColor(s.ren, 0, 0, 0, 255);
	SDL_RenderClear(s.ren);
	SDL_RenderTexture(s.ren, s.tex, NULL, NULL);
	SDL_RenderPresent(s.ren);
}

bool extra_screens_capture(int i, int &x, int &y, int &w, int &h, std::vector<uint32_t> &pixels)
{
	if (i < 0 || i >= active || !screens[i].listed)
		return false;
	const extra_screen &s = screens[i];
	const video_mode &mode = s.mon->get_current_mode();
	unpack_offset(__atomic_load_n(&s.offset, __ATOMIC_RELAXED), x, y);
	w = mode.x;
	h = mode.y;
	pixels.resize((size_t)w * h);
	for (int row = 0; row < h; row++)
		convert_row(s, mode, s.buf + (size_t)row * mode.bytes_per_row, &pixels[(size_t)row * w]);
	return true;
}

void extra_screens_vbl(void)
{
	if (active == 0)
		return;
	update_offsets();

	static int tick;
	if (++tick < frame_skip)
		return;
	tick = 0;
	for (int i = 0; i < active && i < MAX_EXTRA; i++)
		refresh_screen(i);
}

void extra_screens_set_fullscreen(bool fullscreen)
{
	for (int i = 0; i < active; i++) {
		extra_screen_fullscreen(i, fullscreen);
		screens[i].full_redraw = true;
	}
}

/*
 *  Events (redraw thread)
 */

static int screen_of_window(SDL_WindowID id)
{
	for (int i = 0; i < active; i++) {
		if (SDL_GetWindowID(screens[i].win) == id)
			return i;
	}
	return -1;
}

// Wayland gives no window positions, but a fullscreen window is at its monitor's corner
static bool position_known(SDL_Window *w)
{
	return !is_wayland() || (SDL_GetWindowFlags(w) & SDL_WINDOW_FULLSCREEN);
}

static bool window_contains(SDL_Window *w, int x, int y)
{
	int wx, wy, ww, wh;
	if (!w || !position_known(w) || !SDL_GetWindowPosition(w, &wx, &wy) || !SDL_GetWindowSize(w, &ww, &wh))
		return false;
	return x >= wx && y >= wy && x < wx + ww && y < wy + wh;
}

static void move_on_screen(int i, SDL_Event &e)
{
	SDL_ConvertEventToRenderCoordinates(screens[i].ren, &e);
	int ox, oy;
	unpack_offset(__atomic_load_n(&screens[i].offset, __ATOMIC_RELAXED), ox, oy);
	ADBMouseMoved((int)e.motion.x + ox, (int)e.motion.y + oy);
}

bool extra_screens_handle_event(SDL_Event &event, SDL_Window *main_win)
{
	if (active == 0)
		return false;
	switch (event.type) {
		case SDL_EVENT_MOUSE_MOTION: {
			int i = screen_of_window(event.motion.windowID);
			SDL_Window *src = SDL_GetWindowFromID(event.motion.windowID);
			if (i < 0 && src != main_win)
				return false;
			int ww = 0, wh = 0, wx, wy;
			SDL_GetWindowSize(src, &ww, &wh);
			float x = event.motion.x, y = event.motion.y;
			// A drag keeps sending motion to the window it started in. Find the emulator window
			// under the pointer; with none (or no window positions) the pointer carries on across
			// the Mac desktop from this screen, as the Monitors control panel arranges it
			if ((x < 0 || y < 0 || x >= ww || y >= wh) && position_known(src) && SDL_GetWindowPosition(src, &wx, &wy)) {
				int gx = wx + (int)SDL_floorf(x), gy = wy + (int)SDL_floorf(y);
				for (int j = 0; j < active; j++) {
					if (j != i && window_contains(screens[j].win, gx, gy)) {
						SDL_Window *w = screens[j].win;
						SDL_GetWindowPosition(w, &wx, &wy);
						SDL_Event e = event;
						e.motion.windowID = SDL_GetWindowID(w);
						e.motion.x = (float)(gx - wx) + (x - SDL_floorf(x));
						e.motion.y = (float)(gy - wy) + (y - SDL_floorf(y));
						move_on_screen(j, e);
						return true;
					}
				}
				if (i >= 0 && window_contains(main_win, gx, gy)) {
					SDL_GetWindowPosition(main_win, &wx, &wy);
					event.motion.windowID = SDL_GetWindowID(main_win);
					event.motion.x = (float)(gx - wx) + (x - SDL_floorf(x));
					event.motion.y = (float)(gy - wy) + (y - SDL_floorf(y));
					return false;
				}
			}
			if (i < 0)
				return false;
			SDL_Event e = event;
			move_on_screen(i, e);
			return true;
		}
		case SDL_EVENT_WINDOW_EXPOSED:
		case SDL_EVENT_WINDOW_RESTORED:
		case SDL_EVENT_WINDOW_RESIZED: {
			int i = screen_of_window(event.window.windowID);
			if (i < 0)
				return false;
			__atomic_store_n(&screens[i].redraw_req, true, __ATOMIC_RELEASE);
			return true;
		}
		case SDL_EVENT_WINDOW_CLOSE_REQUESTED:
			// With several windows open, closing one sends no SDL_EVENT_QUIT; act as the main window does
			if (!(SDL_GetModState() & (SDL_KMOD_LALT | SDL_KMOD_RALT))) {
				ADBKeyDown(0x7f);	// Power key
				ADBKeyUp(0x7f);
			}
			return true;
	}
	return false;
}

#else

void extra_screens_init(int, int, bool) {}
void extra_screens_exit(void) {}
int extra_screens_active(void) { return 0; }
void extra_screens_vbl(void) {}
bool extra_screens_handle_event(SDL_Event &, SDL_Window *) { return false; }
void extra_screens_main_offset(int &x, int &y) { x = y = 0; }
void extra_screens_set_fullscreen(bool) {}
bool extra_screens_capture(int, int &, int &, int &, int &, std::vector<uint32_t> &) { return false; }

#endif

#endif
