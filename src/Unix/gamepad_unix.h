/*
 *  gamepad_unix.h - Gamepad controls, default layout and binding storage
 *
 *  Shared by the emulator and the preferences editor. A binding maps one
 *  gamepad control to a Mac keycode, or to GAMEPAD_NO_KEY. Bindings are saved
 *  per controller, identified by its SDL GUID, as "gamepad" prefs entries of
 *  the form "<guid> <control id> <keycode>".
 */

#ifndef GAMEPAD_UNIX_H
#define GAMEPAD_UNIX_H

#define GAMEPAD_CONTROL_COUNT 36
#define GAMEPAD_NO_KEY -1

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

// Loads the SDL controller database, replacing the mappings loaded before. The
// file is taken from the "gamecontrollerdb" prefs item, then the config
// directory, the executable's directory, and the installed data directory.
void gamepad_load_database(void);

#endif
