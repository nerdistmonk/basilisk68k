/*
 *  video_sdl3.cpp - Video/graphics emulation, SDL 3.x specific stuff
 *
 *  Basilisk II (C) 1997-2008 Christian Bauer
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
 *
 *  You should have received a copy of the GNU General Public License
 *  along with this program; if not, write to the Free Software
 *  Foundation, Inc., 59 Temple Place, Suite 330, Boston, MA  02111-1307  USA
 */

/*
 *  NOTES:
 *    Left-click grabs the mouse and middle-click releases it.
 *    Ctrl-Return toggles fullscreen. The "speedhotkey" pref (default Ctrl-F12) toggles the CPU speed limit.
 *    Ctrl-F9 saves a screenshot of every Mac screen in ~/basilisk-screenshots.
 *
 *  FIXMEs and TODOs:
 *  - Windows requires an extra mouse event to update the actual cursor image?
 *  - Mouse acceleration, there is no API in SDL yet for that
 *  - Gamma tables support is likely to be broken here
 *  - Events processing is bound to the general emulation thread as SDL requires
 *    to PumpEvents() within the same thread as the one that called SetVideoMode().
 *    Besides, there can't seem to be a way to call SetVideoMode() from a child thread.
 *  - Backport hw cursor acceleration to Basilisk II?
 *  - Factor out code
 */

#include "sysdeps.h"

#include "my_sdl.h"

#include <errno.h>
#include <algorithm>
#include <vector>
#include <string>
#include <unordered_map>
#include <math.h>
#include <time.h>
#include <unistd.h>
#include <sys/stat.h>

#include <cpu_emulation.h>
#include "main.h"
#include "adb.h"
#include "macos_util.h"
#include "prefs.h"
#include "user_strings.h"
#include "video.h"
#include "video_defs.h"
#include "video_blit.h"
#include "vm_alloc.h"
#include "cdrom.h"
#include "gamepad_sdl3.h"
#include "gamepad_unix.h"
#include "extra_screens_sdl3.h"
#include "cpu_speed.h"
#include "filewriter.h"

#define DEBUG 0
#include "debug.h"

#define CODE_INVALID -1

// Supported video modes
using std::vector;
static vector<VIDEO_MODE> VideoModes;

// Display types
enum {
	DISPLAY_WINDOW,									// windowed display
	DISPLAY_SCREEN									// fullscreen display
};
static int display_type = DISPLAY_WINDOW;			// See enum above

// Constants
const char KEYCODE_FILE_NAME[] = DATADIR "/keycodes";
const char KEYCODE_FILE_NAME2[] = DATADIR "/basilisk68k_keycodes";


// Global variables
static uint32 frame_skip;							// Prefs items
static int16 mouse_wheel_mode;
static int16 mouse_wheel_lines;
static bool mouse_wheel_reverse;

static uint8 *the_buffer = NULL;					// Mac frame buffer (where MacOS draws into)
static uint8 *the_buffer_copy = NULL;				// Copy of Mac frame buffer (for refreshed modes)
static uint32 the_buffer_size;						// Size of allocated the_buffer

static bool redraw_thread_active = false;			// Flag: Redraw thread installed
static volatile bool redraw_thread_cancel;			// Flag: Cancel Redraw thread
static SDL_Thread *redraw_thread = NULL;			// Redraw thread
static volatile bool thread_stop_req = false;
static volatile bool thread_stop_ack = false;		// Acknowledge for thread_stop_req

static uint8 ctrl_keys_down = 0;					// Holding the Mac's Control key: bit 0 Left Ctrl, bit 1 Right Ctrl (see track_ctrl_key), CLICK_* << 1 a Control-click
static uint8 mac_button_down = 0;					// CLICK_* bits: what holds the Mac's mouse button
static uint8 ctrl_click_pending = 0;				// Control-clicks whose button press waits for the Control key to reach the Mac
static uint8 ctrl_click_release_pending = 0;		// ... and that were already released
static int ctrl_click_wait = 0;						// Refreshes spent waiting, 0 when none waits

// What holds the Mac's mouse button
enum {
	CLICK_LEFT = 1,				// Left button
	CLICK_RIGHT = 2,			// Right button (Control-click)
	CLICK_PAD = 4,				// Gamepad control bound to the mouse button
	CLICK_PAD_CONTROL = 8		// Gamepad control bound to Control-click
};
static bool quit_full_screen = false;				// Flag: full-screen close requested from redraw thread
static bool fullscreen_key_latched = false;			// Flag: last Return key-down was Ctrl-Return, so its key-up toggles fullscreen
static SDL_Keycode speed_hotkey = SDLK_UNKNOWN;		// Function key of the CPU speed limit hotkey
static bool speed_hotkey_esc = false;				// Flag: hotkey modifier is Esc rather than Ctrl
static bool speed_hotkey_latched = false;			// Flag: hotkey key-down was swallowed, so swallow its key-up too
static bool screenshot_key_latched = false;			// Flag: Ctrl-F9 key-down was swallowed, so swallow its key-up too
static bool screenshot_req = false;					// Flag: Ctrl-F9 pressed, take a screenshot at the next VBL


static bool use_keycodes = false;					// Flag: Use keycodes rather than keysyms
static int keycode_table[256];						// SDL scancode -> Mac keycode translation table

// SDL variables
SDL_Window * sdl_window = NULL;				        // Wraps an OS-native window
static SDL_Surface * host_surface = NULL;			// Surface in host-OS display format
static SDL_Surface * guest_surface = NULL;			// Surface in guest-OS display format
static SDL_Renderer * sdl_renderer = NULL;			// Handle to SDL3 renderer
static SDL_ThreadID sdl_renderer_thread_id = 0;		// Thread ID where the SDL_renderer was created, and SDL_renderer ops should run (for compatibility w/ d3d9)
static SDL_Texture * sdl_texture = NULL;			// Handle to a GPU texture, with which to draw guest_surface to
static SDL_Rect sdl_update_video_rect = {0,0,0,0};  // Union of all rects to update, when updating sdl_texture
static SDL_Mutex * sdl_update_video_mutex = NULL;   // Mutex to protect sdl_update_video_rect
static int screen_depth;							// Depth of current screen
static SDL_Palette *sdl_palette = NULL;				// Color palette to be used as CLUT and gamma table
static bool sdl_palette_changed = false;			// Flag: Palette changed, new colors must be set at the next display update
static bool force_full_update = false;				// Flag: next VBL update must treat the whole screen as changed
static bool toggle_fullscreen = false;
static bool did_add_event_watch = false;

static bool mouse_grabbed = false;
static uint8 grab_clicks_consumed = 0;				// Bit (1 << SDL button) set when a press was used to grab/release, so its release is dropped

// Mutex to protect SDL events
static SDL_Mutex *sdl_events_lock = NULL;
#define LOCK_EVENTS SDL_LockMutex(sdl_events_lock)
#define UNLOCK_EVENTS SDL_UnlockMutex(sdl_events_lock)

// Mutex to protect palette
static SDL_Mutex *sdl_palette_lock = NULL;
#define LOCK_PALETTE SDL_LockMutex(sdl_palette_lock)
#define UNLOCK_PALETTE SDL_UnlockMutex(sdl_palette_lock)

// Mutex to protect frame buffer
static SDL_Mutex *frame_buffer_lock = NULL;
#define LOCK_FRAME_BUFFER SDL_LockMutex(frame_buffer_lock)
#define UNLOCK_FRAME_BUFFER SDL_UnlockMutex(frame_buffer_lock)

// Previously set gamma tables
static uint16 last_gamma_red[256];
static uint16 last_gamma_green[256];
static uint16 last_gamma_blue[256];

// Video refresh function
static void VideoRefreshInit(void);
static void (*video_refresh)(void);


// Prototypes
static int redraw_func(void *arg);
static int present_sdl_video();
static bool SDLCALL on_sdl_event_generated(void *userdata, SDL_Event *event);


/*
 *  SDL surface locking glue
 */

#define SDL_VIDEO_LOCK_SURFACE(SURFACE) do {	\
	if (SDL_MUSTLOCK(SURFACE)) {				\
		SDL_LockSurface(SURFACE);				\
	}											\
} while (0)

#define SDL_VIDEO_UNLOCK_SURFACE(SURFACE) do {	\
	if (SDL_MUSTLOCK(SURFACE))					\
		SDL_UnlockSurface(SURFACE);				\
} while (0)


/*
 *  Framebuffer allocation routines
 */

// The frame buffer is mapped once, sized for the largest video mode, and stays at the same
// address until VideoExit(), so the Mac's frame buffer base never changes. A mode switch reuses
// it: remapping a larger buffer at the old address overwrote the JIT translation cache after it.
static void *fb_mapping = VM_MAP_FAILED;
static uint32 fb_mapping_size = 0;

// Frame buffer size for a mode, laid out as in driver_base::init()
static uint32 framebuffer_size(const VIDEO_MODE &mode)
{
	uint32 pitch = VIDEO_MODE_X;
	switch (VIDEO_MODE_DEPTH) {
		case VIDEO_DEPTH_16BIT: pitch <<= 1; break;
		case VIDEO_DEPTH_32BIT: pitch <<= 2; break;
		default: break;
	}
	uint32 aligned_height = (VIDEO_MODE_Y + 15) & ~15;
	uint32 page = getpagesize();
	return ((aligned_height + 2) * pitch + page - 1) & ~(page - 1);
}

static void *vm_acquire_framebuffer(uint32 size)
{
	if (fb_mapping == VM_MAP_FAILED) {
		uint32 max_size = size;
		for (const VIDEO_MODE &mode : VideoModes)
			max_size = std::max(max_size, framebuffer_size(mode));
		fb_mapping = vm_acquire(max_size, VM_MAP_DEFAULT | VM_MAP_32BIT);
		if (fb_mapping == VM_MAP_FAILED)
			return VM_MAP_FAILED;
		fb_mapping_size = max_size;
	}
	if (size > fb_mapping_size) {
		printf("FATAL: Frame buffer of %u bytes does not fit the %u bytes mapped\n", size, fb_mapping_size);
		return VM_MAP_FAILED;
	}
	memset(fb_mapping, 0, size);
	return fb_mapping;
}

// Keeps the mapping for the next mode, readable and writable
static inline void vm_release_framebuffer([[maybe_unused]] void *fb, [[maybe_unused]] uint32 size)
{
	if (fb_mapping != VM_MAP_FAILED)
		vm_protect(fb_mapping, fb_mapping_size, VM_PAGE_READ | VM_PAGE_WRITE);
}

static void free_framebuffer(void)
{
	if (fb_mapping != VM_MAP_FAILED) {
		vm_release(fb_mapping, fb_mapping_size);
		fb_mapping = VM_MAP_FAILED;
		fb_mapping_size = 0;
	}
}

