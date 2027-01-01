/*
 *  gamepad_unix.cpp - Gamepad controls, default layout and binding storage
 *
 *  Basilisk68k (C) nerdistmonk (R.Shaklfrd) and Claude
 */

#include "sysdeps.h"
#include <limits.h>
#include <stdio.h>
#include <string.h>
#include <string>
#include <unistd.h>
#include "my_sdl.h"
#include "prefs.h"
#include "gamepad_unix.h"

extern std::string xdg_config_dir;	// Set by LoadPrefs() in prefs_unix.cpp

#define GAMEPAD_PREF "gamepad"
#define GAMEPAD_DB_FILE_NAME "/gamecontrollerdb.txt"

// Default keys are the arrow keys for the D-pad and Space, Return, Z and X for the face buttons
const gamepad_control_t gamepad_controls[] = {
	{ "south",     "Bottom face button (A)", SDL_GAMEPAD_BUTTON_SOUTH,          -1, 0,  49 },
	{ "east",      "Right face button (B)",  SDL_GAMEPAD_BUTTON_EAST,           -1, 0,  36 },
	{ "west",      "Left face button (X)",   SDL_GAMEPAD_BUTTON_WEST,           -1, 0,   6 },
	{ "north",     "Top face button (Y)",    SDL_GAMEPAD_BUTTON_NORTH,          -1, 0,   7 },
	{ "back",      "Back / Select",          SDL_GAMEPAD_BUTTON_BACK,           -1, 0, GAMEPAD_NO_KEY },
	{ "guide",     "Guide",                  SDL_GAMEPAD_BUTTON_GUIDE,          -1, 0, GAMEPAD_NO_KEY },
	{ "start",     "Start",                  SDL_GAMEPAD_BUTTON_START,          -1, 0, GAMEPAD_NO_KEY },
	{ "lstick",    "Left stick button",      SDL_GAMEPAD_BUTTON_LEFT_STICK,     -1, 0, GAMEPAD_NO_KEY },
	{ "rstick",    "Right stick button",     SDL_GAMEPAD_BUTTON_RIGHT_STICK,    -1, 0, GAMEPAD_NO_KEY },
	{ "lshoulder", "Left shoulder",          SDL_GAMEPAD_BUTTON_LEFT_SHOULDER,  -1, 0, GAMEPAD_NO_KEY },
	{ "rshoulder", "Right shoulder",         SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER, -1, 0, GAMEPAD_NO_KEY },
	{ "dpup",      "D-pad up",               SDL_GAMEPAD_BUTTON_DPAD_UP,        -1, 0, 62 },
	{ "dpdown",    "D-pad down",             SDL_GAMEPAD_BUTTON_DPAD_DOWN,      -1, 0, 61 },
	{ "dpleft",    "D-pad left",             SDL_GAMEPAD_BUTTON_DPAD_LEFT,      -1, 0, 59 },
	{ "dpright",   "D-pad right",            SDL_GAMEPAD_BUTTON_DPAD_RIGHT,     -1, 0, 60 },
	{ "misc1",     "Misc 1",                 SDL_GAMEPAD_BUTTON_MISC1,          -1, 0, GAMEPAD_NO_KEY },
	{ "rpaddle1",  "Right paddle 1",         SDL_GAMEPAD_BUTTON_RIGHT_PADDLE1,  -1, 0, GAMEPAD_NO_KEY },
	{ "lpaddle1",  "Left paddle 1",          SDL_GAMEPAD_BUTTON_LEFT_PADDLE1,   -1, 0, GAMEPAD_NO_KEY },
	{ "rpaddle2",  "Right paddle 2",         SDL_GAMEPAD_BUTTON_RIGHT_PADDLE2,  -1, 0, GAMEPAD_NO_KEY },
	{ "lpaddle2",  "Left paddle 2",          SDL_GAMEPAD_BUTTON_LEFT_PADDLE2,   -1, 0, GAMEPAD_NO_KEY },
	{ "touchpad",  "Touchpad",               SDL_GAMEPAD_BUTTON_TOUCHPAD,       -1, 0, GAMEPAD_NO_KEY },
	{ "misc2",     "Misc 2",                 SDL_GAMEPAD_BUTTON_MISC2,          -1, 0, GAMEPAD_NO_KEY },
	{ "misc3",     "Misc 3",                 SDL_GAMEPAD_BUTTON_MISC3,          -1, 0, GAMEPAD_NO_KEY },
	{ "misc4",     "Misc 4",                 SDL_GAMEPAD_BUTTON_MISC4,          -1, 0, GAMEPAD_NO_KEY },
	{ "misc5",     "Misc 5",                 SDL_GAMEPAD_BUTTON_MISC5,          -1, 0, GAMEPAD_NO_KEY },
	{ "misc6",     "Misc 6",                 SDL_GAMEPAD_BUTTON_MISC6,          -1, 0, GAMEPAD_NO_KEY },
	{ "leftx_neg",  "Left stick left",       -1, SDL_GAMEPAD_AXIS_LEFTX,        -1, GAMEPAD_NO_KEY },
	{ "leftx_pos",  "Left stick right",      -1, SDL_GAMEPAD_AXIS_LEFTX,         1, GAMEPAD_NO_KEY },
	{ "lefty_neg",  "Left stick up",         -1, SDL_GAMEPAD_AXIS_LEFTY,        -1, GAMEPAD_NO_KEY },
	{ "lefty_pos",  "Left stick down",       -1, SDL_GAMEPAD_AXIS_LEFTY,         1, GAMEPAD_NO_KEY },
	{ "rightx_neg", "Right stick left",      -1, SDL_GAMEPAD_AXIS_RIGHTX,       -1, GAMEPAD_NO_KEY },
	{ "rightx_pos", "Right stick right",     -1, SDL_GAMEPAD_AXIS_RIGHTX,        1, GAMEPAD_NO_KEY },
	{ "righty_neg", "Right stick up",        -1, SDL_GAMEPAD_AXIS_RIGHTY,       -1, GAMEPAD_NO_KEY },
	{ "righty_pos", "Right stick down",      -1, SDL_GAMEPAD_AXIS_RIGHTY,        1, GAMEPAD_NO_KEY },
	{ "ltrigger",   "Left trigger",          -1, SDL_GAMEPAD_AXIS_LEFT_TRIGGER,  1, GAMEPAD_NO_KEY },
	{ "rtrigger",   "Right trigger",         -1, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER, 1, GAMEPAD_NO_KEY },
};
static_assert(sizeof gamepad_controls / sizeof gamepad_controls[0] == GAMEPAD_CONTROL_COUNT,
              "gamepad_controls must list every control");

