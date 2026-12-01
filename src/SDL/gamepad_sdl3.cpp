/*
 *  gamepad_sdl3.cpp - Gamepad input for the SDL3 video driver
 *
 *  A pressed control holds its bound Mac key until released. Several controls
 *  can share one key, so a key goes up only when the last control holding it
 *  is released.
 */

#include "sysdeps.h"
#include <stdint.h>
#include <stdio.h>
#include <vector>
#include "my_sdl.h"
#include "adb.h"
#include "gamepad_unix.h"
#include "gamepad_sdl3.h"

// Stick and trigger deflection counted as pressed: half of the 16-bit range
#define AXIS_THRESHOLD 16384

namespace {

struct gamepad_t {
	SDL_JoystickID id;
	SDL_Gamepad *pad;
	int codes[GAMEPAD_CONTROL_COUNT];
	uint64_t held;		// Bit n is set while control n is pressed
};

std::vector<gamepad_t> pads;
int key_holds[128];		// Number of pressed controls holding each Mac keycode

gamepad_t *find_pad(SDL_JoystickID id)
{
	for (gamepad_t &p : pads)
		if (p.id == id)
			return &p;
	return NULL;
}

void press(gamepad_t &pad, int control, bool down)
{
	uint64_t bit = (uint64_t)1 << control;
	if (down == ((pad.held & bit) != 0))
		return;
	pad.held ^= bit;

	int code = pad.codes[control];
	if (code == GAMEPAD_NO_KEY)
		return;
	if (down) {
		if (key_holds[code]++ == 0)
			ADBKeyDown(code);
	} else if (--key_holds[code] == 0)
		ADBKeyUp(code);
}

void release_all(gamepad_t &pad)
{
	for (int c = 0; c < GAMEPAD_CONTROL_COUNT; c++)
		press(pad, c, false);
}

void add_pad(SDL_JoystickID id)
{
	if (find_pad(id))
		return;
	SDL_Gamepad *sdl_pad = SDL_OpenGamepad(id);
	if (sdl_pad == NULL) {
		fprintf(stderr, "WARNING: Cannot open gamepad: %s\n", SDL_GetError());
		return;
	}

	char guid[64];
	SDL_GUIDToString(SDL_GetGamepadGUIDForID(id), guid, sizeof guid);
	gamepad_t pad;
	pad.id = id;
	pad.pad = sdl_pad;
	pad.held = 0;
	gamepad_get_bindings(guid, pad.codes);
	pads.push_back(pad);
}

void remove_pad(SDL_JoystickID id)
{
	for (size_t i = 0; i < pads.size(); i++) {
		if (pads[i].id != id)
			continue;
		release_all(pads[i]);
		SDL_CloseGamepad(pads[i].pad);
		pads.erase(pads.begin() + i);
		return;
	}
}

void button_event(const SDL_GamepadButtonEvent &e)
{
	gamepad_t *pad = find_pad(e.which);
	if (pad == NULL)
		return;
	for (int c = 0; c < GAMEPAD_CONTROL_COUNT; c++)
		if (gamepad_controls[c].button == e.button)
			press(*pad, c, e.down);
}

void axis_event(const SDL_GamepadAxisEvent &e)
{
	gamepad_t *pad = find_pad(e.which);
	if (pad == NULL)
		return;
	for (int c = 0; c < GAMEPAD_CONTROL_COUNT; c++) {
		const gamepad_control_t &ctl = gamepad_controls[c];
		if (ctl.axis != e.axis)
			continue;
		bool down = ctl.direction < 0 ? e.value < -AXIS_THRESHOLD : e.value > AXIS_THRESHOLD;
		press(*pad, c, down);
	}
}

} // namespace

void gamepad_open_connected(void)
{
	int count = 0;
	SDL_JoystickID *ids = SDL_GetGamepads(&count);
	if (ids == NULL)
		return;
	for (int i = 0; i < count; i++)
		add_pad(ids[i]);
	SDL_free(ids);
}

void gamepad_release_all(void)
{
	for (gamepad_t &pad : pads)
		release_all(pad);
}

void gamepad_handle_event(const SDL_Event &event)
{
	switch (event.type) {
	case SDL_EVENT_GAMEPAD_ADDED:
		add_pad(event.gdevice.which);
		break;
	case SDL_EVENT_GAMEPAD_REMOVED:
		remove_pad(event.gdevice.which);
		break;
	case SDL_EVENT_GAMEPAD_BUTTON_DOWN:
	case SDL_EVENT_GAMEPAD_BUTTON_UP:
		button_event(event.gbutton);
		break;
	case SDL_EVENT_GAMEPAD_AXIS_MOTION:
		axis_event(event.gaxis);
		break;
	}
}