static inline int get_customized_color_depth(int default_depth)
{
	int display_color_depth = PrefsFindInt32("displaycolordepth");

	D(bug("Get displaycolordepth %d\n", display_color_depth));

	if(0 == display_color_depth)
		return default_depth;
	else{
		switch (display_color_depth) {
		case 8:
			return VIDEO_DEPTH_8BIT;
		case 15: case 16:
			return VIDEO_DEPTH_16BIT;
		case 24: case 32:
			return VIDEO_DEPTH_32BIT;
		default:
			return default_depth;
		}
	}
}

/*
 *  monitor_desc subclass for SDL display
 */

class SDL_monitor_desc : public monitor_desc {
public:
	SDL_monitor_desc(const vector<VIDEO_MODE> &available_modes, video_depth default_depth, uint32 default_id) : monitor_desc(available_modes, default_depth, default_id) {}
	~SDL_monitor_desc() {}

	virtual void switch_to_current_mode(void);
	virtual void set_palette(uint8 *pal, int num);
	virtual void set_gamma(uint8 *gamma, int num);

	bool video_open(void);
	void video_close(void);
};


/*
 *  Utility functions
 */

// Map video_mode depth ID to numerical depth value
static int mac_depth_of_video_depth(int video_depth)
{
	int depth = -1;
	switch (video_depth) {
	case VIDEO_DEPTH_1BIT:
		depth = 1;
		break;
	case VIDEO_DEPTH_2BIT:
		depth = 2;
		break;
	case VIDEO_DEPTH_4BIT:
		depth = 4;
		break;
	case VIDEO_DEPTH_8BIT:
		depth = 8;
		break;
	case VIDEO_DEPTH_16BIT:
		depth = 16;
		break;
	case VIDEO_DEPTH_32BIT:
		depth = 32;
		break;
	default:
		abort();
	}
	return depth;
}

// Map video_mode depth ID to SDL screen depth
static int sdl_depth_of_video_depth(int video_depth)
{
	return (video_depth <= VIDEO_DEPTH_8BIT) ? 8 : mac_depth_of_video_depth(video_depth);
}

// Get screen dimensions
static void sdl_display_dimensions(int &width, int &height)
{
	SDL_Rect rect = {};
	SDL_DisplayID displayID = SDL_GetPrimaryDisplay();
	if (displayID) SDL_GetDisplayBounds(displayID, &rect);
	width = rect.w;
	height = rect.h;
}

static inline int sdl_display_width(void)
{
	int width, height;
	sdl_display_dimensions(width, height);
	return width;
}

static inline int sdl_display_height(void)
{
	int width, height;
	sdl_display_dimensions(width, height);
	return height;
}

// Check whether specified mode is available
static bool has_mode([[maybe_unused]] int type, int width, int height, [[maybe_unused]] int depth)
{
	// Filter out out-of-bounds resolutions
	if (width > sdl_display_width() || height > sdl_display_height())
		return false;

	// Whatever size it is, beyond what we've checked, we'll scale to/from as appropriate.
	return true;
}

// Add mode to list of supported modes
static void add_mode(int type, int width, int height, int resolution_id, int bytes_per_row, int depth)
{
	// Filter out unsupported modes
	if (!has_mode(type, width, height, depth))
		return;

	// Fill in VideoMode entry
	VIDEO_MODE mode;
	VIDEO_MODE_X = width;
	VIDEO_MODE_Y = height;
	VIDEO_MODE_RESOLUTION = resolution_id;
	VIDEO_MODE_ROW_BYTES = bytes_per_row;
	VIDEO_MODE_DEPTH = (video_depth)depth;
	VideoModes.push_back(mode);
}

// Set Mac frame layout and base address (uses the_buffer/MacFrameBaseMac)
static void set_mac_frame_buffer(SDL_monitor_desc &monitor, [[maybe_unused]] int depth, [[maybe_unused]] bool native_byte_order)
{
#if !DIRECT_ADDRESSING
	int layout = FLAYOUT_DIRECT;
	if (depth == VIDEO_DEPTH_16BIT)
		layout = (screen_depth == 15) ? FLAYOUT_HOST_555 : FLAYOUT_HOST_565;
	else if (depth == VIDEO_DEPTH_32BIT)
		layout = (screen_depth == 24) ? FLAYOUT_HOST_888 : FLAYOUT_DIRECT;
	if (native_byte_order)
		MacFrameLayout = layout;
	else
		MacFrameLayout = FLAYOUT_DIRECT;
	monitor.set_mac_frame_base(MacFrameBaseMac);

	// Set variables used by UAE memory banking
	const VIDEO_MODE &mode = monitor.get_current_mode();
	MacFrameBaseHost = the_buffer;
	MacFrameSize = VIDEO_MODE_ROW_BYTES * VIDEO_MODE_Y;
	InitFrameBufferMapping();
#else
	monitor.set_mac_frame_base(Host2MacAddr(the_buffer));
#endif
	D(bug("monitor.mac_frame_base = %08x\n", monitor.get_mac_frame_base()));
}

// Set window name and class
static void set_window_name() {
	if (!sdl_window) return;
	const char *title = PrefsFindString("title");
	std::string s = title ? title : GetString(STR_WINDOW_TITLE);
	if (CPUSpeedLimited())
		s += " - CPU limit: " + CPUSpeedDescription();
	if (mouse_grabbed)
		s += GetString(STR_WINDOW_TITLE_GRABBED);
	SDL_SetWindowTitle(sdl_window, s.c_str());
}


/*
 *  Display "driver" classes
 */

class driver_base {
public:
	driver_base(SDL_monitor_desc &m);
	~driver_base();

	void init(); // One-time init
	void set_video_mode(int flags, int pitch);
	void adapt_to_video_mode();

	void update_palette(void);
	void mouse_moved(int x, int y) {
		int ox, oy;
		extra_screens_main_offset(ox, oy);	// Non-zero when the menu bar is on another screen
		ADBMouseMoved(x + ox, y + oy);
	}

	void disable_mouse_accel(void);
	void restore_mouse_accel(void);

	void grab_mouse(void);
	void ungrab_mouse(void);

public:
	SDL_monitor_desc &monitor; // Associated video monitor
	const VIDEO_MODE &mode;    // Video mode handled by the driver

	bool init_ok;	// Initialization succeeded (we can't use exceptions because of -fomit-frame-pointer)
	SDL_Surface *s;	// The surface we draw into
};

static void update_display_static(driver_base *drv);
static void update_display_at_vbl(void);

static driver_base *drv = NULL;	// Pointer to currently used driver object


driver_base::driver_base(SDL_monitor_desc &m)
	: monitor(m), mode(m.get_current_mode()), init_ok(false), s(NULL)
{
	the_buffer = NULL;
	the_buffer_copy = NULL;
}

static void delete_sdl_video_surfaces()
{
	if (sdl_texture) {
		SDL_DestroyTexture(sdl_texture);
		sdl_texture = NULL;
	}
	
	if (host_surface) {
		if (host_surface == guest_surface) {
			guest_surface = NULL;
		}
		
		SDL_DestroySurface(host_surface);
		host_surface = NULL;
	}
	
	if (guest_surface) {
		SDL_DestroySurface(guest_surface);
		guest_surface = NULL;
	}
}

static void delete_sdl_video_window()
{
	if (sdl_renderer) {
		SDL_DestroyRenderer(sdl_renderer);
		sdl_renderer = NULL;
	}
	
	if (sdl_window) {
		SDL_DestroyWindow(sdl_window);
		sdl_window = NULL;
	}
}

static void shutdown_sdl_video()
{
	delete_sdl_video_surfaces();
	delete_sdl_video_window();
}

static float get_mag_rate()
{
	const char *s = PrefsFindString("mag_rate");
	float m;
	if (s == NULL || sscanf(s, "%f", &m) != 1) return 1;
	return m < 1 ? 1 : m > 4 ? 4 : m;
}

static SDL_Surface *init_sdl_video(int width, int height, int depth, Uint32 flags, [[maybe_unused]] int pitch)
{
    if (guest_surface) {
        delete_sdl_video_surfaces();
    }
    
	int window_width = width;
	int window_height = height;
	Uint32 window_flags = SDL_WINDOW_HIGH_PIXEL_DENSITY;
	const int window_flags_to_monitor = SDL_WINDOW_FULLSCREEN;
	
	if (flags & SDL_WINDOW_FULLSCREEN) {
		window_flags |= SDL_WINDOW_FULLSCREEN;
		window_width = sdl_display_width();
		window_height = sdl_display_height();
	}
	
	if (sdl_window) {
		int old_window_width, old_window_height, old_window_flags;
		SDL_GetWindowSize(sdl_window, &old_window_width, &old_window_height);
		old_window_flags = SDL_GetWindowFlags(sdl_window);
		float m = get_mag_rate();
		if (old_window_width != m * window_width ||
			old_window_height != m * window_height ||
			(old_window_flags & window_flags_to_monitor) != (window_flags & window_flags_to_monitor))
		{
			delete_sdl_video_window();
		}
	}
	
	
	if (!sdl_window) {
		float m = get_mag_rate();
		sdl_window = SDL_CreateWindow(
			"",
			m * window_width,
			m * window_height,
			window_flags);
		if (!sdl_window) {
			shutdown_sdl_video();
			return NULL;
		}
		SDL_SyncWindow(sdl_window); // needed for fullscreen
		set_window_name();
	}
	
	// Some SDL events (regarding some native-window events), need processing
	// as they are generated.  SDL has a facility, SDL_AddEventWatch(), which
	// allows events to be processed as they are generated.
	if (!did_add_event_watch) {
		SDL_AddEventWatch(&on_sdl_event_generated, NULL);
		did_add_event_watch = true;
	}

	if (!sdl_renderer) {
		const char *render_driver = PrefsFindString("sdlrender");
		if (render_driver) {
			SDL_SetHint(SDL_HINT_RENDER_DRIVER, render_driver);
		}
		else {
			SDL_SetHint(SDL_HINT_RENDER_DRIVER, "opengl");
	    }

		bool sdl_vsync = PrefsFindBool("sdl_vsync");
		if (sdl_vsync) {
			SDL_SetHint(SDL_HINT_RENDER_VSYNC, "1");
		}

		sdl_renderer = SDL_CreateRenderer(sdl_window, NULL);
		if (!sdl_renderer) {
			fprintf(stderr, "WARNING: Cannot start the %s renderer (%s), trying the others\n",
			        render_driver ? render_driver : "opengl", SDL_GetError());
			SDL_ResetHint(SDL_HINT_RENDER_DRIVER);
			sdl_renderer = SDL_CreateRenderer(sdl_window, NULL);
		}

		if (!sdl_renderer) {
			fprintf(stderr, "ERROR: Cannot start any renderer (%s)\n", SDL_GetError());
			shutdown_sdl_video();
			return NULL;
		}
		sdl_renderer_thread_id = SDL_ThreadID();

		printf("Using SDL_Renderer driver: %s\n", SDL_GetRendererName(sdl_renderer));
	}
    
    if (!sdl_update_video_mutex) {
        sdl_update_video_mutex = SDL_CreateMutex();
    }

	SDL_assert(sdl_texture == NULL);
	sdl_texture = SDL_CreateTexture(sdl_renderer, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, width, height);
    if (!sdl_texture) {
        shutdown_sdl_video();
        return NULL;
    }
	SDL_SetTextureBlendMode(sdl_texture, SDL_BLENDMODE_NONE);

    sdl_update_video_rect.x = 0;
    sdl_update_video_rect.y = 0;
    sdl_update_video_rect.w = 0;
    sdl_update_video_rect.h = 0;

	SDL_assert(guest_surface == NULL);
	SDL_assert(host_surface == NULL);
    switch (depth) {
		case VIDEO_DEPTH_1BIT:
		case VIDEO_DEPTH_2BIT:
		case VIDEO_DEPTH_4BIT:
            guest_surface = SDL_CreateSurface(width, height, SDL_GetPixelFormatForMasks(8, 0, 0, 0, 0));
            break;
		case VIDEO_DEPTH_8BIT:
			guest_surface = SDL_CreateSurfaceFrom(width, height, SDL_GetPixelFormatForMasks(8, 0, 0, 0, 0), the_buffer, pitch);
			break;
		case VIDEO_DEPTH_16BIT:
			guest_surface = SDL_CreateSurface(width, height, SDL_GetPixelFormatForMasks(16, 0xf800, 0x07e0, 0x001f, 0));
			break;
		case VIDEO_DEPTH_32BIT:
			guest_surface = SDL_CreateSurfaceFrom(width, height, SDL_GetPixelFormatForMasks(32, 0xff000000, 0x00ff0000, 0x0000ff00, 0x000000ff), the_buffer, pitch);
			host_surface = guest_surface;
			break;
        default:
            printf("WARNING: An unsupported depth of %d was used\n", depth);
            break;
    }
    if (!guest_surface) {
        shutdown_sdl_video();
        return NULL;
    }

    if (!host_surface) {
		SDL_PropertiesID props = SDL_GetTextureProperties(sdl_texture);
		SDL_PixelFormat texture_format = (SDL_PixelFormat)SDL_GetNumberProperty(props, SDL_PROP_TEXTURE_FORMAT_NUMBER, 0);
        host_surface = SDL_CreateSurface(width, height, texture_format);
        if (!host_surface) {
        	printf("ERROR: Unable to create host SDL_surface: %s\n", SDL_GetError());
            shutdown_sdl_video();
            return NULL;
        }
    }

	if (!SDL_SetRenderLogicalPresentation(sdl_renderer, width, height,
		PrefsFindBool("scale_integer") ? SDL_LOGICAL_PRESENTATION_INTEGER_SCALE : SDL_LOGICAL_PRESENTATION_LETTERBOX)) {
		printf("ERROR: Unable to set SDL rendeer's logical size (to %dx%d): %s\n",
			   width, height, SDL_GetError());
		shutdown_sdl_video();
		return NULL;
	}
	if (PrefsFindBool("scale_nearest"))
		SDL_SetTextureScaleMode(sdl_texture, SDL_SCALEMODE_NEAREST);

    return guest_surface;
}