// Index of the control with this id, or -1
static int find_control(const char *id)
{
	for (int c = 0; c < GAMEPAD_CONTROL_COUNT; c++)
		if (!strcmp(gamepad_controls[c].id, id))
			return c;
	return -1;
}

// Parses a prefs entry. Returns false unless the entry belongs to the given GUID.
static bool entry_for_guid(const char *entry, const char *guid, int *control, int *code)
{
	char entry_guid[64], id[64];
	if (sscanf(entry, "%63s %63s %d", entry_guid, id, code) != 3 || strcmp(entry_guid, guid) != 0)
		return false;
	*control = find_control(id);
	return true;
}

void gamepad_get_bindings(const char *guid, int codes[GAMEPAD_CONTROL_COUNT])
{
	for (int c = 0; c < GAMEPAD_CONTROL_COUNT; c++)
		codes[c] = gamepad_controls[c].default_key;

	bool saved = false;
	for (int i = 0; ; i++) {
		const char *entry = PrefsFindString(GAMEPAD_PREF, i);
		if (entry == NULL)
			break;
		int control, code;
		if (!entry_for_guid(entry, guid, &control, &code))
			continue;
		if (!saved) {
			// The first saved entry replaces the defaults, so unlisted controls stay unbound
			saved = true;
			for (int c = 0; c < GAMEPAD_CONTROL_COUNT; c++)
				codes[c] = GAMEPAD_NO_KEY;
		}
		if (control >= 0 && code >= 0 && code <= GAMEPAD_CONTROL_CLICK)
			codes[control] = code;
	}
}

