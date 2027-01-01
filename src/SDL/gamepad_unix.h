/*
 *  gamepad_unix.h - Gamepad controls, default layout and binding storage
 *
 *  Basilisk68k (C) nerdistmonk (R.Shaklfrd) and Claude
 *
 *  Shared by the emulator and the preferences editor. A binding maps one
 *  gamepad control to a Mac keycode, the Mac's mouse button, a Control-click,
 *  or GAMEPAD_NO_KEY. Bindings are saved
 *  per controller, identified by its SDL GUID, as "gamepad" prefs entries of
 *  the form "<guid> <control id> <keycode>".
 */

#ifndef GAMEPAD_UNIX_H
#define GAMEPAD_UNIX_H

#define GAMEPAD_CONTROL_COUNT 36
#define GAMEPAD_NO_KEY -1
#define GAMEPAD_MOUSE_BUTTON 128	// Binding: the Mac's mouse button
#define GAMEPAD_CONTROL_CLICK 129	// Binding: Control-click (the Mac's Control key and mouse button)

// Controls that move the Mac's pointer (prefs "gamepadpointer"); their bindings are not used
enum {
	GAMEPAD_POINTER_NONE,
	GAMEPAD_POINTER_LEFT_STICK,
	GAMEPAD_POINTER_RIGHT_STICK,
	GAMEPAD_POINTER_DPAD
};

struct gamepad_control_t {
	const char *id;		// Name in prefs entries
	const char *label;	// Name shown in the preferences editor
	int button;			// SDL_GamepadButton, or -1 for axis controls
	int axis;			// SDL_GamepadAxis, or -1 for button controls
	int direction;		// Axis controls: -1 for the negative side, +1 for the positive side
	int default_key;	// Mac keycode used when the controller has no saved bindings
};

extern const gamepad_control_t gamepad_controls[GAMEPAD_CONTROL_COUNT];

// Fills codes[] with the bindings for the controller with this GUID. A controller
// with saved bindings has exactly those; any other controller gets the defaults.
void gamepad_get_bindings(const char *guid, int codes[GAMEPAD_CONTROL_COUNT]);

// Saves the full set of bindings for the controller with this GUID
void gamepad_set_bindings(const char *guid, const int codes[GAMEPAD_CONTROL_COUNT]);

// The pointer source chosen in the prefs, GAMEPAD_POINTER_*
int gamepad_pointer_source(void);

// Whether control is one of the source's controls
bool gamepad_moves_pointer(int control, int source);

// Loads the SDL controller database, replacing the mappings loaded before. The
// file is taken from the "gamecontrollerdb" prefs item, then the config
// directory, the executable's directory, and the installed data directory.
void gamepad_load_database(void);

#endif