static int present_sdl_video()
{
	if (SDL_RectEmpty(&sdl_update_video_rect)) return 0;
	
	if (!sdl_renderer || !sdl_texture || !guest_surface) {
		printf("WARNING: A video mode does not appear to have been set.\n");
		return -1;
	}

	// Some systems, such as D3D9, can fail if and when they are used across
	// certain operations.  To address this, only utilize SDL_Renderer in a
	// single thread, preferably the main thread.
	//
	// This was added as part of a fix for https://github.com/DavidLudwig/macemu/issues/21
	// "BasiliskII, Win32: resizing a window does not stretch "
	SDL_assert(SDL_ThreadID() == sdl_renderer_thread_id);

	// Make sure the display's internal (to SDL, possibly the OS) buffer gets
	// cleared.  Not doing so can, if and when letterboxing is applied (whereby
	// colored bars are drawn on the screen's sides to help with aspect-ratio
	// correction), the colored bars can be an unknown color.
	SDL_SetRenderDrawColor(sdl_renderer, 0, 0, 0, 0);	// Use black
	SDL_RenderClear(sdl_renderer);						// Clear the display
	
	// We're about to work with sdl_update_video_rect, so stop other threads from
	// modifying it!
	LOCK_PALETTE;
	SDL_LockMutex(sdl_update_video_mutex);
    // Convert from the guest OS' pixel format, to the host OS' texture, if necessary.
    if (host_surface != guest_surface &&
		host_surface != NULL &&
		guest_surface != NULL)
	{
		SDL_Rect destRect = sdl_update_video_rect;
		int result = SDL_BlitSurface(guest_surface, &sdl_update_video_rect, host_surface, &destRect);
		if (!result) {
			SDL_UnlockMutex(sdl_update_video_mutex);
			UNLOCK_PALETTE;
			return -1;
		}
	}
	UNLOCK_PALETTE; // passed potential deadlock, can unlock palette
	
	// Update the host OS' texture
	uint32_t *dstPixels, *srcPixels = (uint32_t *)((uint8_t *)host_surface->pixels +
		sdl_update_video_rect.y * host_surface->pitch +
		sdl_update_video_rect.x * SDL_GetPixelFormatDetails(host_surface->format)->bytes_per_pixel);
	int dstPitch;
	if (!SDL_LockTexture(sdl_texture, &sdl_update_video_rect, (void **)&dstPixels, &dstPitch)) {
		SDL_UnlockMutex(sdl_update_video_mutex);
		return -1;
	}
	// A 32-bit guest surface is the Mac's big-endian frame buffer
	if (host_surface == guest_surface)
		for (int y = 0; y < sdl_update_video_rect.h; y++) {
			for (int x = 0; x < sdl_update_video_rect.w; x++)
				dstPixels[x] = __builtin_bswap32(srcPixels[x]);
			srcPixels += host_surface->pitch >> 2;
			dstPixels += dstPitch >> 2;
		}
	else
		for (int y = 0; y < sdl_update_video_rect.h; y++) {
			memcpy(dstPixels, srcPixels, sdl_update_video_rect.w << 2);
			srcPixels += host_surface->pitch >> 2;
			dstPixels += dstPitch >> 2;
		}
	SDL_UnlockTexture(sdl_texture);

    // We are done working with pixels in host_surface.  Reset sdl_update_video_rect, then let
    // other threads modify it, as-needed.
    sdl_update_video_rect.x = 0;
    sdl_update_video_rect.y = 0;
    sdl_update_video_rect.w = 0;
    sdl_update_video_rect.h = 0;
    SDL_UnlockMutex(sdl_update_video_mutex);

    // Copy the texture to the display
    if (!SDL_RenderTexture(sdl_renderer, sdl_texture, NULL, NULL)) {
		return -1;
	}
	
    // Update the display
	SDL_RenderPresent(sdl_renderer);
    
    // Indicate success to the caller!
    return 0;
}

void update_sdl_video([[maybe_unused]] SDL_Surface *s, int numrects, SDL_Rect *rects)
{
    // TODO: make sure SDL_Renderer resources get displayed, if and when
    // MacsBug is running (and VideoInterrupt() might not get called)
    
    SDL_LockMutex(sdl_update_video_mutex);
    for (int i = 0; i < numrects; ++i) {
		SDL_GetRectUnion(&sdl_update_video_rect, &rects[i], &sdl_update_video_rect);
    }
    SDL_UnlockMutex(sdl_update_video_mutex);
}

void update_sdl_video(SDL_Surface *s, Sint32 x, Sint32 y, Sint32 w, Sint32 h)
{
    SDL_Rect temp = {x, y, w, h};
    update_sdl_video(s, 1, &temp);
}

void driver_base::set_video_mode(int flags, int pitch)
{
	if ((s = init_sdl_video(VIDEO_MODE_X, VIDEO_MODE_Y, VIDEO_MODE_DEPTH, flags, pitch)) == NULL)
		return;
}

void driver_base::init()
{
	int pitch = VIDEO_MODE_X;
	switch (VIDEO_MODE_DEPTH) {
		case VIDEO_DEPTH_16BIT: pitch <<= 1; break;
		case VIDEO_DEPTH_32BIT: pitch <<= 2; break;
		default: break;
	}

	int aligned_height = (VIDEO_MODE_Y + 15) & ~15;

	// Allocate memory for frame buffer
	the_buffer_size = (aligned_height + 2) * pitch;
	the_buffer_copy = (uint8 *)calloc(1, the_buffer_size);
	the_buffer = (uint8 *)vm_acquire_framebuffer(the_buffer_size);
	D(bug("the_buffer = %p, the_buffer_copy = %p\n", the_buffer, the_buffer_copy));

	set_video_mode(display_type == DISPLAY_SCREEN ? SDL_WINDOW_FULLSCREEN : 0, pitch);

	// Set frame buffer base
	set_mac_frame_buffer(monitor, VIDEO_MODE_DEPTH, true);

	adapt_to_video_mode();
	
	// set default B/W palette
	sdl_palette = SDL_CreatePalette(256);
	sdl_palette->colors[1] = (SDL_Color){ .r = 0, .g = 0, .b = 0, .a = 255 };
	SDL_SetSurfacePalette(s, sdl_palette);

	if (PrefsFindBool("init_grab") && !PrefsFindBool("hardcursor")) grab_mouse();
}

void driver_base::adapt_to_video_mode() {
	// Init blitting routines
	if (!s) return;
	const SDL_PixelFormatDetails *f = SDL_GetPixelFormatDetails(s->format);
	VisualFormat visualFormat;
	visualFormat.depth = sdl_depth_of_video_depth(VIDEO_MODE_DEPTH);
	visualFormat.Rmask = f->Rmask;
	visualFormat.Gmask = f->Gmask;
	visualFormat.Bmask = f->Bmask;
	Screen_blitter_init(visualFormat, true, mac_depth_of_video_depth(VIDEO_MODE_DEPTH));

	// Load gray ramp to 8->16/32 expand map
	if (!IsDirectMode(mode))
		for (int i=0; i<256; i++)
			ExpandMap[i] = SDL_MapRGB(f, NULL, i, i, i);


	bool hardware_cursor = false;
	SDL_LockMutex(sdl_update_video_mutex);
	sdl_update_video_rect.x = 0;
	sdl_update_video_rect.y = 0;
	sdl_update_video_rect.w = VIDEO_MODE_X;
	sdl_update_video_rect.h = VIDEO_MODE_Y;
	SDL_UnlockMutex(sdl_update_video_mutex);
	
	// Hide cursor
	hardware_cursor ? SDL_ShowCursor() : SDL_HideCursor();

	// Set window name/class
	set_window_name();

	// Everything went well
	init_ok = true;
}