void gamepad_set_bindings(const char *guid, const int codes[GAMEPAD_CONTROL_COUNT])
{
	// Remove this controller's entries, last first so the remaining indexes stay valid
	int n = 0;
	while (PrefsFindString(GAMEPAD_PREF, n) != NULL)
		n++;
	for (int i = n - 1; i >= 0; i--) {
		int control, code;
		if (entry_for_guid(PrefsFindString(GAMEPAD_PREF, i), guid, &control, &code))
			PrefsRemoveItem(GAMEPAD_PREF, i);
	}

	char entry[128];
	for (int c = 0; c < GAMEPAD_CONTROL_COUNT; c++) {
		snprintf(entry, sizeof entry, "%s %s %d", guid, gamepad_controls[c].id, codes[c]);
		PrefsAddString(GAMEPAD_PREF, entry);
	}
}

int gamepad_pointer_source(void)
{
	const char *s = PrefsFindString("gamepadpointer");
	if (s == NULL)
		return GAMEPAD_POINTER_NONE;
	if (!strcmp(s, "leftstick"))
		return GAMEPAD_POINTER_LEFT_STICK;
	if (!strcmp(s, "rightstick"))
		return GAMEPAD_POINTER_RIGHT_STICK;
	if (!strcmp(s, "dpad"))
		return GAMEPAD_POINTER_DPAD;
	return GAMEPAD_POINTER_NONE;
}

bool gamepad_moves_pointer(int control, int source)
{
	const gamepad_control_t &c = gamepad_controls[control];
	switch (source) {
		case GAMEPAD_POINTER_LEFT_STICK:
			return c.axis == SDL_GAMEPAD_AXIS_LEFTX || c.axis == SDL_GAMEPAD_AXIS_LEFTY;
		case GAMEPAD_POINTER_RIGHT_STICK:
			return c.axis == SDL_GAMEPAD_AXIS_RIGHTX || c.axis == SDL_GAMEPAD_AXIS_RIGHTY;
		case GAMEPAD_POINTER_DPAD:
			return c.button == SDL_GAMEPAD_BUTTON_DPAD_UP || c.button == SDL_GAMEPAD_BUTTON_DPAD_DOWN ||
			       c.button == SDL_GAMEPAD_BUTTON_DPAD_LEFT || c.button == SDL_GAMEPAD_BUTTON_DPAD_RIGHT;
		default:
			return false;
	}
}

// Directory of the running executable, or "" if it cannot be read
static std::string executable_dir(void)
{
	char path[PATH_MAX];
	ssize_t n = readlink("/proc/self/exe", path, sizeof path - 1);
	if (n <= 0)
		return "";
	path[n] = 0;
	char *slash = strrchr(path, '/');
	if (slash == NULL)
		return "";
	*slash = 0;
	return path;
}

static bool add_database(const std::string &path)
{
	return !path.empty() && SDL_AddGamepadMappingsFromFile(path.c_str()) >= 0;
}

void gamepad_load_database(void)
{
	SDL_ReloadGamepadMappings();	// Back to SDL's built-in mappings before adding the file

	const char *custom = PrefsFindString("gamecontrollerdb");
	if (custom && *custom) {
		if (add_database(custom))
			return;
		fprintf(stderr, "WARNING: Cannot read controller database %s\n", custom);
	}
	if (!xdg_config_dir.empty() && add_database(xdg_config_dir + GAMEPAD_DB_FILE_NAME))
		return;
	std::string exe_dir = executable_dir();
	if (!exe_dir.empty() && add_database(exe_dir + GAMEPAD_DB_FILE_NAME))
		return;
	add_database(DATADIR GAMEPAD_DB_FILE_NAME);
}