driver_base::~driver_base()
{
	ungrab_mouse();
	restore_mouse_accel();

	delete_sdl_video_surfaces();	// This deletes instances of SDL_Surface and SDL_Texture
	shutdown_sdl_video();			// This deletes SDL_Window, SDL_Renderer, in addition to
									// instances of SDL_Surface and SDL_Texture.

	// the_buffer shall always be mapped through vm_acquire_framebuffer()
	if (the_buffer != VM_MAP_FAILED) {
		D(bug(" releasing the_buffer at %p (%d bytes)\n", the_buffer, the_buffer_size));
		vm_release_framebuffer(the_buffer, the_buffer_size);
		the_buffer = NULL;
	}

	// Free frame buffer copy
	if (the_buffer_copy) {
		free(the_buffer_copy);
		the_buffer_copy = NULL;
	}

	SDL_ShowCursor();
}

// Palette has changed
void driver_base::update_palette(void)
{
	const VIDEO_MODE &cur_mode = monitor.get_current_mode();

	if ((int)cur_mode.depth <= VIDEO_DEPTH_8BIT) {
		SDL_SetSurfacePalette(s, sdl_palette);
		SDL_LockMutex(sdl_update_video_mutex);
		sdl_update_video_rect.x = 0;
		sdl_update_video_rect.y = 0;
		sdl_update_video_rect.w = cur_mode.x;
		sdl_update_video_rect.h = cur_mode.y;
		SDL_UnlockMutex(sdl_update_video_mutex);
	}
}

// Disable mouse acceleration
void driver_base::disable_mouse_accel(void)
{
}

// Restore mouse acceleration to original value
void driver_base::restore_mouse_accel(void)
{
}

static void update_mouse_grab()
{
	SDL_SetWindowMouseGrab(sdl_window, mouse_grabbed);
}

// Grab mouse, confine the pointer to the window
void driver_base::grab_mouse(void)
{
	if (!mouse_grabbed) {
		mouse_grabbed = true;
		update_mouse_grab();
		set_window_name();
		disable_mouse_accel();
	}
}

// Ungrab mouse, release the pointer
void driver_base::ungrab_mouse(void)
{
	if (mouse_grabbed) {
		mouse_grabbed = false;
		update_mouse_grab();
		set_window_name();
		restore_mouse_accel();
	}
}

/*
 *  Initialization
 */

// Init keycode translation table
static void keycode_init(void)
{
	bool use_kc = PrefsFindBool("keycodes");
	if (use_kc) {

		// Get keycode file path from preferences
		const char *kc_path = PrefsFindString("keycodefile");

		// Open keycode table
		FILE *f = fopen(kc_path && *kc_path ? kc_path : KEYCODE_FILE_NAME, "r");
		if (f == NULL) f = fopen(KEYCODE_FILE_NAME2, "r");
		if (f == NULL) {
			char str[256];
			snprintf(str, sizeof(str), GetString(STR_KEYCODE_FILE_WARN), kc_path ? kc_path : KEYCODE_FILE_NAME, strerror(errno));
			WarningAlert(str);
			return;
		}

		// Default translation table
		for (int i=0; i<256; i++)
			keycode_table[i] = CODE_INVALID;

		// Read keycodes, one "<SDL scancode> <Mac keycode>" pair per line
		char line[256];
		[[maybe_unused]] int n_keys = 0;	// reported only in DEBUG builds
		while (fgets(line, sizeof(line), f)) {
			int scancode, mac_code;
			if (sscanf(line, "%d %d", &scancode, &mac_code) == 2 && scancode >= 0 && scancode < 256 && mac_code >= 0 && mac_code < 128)
				keycode_table[scancode] = mac_code, n_keys++;
		}

		// Keycode file completely read
		fclose(f);
		use_keycodes = true;

		D(bug("Using SDL scancode keycodes table, %d key mappings\n", n_keys));
	}
}

// Open display for current mode
bool SDL_monitor_desc::video_open(void)
{
	D(bug("video_open()\n"));
#if DEBUG
	const VIDEO_MODE &mode = get_current_mode();
	D(bug("Current video mode:\n"));
	D(bug(" %dx%d (ID %02x), %d bpp\n", VIDEO_MODE_X, VIDEO_MODE_Y, VIDEO_MODE_RESOLUTION, 1 << (VIDEO_MODE_DEPTH & 0x0f)));
#endif

	// Create display driver object of requested type
	drv = new(std::nothrow) driver_base(*this);
	if (drv == NULL)
		return false;
	drv->init();
	if (!drv->init_ok) {
		delete drv;
		drv = NULL;
		return false;
	}

	// Initialize VideoRefresh function
	VideoRefreshInit();

	// Lock down frame buffer
	LOCK_FRAME_BUFFER;

	// Start redraw/input thread
	redraw_thread_cancel = false;
	redraw_thread_active = ((redraw_thread = SDL_CreateThread(redraw_func, "Redraw Thread", NULL)) != NULL);
	if (!redraw_thread_active) {
		printf("FATAL: cannot create redraw thread\n");
		return false;
	}
	return true;
}

bool VideoInit(void)
{

	// Create Mutexes
	if ((sdl_events_lock = SDL_CreateMutex()) == NULL)
		return false;
	if ((sdl_palette_lock = SDL_CreateMutex()) == NULL)
		return false;
	if ((frame_buffer_lock = SDL_CreateMutex()) == NULL)
		return false;

	// Init keycode translation
	keycode_init();

	// Open gamepads already connected
	gamepad_open_connected();

	// Read prefs
	frame_skip = PrefsFindInt32("frameskip");
	mouse_wheel_mode = PrefsFindInt32("mousewheelmode");
	mouse_wheel_lines = PrefsFindInt32("mousewheellines");
	mouse_wheel_reverse = mouse_wheel_lines < 0;
	if (mouse_wheel_reverse) mouse_wheel_lines = -mouse_wheel_lines;

	// CPU speed limit hotkey: "ctrl+f12", "esc+f12", "ctrl+f11", "ctrl+f10" or "none"
	speed_hotkey = SDLK_UNKNOWN;
	{
		const char *hk = PrefsFindString("speedhotkey");
		std::string h = hk ? hk : "ctrl+f12";
		speed_hotkey_esc = h.compare(0, 4, "esc+") == 0;
		std::string key = h.substr(h.find('+') + 1);
		if (h.find('+') != std::string::npos && (speed_hotkey_esc || h.compare(0, 5, "ctrl+") == 0)) {
			if (key == "f12") speed_hotkey = SDLK_F12;
			else if (key == "f11") speed_hotkey = SDLK_F11;
			else if (key == "f10") speed_hotkey = SDLK_F10;
		}
	}

	// Get screen mode from preferences
	const char *mode_str = PrefsFindString("screen");

	// Determine display type and default dimensions
	int default_width = 640, default_height = 480;
	display_type = DISPLAY_WINDOW;
	if (mode_str) {
		if (sscanf(mode_str, "win/%d/%d", &default_width, &default_height) == 2)
			display_type = DISPLAY_WINDOW;
		else if (sscanf(mode_str, "dga/%d/%d", &default_width, &default_height) == 2)
			display_type = DISPLAY_SCREEN;
	}
	if (default_width <= 0)
		default_width = sdl_display_width();
	else if (default_width > sdl_display_width())
		default_width = sdl_display_width();
	if (default_height <= 0)
		default_height = sdl_display_height();
	else if (default_height > sdl_display_height())
		default_height = sdl_display_height();

	// Mac screen depth follows X depth
	screen_depth = 32;
	const SDL_DisplayMode *desktop_mode = SDL_GetDesktopDisplayMode(0);
	if (desktop_mode != NULL) {
		screen_depth = SDL_BITSPERPIXEL(desktop_mode->format);
	}
	int default_depth;
	switch (screen_depth) {
	case 8:
		default_depth = VIDEO_DEPTH_8BIT;
		break;
	case 15: case 16:
		default_depth = VIDEO_DEPTH_16BIT;
		break;
	case 24: case 32:
		default_depth = VIDEO_DEPTH_32BIT;
		break;
	default:
		default_depth =  VIDEO_DEPTH_1BIT;
		break;
	}

	// Initialize list of video modes to try
	struct {
		int w;
		int h;
		int resolution_id;
	}
	video_modes[] = {
		{   -1,   -1, 0x80 },
		{  512,  384, 0x80 },
		{  640,  480, 0x81 },
		{  800,  600, 0x82 },
		{ 1024,  768, 0x83 },
		{ 1152,  870, 0x84 },
		{ 1280, 1024, 0x85 },
		{ 1600, 1200, 0x86 },
		{}
	};
	video_modes[0].w = default_width;
	video_modes[0].h = default_height;

	// Construct list of supported modes
	if (display_type == DISPLAY_WINDOW) {
		for (int i = 0; video_modes[i].w != 0; i++) {
			const int w = video_modes[i].w;
			const int h = video_modes[i].h;
			if (i > 0 && (w >= default_width || h >= default_height))
				continue;
			for (int d = VIDEO_DEPTH_1BIT; d <= default_depth; d++)
				add_mode(display_type, w, h, video_modes[i].resolution_id, TrivialBytesPerRow(w, (video_depth)d), d);
		}
	} else if (display_type == DISPLAY_SCREEN) {
		for (int i = 0; video_modes[i].w != 0; i++) {
			const int w = video_modes[i].w;
			const int h = video_modes[i].h;
			if (i > 0 && (w >= default_width || h >= default_height))
				continue;
			for (int d = VIDEO_DEPTH_1BIT; d <= default_depth; d++)
				add_mode(display_type, w, h, video_modes[i].resolution_id, TrivialBytesPerRow(w, (video_depth)d), d);
		}
	}

	if (VideoModes.empty()) {
		ErrorAlert(STR_NO_VIDEO_MODES_ERR);
		return false;
	}

	// Find requested default mode with specified dimensions
	std::vector<VIDEO_MODE>::const_iterator i, end = VideoModes.end();
	for (i = VideoModes.begin(); i != end; ++i) {
		const VIDEO_MODE & mode = (*i);
		if (VIDEO_MODE_X == (uint32)default_width && VIDEO_MODE_Y == (uint32)default_height && VIDEO_MODE_DEPTH == default_depth)
			break;
	}
	bool found = (i != end);
	if (!found) // not found, use first available mode
		i = VideoModes.begin();
	uint32 default_id;
	{
		const VIDEO_MODE & mode = (*i);
		if (!found)
			default_depth = VIDEO_MODE_DEPTH;
		default_id = VIDEO_MODE_RESOLUTION;
	}

#if DEBUG
	D(bug("Available video modes:\n"));
	for (i = VideoModes.begin(); i != end; ++i) {
		const VIDEO_MODE & mode = (*i);
		int bits = 1 << VIDEO_MODE_DEPTH;
		if (bits == 16)
			bits = 15;
		else if (bits == 32)
			bits = 24;
		D(bug(" %dx%d (ID %02x), %d colors\n", VIDEO_MODE_X, VIDEO_MODE_Y, VIDEO_MODE_RESOLUTION, 1 << bits));
	}
#endif

	int color_depth = get_customized_color_depth(default_depth);

	D(bug("Return get_customized_color_depth %d\n", color_depth));

	// Create SDL_monitor_desc for this (the only) display
	SDL_monitor_desc *monitor = new SDL_monitor_desc(VideoModes, (video_depth)color_depth, default_id);
	VideoMonitors.push_back(monitor);

	// Screens 2 and 3 in their own windows. The pointer moves freely between windows, so never grab it.
	extra_screens_init(default_depth, color_depth, display_type == DISPLAY_SCREEN);
	if (extra_screens_active())
		PrefsReplaceBool("hardcursor", true);

	// Open display
	return monitor->video_open();
}


/*
 *  Deinitialization
 */

// Close display
void SDL_monitor_desc::video_close(void)
{
	D(bug("video_close()\n"));

	// Stop redraw thread
	if (redraw_thread_active) {
		redraw_thread_cancel = true;
		SDL_WaitThread(redraw_thread, NULL);
	}
	redraw_thread_active = false;

	// Unlock frame buffer
	UNLOCK_FRAME_BUFFER;
	D(bug(" frame buffer unlocked\n"));

	// Close display
	delete drv;
	drv = NULL;
}

void VideoExit(void)
{
	// Close displays
	vector<monitor_desc *>::iterator i, end = VideoMonitors.end();
	for (i = VideoMonitors.begin(); i != end; ++i)
		if (SDL_monitor_desc *sm = dynamic_cast<SDL_monitor_desc *>(*i))
			sm->video_close();
	free_framebuffer();
	extra_screens_exit();

	// Destroy SDL video window
	delete_sdl_video_window();

	// Destroy locks
	if (frame_buffer_lock)
		SDL_DestroyMutex(frame_buffer_lock);
	if (sdl_palette_lock)
		SDL_DestroyMutex(sdl_palette_lock);
	if (sdl_events_lock)
		SDL_DestroyMutex(sdl_events_lock);
}


/*
 *  Close down full-screen mode (if bringing up error alerts is unsafe while in full-screen mode)
 */

void VideoQuitFullScreen(void)
{
	D(bug("VideoQuitFullScreen()\n"));
	quit_full_screen = true;
}

static void ApplyGammaRamp() {
// gamma functionarity has been removed from SDL3
}

static void do_toggle_fullscreen(void)
{
	// pause redraw thread
	thread_stop_ack = false;
	thread_stop_req = true;
	while (!thread_stop_ack) ;

	// Apply fullscreen
	if (sdl_window) {
		if (display_type == DISPLAY_SCREEN) {
			display_type = DISPLAY_WINDOW;
			SDL_SetWindowFullscreen(sdl_window, false);
			const VIDEO_MODE &mode = drv->mode;
			float m = get_mag_rate();
			SDL_SetWindowSize(sdl_window, m * VIDEO_MODE_X, m * VIDEO_MODE_Y);
			SDL_SetWindowPosition(sdl_window, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED);
		} else {
			display_type = DISPLAY_SCREEN;
			SDL_SetWindowFullscreen(sdl_window, true);
		}
		SDL_SyncWindow(sdl_window);
	}
	extra_screens_set_fullscreen(display_type == DISPLAY_SCREEN);

	// switch modes
	drv->adapt_to_video_mode();

	// reset the palette
	ApplyGammaRamp();
	drv->update_palette();

	// reset the video refresh handler
	VideoRefreshInit();

	// while SetVideoMode is happening, control key up may be missed
	ADBKeyUp(0x36);
	ctrl_keys_down = 0;
	
	// resume redraw thread
	toggle_fullscreen = false;
	thread_stop_req = false;
}

/*
 *  Mac VBL interrupt
 */

/*
 *  Screenshots (Ctrl-F9): every Mac screen as the Mac sees it, laid out as the
 *  Monitors control panel arranges them, in one PNG file. Gaps between screens
 *  are black. Taken at the VBL on the emulation thread, so a screen mode change
 *  can't happen halfway through.
 */

namespace {
struct screenshot_part {
	int x, y, w, h;					// Place on the Mac desktop and size
	std::vector<uint32_t> pixels;	// XRGB8888
};
}

// A free name in dir: Basilisk68k-<date>-<time>.png, then -2, -3... if taken
static std::string screenshot_path(const char *dir)
{
	char stamp[64];
	time_t now = time(NULL);
	struct tm tm;
	localtime_r(&now, &tm);
	strftime(stamp, sizeof stamp, "Basilisk68k-%Y-%m-%d-%H%M%S", &tm);
	std::string base = std::string(dir) + "/" + stamp;
	std::string path = base + ".png";
	for (int n = 2; access(path.c_str(), F_OK) == 0 && n < 1000; n++)
		path = base + "-" + std::to_string(n) + ".png";
	return path;
}

static void take_screenshot(void)
{
	if (host_surface == NULL || guest_surface == NULL)
		return;

	// The main screen as last presented: host_surface is in the texture's format, except
	// in 32-bit mode, where it is the Mac's big-endian frame buffer (see present_sdl_video)
	std::vector<screenshot_part> parts(1);
	screenshot_part &m = parts[0];
	extra_screens_main_offset(m.x, m.y);
	m.w = host_surface->w;
	m.h = host_surface->h;
	m.pixels.resize((size_t)m.w * m.h);
	if (host_surface == guest_surface) {
		for (int y = 0; y < m.h; y++) {
			const uint32 *src = (const uint32 *)((const uint8 *)host_surface->pixels + (size_t)y * host_surface->pitch);
			for (int x = 0; x < m.w; x++)
				m.pixels[(size_t)y * m.w + x] = __builtin_bswap32(src[x]) & 0xffffff;
		}
	} else {
		SDL_Surface *c = SDL_ConvertSurface(host_surface, SDL_PIXELFORMAT_XRGB8888);
		if (c == NULL) {
			printf("WARNING: Cannot take a screenshot: %s\n", SDL_GetError());
			return;
		}
		for (int y = 0; y < m.h; y++)
			for (int x = 0; x < m.w; x++)
				m.pixels[(size_t)y * m.w + x] = ((const uint32 *)((const uint8 *)c->pixels + (size_t)y * c->pitch))[x] & 0xffffff;
		SDL_DestroySurface(c);
	}

	// Screens 2 and 3
	for (int i = 0; i < extra_screens_active(); i++) {
		screenshot_part p;
		if (extra_screens_capture(i, p.x, p.y, p.w, p.h, p.pixels))
			parts.push_back(std::move(p));
	}

	// One picture covering them all
	int x1 = parts[0].x, y1 = parts[0].y, x2 = x1 + parts[0].w, y2 = y1 + parts[0].h;
	for (const screenshot_part &p : parts) {
		x1 = std::min(x1, p.x);
		y1 = std::min(y1, p.y);
		x2 = std::max(x2, p.x + p.w);
		y2 = std::max(y2, p.y + p.h);
	}
	const int w = x2 - x1, h = y2 - y1;
	std::vector<uint32_t> canvas((size_t)w * h, 0);
	for (const screenshot_part &p : parts)
		for (int y = 0; y < p.h; y++)
			for (int x = 0; x < p.w; x++)
				canvas[(size_t)(p.y - y1 + y) * w + (p.x - x1 + x)] = p.pixels[(size_t)y * p.w + x] & 0xffffff;

	// 256 colors or fewer: a palette image (1 byte a pixel); otherwise RGB (3 bytes a pixel)
	std::unordered_map<uint32_t, int> index;
	std::vector<unsigned char> pal;
	bool indexed = true;
	for (uint32_t v : canvas) {
		if (index.find(v) != index.end())
			continue;
		if (index.size() == 256) {
			indexed = false;
			break;
		}
		index.emplace(v, (int)index.size());
		pal.push_back((unsigned char)(v >> 16));
		pal.push_back((unsigned char)(v >> 8));
		pal.push_back((unsigned char)v);
	}
	const size_t row_bytes = indexed ? (size_t)w : (size_t)w * 3;
	std::vector<unsigned char> rows(row_bytes * h);
	unsigned char *o = rows.data();
	uint32_t last = ~canvas[0];
	int last_index = 0;
	for (uint32_t v : canvas) {
		if (indexed) {
			if (v != last) {
				last = v;
				last_index = index[v];
			}
			*o++ = (unsigned char)last_index;
		} else {
			*o++ = (unsigned char)(v >> 16);
			*o++ = (unsigned char)(v >> 8);
			*o++ = (unsigned char)v;
		}
	}

	// Into ~/basilisk-screenshots, made on the first screenshot
	const char *dir = screenshot_dir();
	if (dir == NULL) {
		printf("WARNING: Cannot save a screenshot: no home folder\n");
		return;
	}
	if (mkdir(dir, 0755) < 0 && errno != EEXIST) {
		printf("WARNING: Cannot make the screenshot folder %s: %s\n", dir, strerror(errno));
		return;
	}
	std::string path = screenshot_path(dir);
	std::string part = path + ".part";
	bool ok = indexed ? fw_write_png(part.c_str(), w, h, 8, 3, pal.data(), (int)pal.size() / 3, rows.data(), row_bytes)
	                  : fw_write_png(part.c_str(), w, h, 8, 2, NULL, 0, rows.data(), row_bytes);
	if (ok && rename(part.c_str(), path.c_str()) == 0)
		printf("Screenshot saved: %s\n", path.c_str());
	else {
		printf("WARNING: Cannot save the screenshot %s: %s\n", path.c_str(), strerror(errno));
		unlink(part.c_str());
	}
}


/*
 *  Execute video VBL routine
 */

void VideoInterrupt(void)
{
	// We must fill in the events queue in the same thread that did call SDL_SetVideoMode()
	SDL_PumpEvents();

	if (toggle_fullscreen)
		do_toggle_fullscreen();

	update_display_at_vbl();
	present_sdl_video();
	extra_screens_vbl();
	if (__atomic_exchange_n(&screenshot_req, false, __ATOMIC_ACQ_REL))
		take_screenshot();

	// Temporarily give up frame buffer lock
	UNLOCK_FRAME_BUFFER;
	LOCK_FRAME_BUFFER;
}


void SDL_monitor_desc::set_palette(uint8 *pal, int num_in)
{
	
	const VIDEO_MODE &mode = get_current_mode();
	
	LOCK_PALETTE;

	// Convert colors to XColor array
	int num_out = 256;
	bool stretch = false;
	
	if (!sdl_palette) {
		sdl_palette = SDL_CreatePalette(num_out);
	}
	
	SDL_Color *p = sdl_palette->colors;
	for (int i=0; i<num_out; i++) {
		int c = (stretch ? (i * num_in) / num_out : i);
		p->r = pal[c*3 + 0] * 0x0101;
		p->g = pal[c*3 + 1] * 0x0101;
		p->b = pal[c*3 + 2] * 0x0101;
		p++;
	}

	// Recalculate pixel color expansion map
	if (!IsDirectMode(mode)) {
		for (int i=0; i<256; i++) {
			int c = i & (num_in-1); // If there are less than 256 colors, we repeat the first entries (this makes color expansion easier)
			ExpandMap[i] = SDL_MapRGB(SDL_GetPixelFormatDetails(drv->s->format), NULL, pal[c*3+0], pal[c*3+1], pal[c*3+2]);
		}

	}

	// Have the new colors set at the next display update
	sdl_palette_changed = true;

	UNLOCK_PALETTE;
}
	
void SDL_monitor_desc::set_gamma(uint8 *gamma, int num_in)
{
	// handle the gamma ramp
		
	if (gamma[0] == 127 && gamma[num_in*3-1] == 127) // solid grey
		return; // ignore

	uint16 red[256];
	uint16 green[256];
	uint16 blue[256];
	
	int repeats = 256 / num_in;
			
	for (int i = 0; i < num_in; i++) {
		for (int j = 0; j < repeats; j++) {
			red[i*repeats + j] = gamma[i*3 + 0] << 8;
			green[i*repeats + j] = gamma[i*3 + 1] << 8;
			blue[i*repeats + j] = gamma[i*3 + 2] << 8;
		}
	}

	// fill remaining entries (if any) with last value
	for (int i = num_in * repeats; i < 256; i++) {
		red[i] = gamma[(num_in - 1) * 3] << 8;
		green[i] = gamma[(num_in - 1) * 3 + 1] << 8;
		blue[i] = gamma[(num_in - 1) * 3 + 2] << 8;
	}
	
	bool changed = (memcmp(red, last_gamma_red, 512) != 0 ||
					memcmp(green, last_gamma_green, 512) != 0 ||
					memcmp(blue, last_gamma_blue, 512) != 0);
	
	if (changed) {
		memcpy(last_gamma_red, red, 512);
		memcpy(last_gamma_green, green, 512);
		memcpy(last_gamma_blue, blue, 512);
		ApplyGammaRamp();
	}

}



void SDL_monitor_desc::switch_to_current_mode(void)
{
	// Close and reopen display
	LOCK_EVENTS;
	video_close();
	video_open();
	UNLOCK_EVENTS;

	if (drv == NULL) {
		ErrorAlert(STR_OPEN_WINDOW_ERR);
		QuitEmulator();
	}
}


/*
 *  Keyboard-related utilify functions
 */

// Left and right Ctrl both map to Mac keycode 0x36. SDL's X11 backend also reports
// Left Ctrl when Right Ctrl is pressed, so only the first Ctrl key down and the
// last Ctrl key up reach the Mac. Returns true if this event should be sent.
static bool track_ctrl_key(SDL_Scancode scancode, bool key_down)
{
	uint8 bit = scancode == SDL_SCANCODE_LCTRL ? 1 : scancode == SDL_SCANCODE_RCTRL ? 2 : 0;
	if (!bit)
		return true;
	uint8 before = ctrl_keys_down;
	if (key_down)
		ctrl_keys_down |= bit;
	else
		ctrl_keys_down &= ~bit;
	return key_down ? before == 0 : (before != 0 && ctrl_keys_down == 0);
}

static int modify_opt_cmd(int code) {
	static bool f, c;
	if (!f) {
		f = true;
		c = PrefsFindBool("swap_opt_cmd");
	}
	if (c) {
		switch (code) {
			case 0x37: return 0x3a;
			case 0x3a: return 0x37;
		}
	}
	return code;
}

/*
 *  Translate key event to Mac keycode, returns CODE_INVALID if no keycode was found
 */

static int event2keycode(SDL_KeyboardEvent const &key)
{
	switch (key.key) {
	case SDLK_A: return 0x00;
	case SDLK_B: return 0x0b;
	case SDLK_C: return 0x08;
	case SDLK_D: return 0x02;
	case SDLK_E: return 0x0e;
	case SDLK_F: return 0x03;
	case SDLK_G: return 0x05;
	case SDLK_H: return 0x04;
	case SDLK_I: return 0x22;
	case SDLK_J: return 0x26;
	case SDLK_K: return 0x28;
	case SDLK_L: return 0x25;
	case SDLK_M: return 0x2e;
	case SDLK_N: return 0x2d;
	case SDLK_O: return 0x1f;
	case SDLK_P: return 0x23;
	case SDLK_Q: return 0x0c;
	case SDLK_R: return 0x0f;
	case SDLK_S: return 0x01;
	case SDLK_T: return 0x11;
	case SDLK_U: return 0x20;
	case SDLK_V: return 0x09;
	case SDLK_W: return 0x0d;
	case SDLK_X: return 0x07;
	case SDLK_Y: return 0x10;
	case SDLK_Z: return 0x06;

	case SDLK_1: case SDLK_EXCLAIM: return 0x12;
	case SDLK_2: case SDLK_AT: return 0x13;
	case SDLK_3: case SDLK_HASH: return 0x14;
	case SDLK_4: case SDLK_DOLLAR: return 0x15;
	case SDLK_5: return 0x17;
	case SDLK_6: return 0x16;
	case SDLK_7: return 0x1a;
	case SDLK_8: return 0x1c;
	case SDLK_9: return 0x19;
	case SDLK_0: return 0x1d;

	case SDLK_GRAVE: case 167: return 0x32;
	case SDLK_MINUS: case SDLK_UNDERSCORE: return 0x1b;
	case SDLK_EQUALS: case SDLK_PLUS: return 0x18;
	case SDLK_LEFTBRACKET: return 0x21;
	case SDLK_RIGHTBRACKET: return 0x1e;
	case SDLK_BACKSLASH: return 0x2a;
	case SDLK_SEMICOLON: case SDLK_COLON: return 0x29;
	case SDLK_APOSTROPHE: case SDLK_DBLAPOSTROPHE: return 0x27;
	case SDLK_COMMA: case SDLK_LESS: return 0x2b;
	case SDLK_PERIOD: case SDLK_GREATER: return 0x2f;
	case SDLK_SLASH: case SDLK_QUESTION: return 0x2c;

	case SDLK_TAB: return 0x30;
	case SDLK_RETURN: return 0x24;
	case SDLK_SPACE: return 0x31;
	case SDLK_BACKSPACE: return 0x33;

	case SDLK_DELETE: return 0x75;
	case SDLK_INSERT: return 0x72;
	case SDLK_HOME: case SDLK_HELP: return 0x73;
	case SDLK_END: return 0x77;
	case SDLK_PAGEUP: return 0x74;
	case SDLK_PAGEDOWN: return 0x79;

	case SDLK_LCTRL: return 0x36;
	case SDLK_RCTRL: return 0x36;
	case SDLK_LSHIFT: return 0x38;
	case SDLK_RSHIFT: return 0x38;
	case SDLK_LALT: case SDLK_RALT: return 0x3a;
	case SDLK_LGUI: case SDLK_RGUI: return 0x37;
	case SDLK_MENU: return 0x32;
	case SDLK_CAPSLOCK: return 0x39;
	case SDLK_NUMLOCKCLEAR: return 0x47;

	case SDLK_UP: return 0x3e;
	case SDLK_DOWN: return 0x3d;
	case SDLK_LEFT: return 0x3b;
	case SDLK_RIGHT: return 0x3c;

	case SDLK_ESCAPE: return 0x35;

	case SDLK_F1: return 0x7a;
	case SDLK_F2: return 0x78;
	case SDLK_F3: return 0x63;
	case SDLK_F4: return 0x76;
	case SDLK_F5: return 0x60;
	case SDLK_F6: return 0x61;
	case SDLK_F7: return 0x62;
	case SDLK_F8: return 0x64;
	case SDLK_F9: return 0x65;
	case SDLK_F10: return 0x6d;
	case SDLK_F11: return 0x67;
	case SDLK_F12: return 0x6f;

	case SDLK_PRINTSCREEN: return 0x69;
	case SDLK_SCROLLLOCK: return 0x6b;
	case SDLK_PAUSE: return 0x71;

	case SDLK_KP_0: return 0x52;
	case SDLK_KP_1: return 0x53;
	case SDLK_KP_2: return 0x54;
	case SDLK_KP_3: return 0x55;
	case SDLK_KP_4: return 0x56;
	case SDLK_KP_5: return 0x57;
	case SDLK_KP_6: return 0x58;
	case SDLK_KP_7: return 0x59;
	case SDLK_KP_8: return 0x5b;
	case SDLK_KP_9: return 0x5c;
	case SDLK_KP_PERIOD: return 0x41;
	case SDLK_KP_PLUS: return 0x45;
	case SDLK_KP_MINUS: return 0x4e;
	case SDLK_KP_MULTIPLY: return 0x43;
	case SDLK_KP_DIVIDE: return 0x4b;
	case SDLK_KP_ENTER: return 0x4c;
	case SDLK_KP_EQUALS: return 0x51;
	}
	D(bug("Unhandled SDL keysym: %d\n", key.key));
	return CODE_INVALID;
}

// Ensure each byte of the_buffer_copy differs from the_buffer to force a full update.
static void invalidate_buffer_copy()
{
	const VIDEO_MODE &mode = VideoMonitors[0]->get_current_mode();
	const int len = VIDEO_MODE_ROW_BYTES * VIDEO_MODE_Y;
	for (int i = 0; i < len; i++)
		the_buffer_copy[i] = !the_buffer[i];
}

static void force_complete_window_refresh()
{
	if (display_type == DISPLAY_WINDOW) {
		// the_buffer_copy belongs to the emulation thread, which updates the display at the Mac VBL
		__atomic_store_n(&force_full_update, true, __ATOMIC_RELEASE);
	}
}

/*
 *  SDL event handling
 */

// possible return codes for SDL-registered event watches
enum {
	EVENT_DROP_FROM_QUEUE = 0,
	EVENT_ADD_TO_QUEUE    = 1
};

// Some events need to be processed in the host-app's main thread, due to
// host-OS requirements.
//
// This function is called by SDL, whenever it generates an SDL_Event.  It has
// the ability to process events, and optionally, to prevent them from being
// added to SDL's event queue (and retrieve-able via SDL_PeepEvents(), etc.)
static bool SDLCALL on_sdl_event_generated([[maybe_unused]] void *userdata, SDL_Event *event)
{
	switch (event->type) {
		case SDL_EVENT_DROP_FILE:
			CDROMDrop(event->drop.data);
			return EVENT_DROP_FROM_QUEUE;
			break;
	}
	
	return EVENT_ADD_TO_QUEUE;
}


// The Mac has one mouse button; several things can hold it (CLICK_* bits)
static void mac_button_press(uint8 bits)
{
	if (mac_button_down == 0)
		ADBMouseDown(0);
	mac_button_down |= bits;
}

static void mac_button_release(uint8 bit)
{
	if (!(mac_button_down & bit))
		return;
	mac_button_down &= ~bit;
	if (mac_button_down == 0)
		ADBMouseUp(0);
}

// A Control-click: the Mac's Control key, then its button. The press is held
// back until the Mac has taken the Control key, because ADBInterrupt()
// handles queued button events before key events.
static void control_click_press(uint8 bit)
{
	if ((mac_button_down | ctrl_click_pending) & bit)
		return;
	if (ctrl_keys_down == 0)
		ADBKeyDown(0x36);
	ctrl_keys_down |= bit << 1;
	ctrl_click_pending |= bit;
	ctrl_click_release_pending &= ~bit;
	if (ctrl_click_wait == 0)
		ctrl_click_wait = 1;
}

static void control_click_release(uint8 bit)
{
	if (ctrl_click_pending & bit) {
		ctrl_click_release_pending |= bit;
		return;
	}
	mac_button_release(bit);
	uint8 before = ctrl_keys_down;
	ctrl_keys_down &= ~(bit << 1);
	if (before != 0 && ctrl_keys_down == 0)
		ADBKeyUp(0x36);
}

static void control_click_flush(void)
{
	if (ctrl_click_wait == 0)
		return;
	// ~10 refreshes at most, in case the Mac isn't taking keys (no ADB yet)
	if (ADBKeysPending() && ++ctrl_click_wait <= 10)
		return;
	ctrl_click_wait = 0;
	uint8 pressed = ctrl_click_pending, released = ctrl_click_release_pending;
	ctrl_click_pending = ctrl_click_release_pending = 0;
	mac_button_press(pressed);
	for (uint8 bit = 1; bit != 0; bit <<= 1)
		if (released & bit)
			control_click_release(bit);
}

// Gamepad controls bound to the mouse button or a Control-click (gamepad_sdl3.cpp)
void video_gamepad_click(int binding, bool down)
{
	if (binding == GAMEPAD_MOUSE_BUTTON) {
		if (down)
			mac_button_press(CLICK_PAD);
		else
			mac_button_release(CLICK_PAD);
	} else if (binding == GAMEPAD_CONTROL_CLICK) {
		if (down)
			control_click_press(CLICK_PAD_CONTROL);
		else
			control_click_release(CLICK_PAD_CONTROL);
	}
}

// The main screen's place on the Mac desktop
void video_main_screen(int &x, int &y, int &w, int &h)
{
	extra_screens_main_offset(x, y);
	w = drv ? (int)drv->mode.x : 0;
	h = drv ? (int)drv->mode.y : 0;
}

// Where the Mac lets the pointer go: its CrsrPin rectangle (every screen on
// the desktop), or the main screen before the Mac has set it
void video_pointer_bounds(int &left, int &top, int &right, int &bottom)
{
	top = (int16)ReadMacInt16(0x834);
	left = (int16)ReadMacInt16(0x836);
	bottom = (int16)ReadMacInt16(0x838);
	right = (int16)ReadMacInt16(0x83a);
	if (right <= left || bottom <= top) {
		int w, h;
		video_main_screen(left, top, w, h);
		right = left + w;
		bottom = top + h;
	}
}

static void handle_events(void)
{
	SDL_Event events[10];

	control_click_flush();
	gamepad_tick();
	const int n_max_events = sizeof(events) / sizeof(events[0]);
	int n_events;

	while ((n_events = SDL_PeepEvents(events, n_max_events, SDL_GETEVENT, SDL_EVENT_FIRST, SDL_EVENT_LAST)) > 0) {
		for (int i = 0; i < n_events; i++) {
			SDL_Event & event = events[i];
			if (extra_screens_handle_event(event, sdl_window))
				continue;

			switch (event.type) {

			// Mouse button
			case SDL_EVENT_MOUSE_BUTTON_DOWN: {
				unsigned int button = event.button.button;
				// Left-click grabs and middle-click releases; these presses are not sent to the guest
				if (button == SDL_BUTTON_LEFT && !mouse_grabbed && !PrefsFindBool("hardcursor")) {
					grab_clicks_consumed |= 1 << button;
					drv->grab_mouse();
					break;
				}
				if (button == SDL_BUTTON_MIDDLE && mouse_grabbed) {
					grab_clicks_consumed |= 1 << button;
					drv->ungrab_mouse();
					break;
				}
				if (button == SDL_BUTTON_LEFT)
					mac_button_press(CLICK_LEFT);
				else if (button == SDL_BUTTON_RIGHT)
					control_click_press(CLICK_RIGHT);
				else if (button == SDL_BUTTON_MIDDLE)
					ADBMouseDown(2);
				break;
			}
			case SDL_EVENT_MOUSE_BUTTON_UP: {
				unsigned int button = event.button.button;
				if (grab_clicks_consumed & (1 << button)) {
					grab_clicks_consumed &= ~(1 << button);
					break;
				}
				if (button == SDL_BUTTON_LEFT)
					mac_button_release(CLICK_LEFT);
				else if (button == SDL_BUTTON_RIGHT)
					control_click_release(CLICK_RIGHT);
				else if (button == SDL_BUTTON_MIDDLE)
					ADBMouseUp(2);
				break;
			}

			// Mouse moved
			case SDL_EVENT_MOUSE_MOTION:
				SDL_ConvertEventToRenderCoordinates(sdl_renderer, &event);
				drv->mouse_moved(event.motion.x, event.motion.y);
				break;

			case SDL_EVENT_MOUSE_WHEEL:
				if (!event.wheel.y) break;
				if (!mouse_wheel_mode) {
					int key = (event.wheel.y < 0) ^ mouse_wheel_reverse ? 0x79 : 0x74;	// Page up/down
					ADBKeyDown(key);
					ADBKeyUp(key);
				}
				else {
					int key = (event.wheel.y < 0) ^ mouse_wheel_reverse ? 0x3d : 0x3e;	// Cursor up/down
					for (int line = 0; line < mouse_wheel_lines; line++) {
						ADBKeyDown(key);
						ADBKeyUp(key);
					}
				}
			break;

			// Keyboard
			case SDL_EVENT_KEY_DOWN: {
				if (event.key.repeat)
					break;
				if (speed_hotkey != SDLK_UNKNOWN && event.key.key == speed_hotkey && (speed_hotkey_esc ?
						SDL_GetKeyboardState(NULL)[SDL_SCANCODE_ESCAPE] : (event.key.mod & SDL_KMOD_CTRL) != 0)) {
					speed_hotkey_latched = true;
					CPUSpeedToggle();
					set_window_name();
					break;
				}
				// Ctrl-F9 takes a screenshot; F9 is not sent to the guest
				if (event.key.key == SDLK_F9 && (event.key.mod & SDL_KMOD_CTRL) != 0) {
					screenshot_key_latched = true;
					__atomic_store_n(&screenshot_req, true, __ATOMIC_RELEASE);
					break;
				}
				// Ctrl-Return toggles fullscreen on key-up, so neither key is sent to the guest
				if (event.key.key == SDLK_RETURN) {
					fullscreen_key_latched = (event.key.mod & SDL_KMOD_CTRL) != 0;
					if (fullscreen_key_latched)
						break;
				}
				int code = CODE_INVALID;
				if (use_keycodes && event.key.scancode < 256)
					code = keycode_table[event.key.scancode];
				if (code == CODE_INVALID)
					code = event2keycode(event.key);
				if (code >= 0) {
					code = modify_opt_cmd(code);
					if (code != 0x39 && (code != 0x36 || track_ctrl_key(event.key.scancode, true)))
						ADBKeyDown(code);
				}
				break;
			}
			case SDL_EVENT_KEY_UP: {
				if (event.key.key == speed_hotkey && speed_hotkey_latched) {
					speed_hotkey_latched = false;
					break;
				}
				if (event.key.key == SDLK_F9 && screenshot_key_latched) {
					screenshot_key_latched = false;
					break;
				}
				if (event.key.key == SDLK_RETURN && fullscreen_key_latched) {
					fullscreen_key_latched = false;
					toggle_fullscreen = true;
					break;
				}
				int code = CODE_INVALID;
				if (use_keycodes && event.key.scancode < 256)
					code = keycode_table[event.key.scancode];
				if (code == CODE_INVALID)
					code = event2keycode(event.key);
				if (code >= 0) {
					code = modify_opt_cmd(code);
					if (code == 0x39)
						(SDL_GetModState() & SDL_KMOD_CAPS ? ADBKeyDown : ADBKeyUp)(code);
					else if (code != 0x36 || track_ctrl_key(event.key.scancode, false))
						ADBKeyUp(code);
				}
				break;
			}
			
			// Gamepad hot-plug, buttons and sticks
			case SDL_EVENT_GAMEPAD_ADDED:
			case SDL_EVENT_GAMEPAD_REMOVED:
			case SDL_EVENT_GAMEPAD_BUTTON_DOWN:
			case SDL_EVENT_GAMEPAD_BUTTON_UP:
			case SDL_EVENT_GAMEPAD_AXIS_MOTION:
				gamepad_handle_event(event);
				break;

			// SDL does not report gamepad releases while the window is in the background
			case SDL_EVENT_WINDOW_FOCUS_LOST:
				gamepad_release_all();
				break;

			case SDL_EVENT_WINDOW_EXPOSED:
				// Hidden parts exposed, force complete refresh of window
				force_complete_window_refresh();
				break;
					
			case SDL_EVENT_WINDOW_RESTORED:
				// Force a complete window refresh when activating, to avoid redraw artifacts otherwise.
				force_complete_window_refresh();
				break;

			// Window "close" widget clicked
			case SDL_EVENT_QUIT:
				if (SDL_GetModState() & (SDL_KMOD_LALT | SDL_KMOD_RALT)) break;
				ADBKeyDown(0x7f);	// Power key
				ADBKeyUp(0x7f);
				break;
			}
		}
	}
}


/*
 *  Window display update
 */

// Static display update (fixed frame rate, but incremental)
static void update_display_static(driver_base *driver)
{
	// Incremental update code
	int wide = 0, high = 0;
	uint32 x1, x2, y1, y2;
	const VIDEO_MODE &mode = driver->mode;
	int bytes_per_row = VIDEO_MODE_ROW_BYTES;
	uint8 *p, *p2;
	uint32 x2_clipped, wide_clipped;

	// Check for first line from top and first line from bottom that have changed
	y1 = 0;
	for (uint32 j = 0; j < VIDEO_MODE_Y; j++) {
		if (memcmp(&the_buffer[j * bytes_per_row], &the_buffer_copy[j * bytes_per_row], bytes_per_row)) {
			y1 = j;
			break;
		}
	}
	y2 = y1 - 1;
	for (uint32 j = VIDEO_MODE_Y; j-- > y1; ) {
		if (memcmp(&the_buffer[j * bytes_per_row], &the_buffer_copy[j * bytes_per_row], bytes_per_row)) {
			y2 = j;
			break;
		}
	}
	high = y2 - y1 + 1;

	// Check for first column from left and first column from right that have changed
	if (high) {
		if ((int)VIDEO_MODE_DEPTH < (int)VIDEO_DEPTH_8BIT) {
			const int src_bytes_per_row = bytes_per_row;
			const int dst_bytes_per_row = driver->s->pitch;
			const int pixels_per_byte = 8/mac_depth_of_video_depth(VIDEO_MODE_DEPTH);

			const uint32 line_len = TrivialBytesPerRow(VIDEO_MODE_X, VIDEO_MODE_DEPTH);
			
			x1 = line_len;
			for (uint32 j = y1; j <= y2; j++) {
				p = &the_buffer[j * bytes_per_row];
				p2 = &the_buffer_copy[j * bytes_per_row];
				for (uint32 i = 0; i < x1; i++) {
					if (*p != *p2) {
						x1 = i;
						break;
					}
					p++; p2++;
				}
			}
			x2 = x1;
			for (uint32 j = y1; j <= y2; j++) {
				p = &the_buffer[j * bytes_per_row];
				p2 = &the_buffer_copy[j * bytes_per_row];
				p += bytes_per_row;
				p2 += bytes_per_row;
				for (uint32 i = line_len; i > x2; i--) {
					p--; p2--;
					if (*p != *p2) {
						x2 = i;
						break;
					}
				}
			}

			x1 *= pixels_per_byte;
			x2 *= pixels_per_byte;
			wide = x2 - x1;
			x2_clipped = x2 > VIDEO_MODE_X? VIDEO_MODE_X : x2;
			wide_clipped = x2_clipped - x1;

			// Update copy of the_buffer
			if (high && wide) {

				// Lock surface, if required
				if (SDL_MUSTLOCK(driver->s))
					SDL_LockSurface(driver->s);

				// Blit to screen surface
				int si = y1 * src_bytes_per_row + (x1 / pixels_per_byte);
				int di = y1 * dst_bytes_per_row + x1;
				for (uint32 j = y1; j <= y2; j++) {
					memcpy(the_buffer_copy + si, the_buffer + si, wide / pixels_per_byte);
					Screen_blit((uint8 *)driver->s->pixels + di, the_buffer + si, wide / pixels_per_byte);
					si += src_bytes_per_row;
					di += dst_bytes_per_row;
				}

				// Unlock surface, if required
				if (SDL_MUSTLOCK(driver->s))
					SDL_UnlockSurface(driver->s);

				// Refresh display
				update_sdl_video(driver->s, x1, y1, wide_clipped, high);
			}

		} else {
			const int bytes_per_pixel = VIDEO_MODE_ROW_BYTES / VIDEO_MODE_X;
			const int dst_bytes_per_row = driver->s->pitch;

			x1 = VIDEO_MODE_X;
			for (uint32 j = y1; j <= y2; j++) {
				p = &the_buffer[j * bytes_per_row];
				p2 = &the_buffer_copy[j * bytes_per_row];
				for (uint32 i = 0; i < x1 * bytes_per_pixel; i++) {
					if (*p != *p2) {
						x1 = i / bytes_per_pixel;
						break;
					}
					p++; p2++;
				}
			}
			x2 = x1;
			for (uint32 j = y1; j <= y2; j++) {
				p = &the_buffer[j * bytes_per_row];
				p2 = &the_buffer_copy[j * bytes_per_row];
				p += bytes_per_row;
				p2 += bytes_per_row;
				for (uint32 i = VIDEO_MODE_X * bytes_per_pixel; i > x2 * bytes_per_pixel; i--) {
					p--;
					p2--;
					if (*p != *p2) {
						x2 = i / bytes_per_pixel;
						break;
					}
				}
			}
			wide = x2 - x1;

			// Update copy of the_buffer
			if (high && wide) {

				// Lock surface, if required
				if (SDL_MUSTLOCK(driver->s))
					SDL_LockSurface(driver->s);

				// Blit to screen surface
				for (uint32 j = y1; j <= y2; j++) {
					uint32 i = j * bytes_per_row + x1 * bytes_per_pixel;
					int dst_i = j * dst_bytes_per_row + x1 * bytes_per_pixel;
					memcpy(the_buffer_copy + i, the_buffer + i, bytes_per_pixel * wide);
					Screen_blit((uint8 *)driver->s->pixels + dst_i, the_buffer + i, bytes_per_pixel * wide);
				}

				// Unlock surface, if required
				if (SDL_MUSTLOCK(driver->s))
					SDL_UnlockSurface(driver->s);

				// Refresh display
				update_sdl_video(driver->s, x1, y1, wide, high);
			}
		}
	}
}

// Static display update (fixed frame rate, bounding boxes based)
// XXX use NQD bounding boxes to help detect dirty areas?
static void update_display_static_bbox(driver_base *driver)
{
	const VIDEO_MODE &mode = driver->mode;
	bool blit = (int)VIDEO_MODE_DEPTH == VIDEO_DEPTH_16BIT;

	// Allocate bounding boxes for SDL_UpdateRects()
	const uint32 N_PIXELS = 64;
	const uint32 n_x_boxes = (VIDEO_MODE_X + N_PIXELS - 1) / N_PIXELS;
	const uint32 n_y_boxes = (VIDEO_MODE_Y + N_PIXELS - 1) / N_PIXELS;
	SDL_Rect *boxes = (SDL_Rect *)alloca(sizeof(SDL_Rect) * n_x_boxes * n_y_boxes);
	uint32 nr_boxes = 0;

	// Lock surface, if required
	if (SDL_MUSTLOCK(driver->s))
		SDL_LockSurface(driver->s);

	// Update the surface from Mac screen
	const uint32 bytes_per_row = VIDEO_MODE_ROW_BYTES;
	const uint32 bytes_per_pixel = bytes_per_row / VIDEO_MODE_X;
	const uint32 dst_bytes_per_row = driver->s->pitch;
	for (uint32 y = 0; y < VIDEO_MODE_Y; y += N_PIXELS) {
		uint32 h = N_PIXELS;
		if (h > VIDEO_MODE_Y - y)
			h = VIDEO_MODE_Y - y;
		for (uint32 x = 0; x < VIDEO_MODE_X; x += N_PIXELS) {
			uint32 w = N_PIXELS;
			if (w > VIDEO_MODE_X - x)
				w = VIDEO_MODE_X - x;
			const int xs = w * bytes_per_pixel;
			const int xb = x * bytes_per_pixel;
			bool dirty = false;
			for (uint32 j = y; j < (y + h); j++) {
				const uint32 yb = j * bytes_per_row;
				const uint32 dst_yb = j * dst_bytes_per_row;
				if (memcmp(&the_buffer[yb + xb], &the_buffer_copy[yb + xb], xs) != 0) {
					memcpy(&the_buffer_copy[yb + xb], &the_buffer[yb + xb], xs);
					if (blit) Screen_blit((uint8 *)driver->s->pixels + dst_yb + xb, the_buffer + yb + xb, xs);
					dirty = true;
				}
			}
			if (dirty) {
				boxes[nr_boxes].x = x;
				boxes[nr_boxes].y = y;
				boxes[nr_boxes].w = w;
				boxes[nr_boxes].h = h;
				nr_boxes++;
			}
		}
	}

	// Unlock surface, if required
	if (SDL_MUSTLOCK(driver->s))
		SDL_UnlockSurface(driver->s);

	// Refresh display
	if (nr_boxes)
		update_sdl_video(driver->s, nr_boxes, boxes);
}


// We suggest the compiler to inline the next two functions so that it
// may specialise the code according to the current screen depth and
// display type. A clever compiler would do that job by itself though...

static inline void possibly_quit_dga_mode()
{
	// Quit full-screen mode if requested (something terrible has happened and we
	// want to give control back to the user)
	if (quit_full_screen) {
		quit_full_screen = false;
		delete drv;
		drv = NULL;
	}
}

static inline void possibly_ungrab_mouse()
{
	// Ungrab mouse if requested (something terrible has happened and we
	// want to give control back to the user)
	if (quit_full_screen) {
		quit_full_screen = false;
		if (drv)
			drv->ungrab_mouse();
	}
}

static inline void handle_palette_changes(void)
{
	LOCK_PALETTE;

	if (sdl_palette_changed) {
		sdl_palette_changed = false;
		drv->update_palette();
	}

	UNLOCK_PALETTE;
}

static void video_refresh_window_static(void);

static void video_refresh_dga(void)
{
	// Quit full-screen mode if requested
	possibly_quit_dga_mode();
	video_refresh_window_static();
}


static void video_refresh_window_static(void)
{
	// Ungrab mouse if requested
	possibly_ungrab_mouse();

	// The display itself is updated at the Mac VBL, see update_display_at_vbl()
}

// Find what the Mac changed and mark it for presenting. Runs on the emulation thread at the
// Mac VBL, just before present_sdl_video(), so every presented frame matches the Mac frame
// buffer at that VBL. When this ran on the redraw thread's own clock, frames were repeated, skipped
// or mixed whenever the two clocks drifted past each other.
static void update_display_at_vbl(void)
{
	if (drv == NULL)
		return;

	static uint32 tick_counter = 0;
	if (++tick_counter < frame_skip)
		return;
	tick_counter = 0;

	// Apply a new palette in the same frame as the pixels drawn for it
	handle_palette_changes();

	if (__atomic_exchange_n(&force_full_update, false, __ATOMIC_ACQ_REL))
		invalidate_buffer_copy();

	const VIDEO_MODE &mode = drv->mode;
	if ((int)VIDEO_MODE_DEPTH >= VIDEO_DEPTH_8BIT)
		update_display_static_bbox(drv);
	else
		update_display_static(drv);
}


/*
 *  Thread for screen refresh, input handling etc.
 */

static void VideoRefreshInit(void)
{
	// TODO: set up specialised 8bpp VideoRefresh handlers ?
	if (display_type == DISPLAY_SCREEN) {
		video_refresh = video_refresh_dga;
	}
	else {
		video_refresh = video_refresh_window_static;
	}
}

static inline void do_video_refresh(void)
{
	// Handle SDL events
	handle_events();

	// Update display
	video_refresh();
}

// This function is called on non-threaded platforms from a timer interrupt
void VideoRefresh(void)
{
	// We need to check redraw_thread_active to inhibit refreshed during
	// mode changes on non-threaded platforms
	if (!redraw_thread_active)
		return;

	// Process pending events and update display
	do_video_refresh();
}

const int VIDEO_REFRESH_HZ = 60;
const int VIDEO_REFRESH_DELAY = 1000000 / VIDEO_REFRESH_HZ;

static int redraw_func([[maybe_unused]] void *arg)
{
	uint64 start = GetTicks_usec();
	[[maybe_unused]] int64 ticks = 0;	// reported only in DEBUG builds
	uint64 next = start + VIDEO_REFRESH_DELAY;

	while (!redraw_thread_cancel) {

		// Wait
		next += VIDEO_REFRESH_DELAY;
		int32 delay = int32(next - GetTicks_usec());
		if (delay > 0)
			Delay_usec(delay);
		else if (delay < -VIDEO_REFRESH_DELAY)
			next = GetTicks_usec();
		ticks++;

		// Pause if requested (during video mode switches)
		if (thread_stop_req) {
			thread_stop_ack = true;
			continue;
		}

		// Process pending events and update display
		do_video_refresh();
	}

#if DEBUG
	uint64 end = GetTicks_usec();
	D(bug("%ld refreshes in %lu usec = %f refreshes/sec\n", ticks, end - start, ticks * 1000000.0 / (end - start)));
#endif
	return 0;
}
