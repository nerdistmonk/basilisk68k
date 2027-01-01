/*
 *  gamepad_sdl3.cpp - Gamepad input for the SDL3 video driver
 *
 *  Basilisk68k (C) nerdistmonk (R.Shaklfrd) and Claude
 *
 *  A pressed control holds its bound Mac key (or the mouse button, or a
 *  Control-click) until released. Several controls can share one key, so a
 *  key goes up only when the last control holding it is released.
 *
 *  The pointer source (prefs "gamepadpointer": a stick or the D-pad) moves
 *  the Mac's pointer instead of sending its bindings. In mouse mode it moves
 *  the pointer at a speed (prefs "gamepadpointerspeed", pixels per second at
 *  full deflection; the D-pad speeds up while held); in joystick mode its
 *  position is the pointer's position on the main screen, centre to edge, as
 *  joysticks that worked as mice did. Joystick mode moves the pointer only
 *  when the source moves, so the real mouse still works while it rests.
 */

#include "sysdeps.h"
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <vector>
#include "my_sdl.h"
#include "adb.h"
#include "gamepad_unix.h"
#include "gamepad_sdl3.h"
#include "prefs.h"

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
int click_holds[2];		// ... the mouse button and Control-click

// Pointer settings, read when the emulator starts
int pointer_source = GAMEPAD_POINTER_NONE;
bool pointer_joystick = false;
int pointer_speed = 600;

// Mouse mode: movement not sent yet (under a pixel), time of the last tick,
// and when the D-pad was pressed (0: not pressed)
double frac_x, frac_y;
uint64_t last_tick_ns;
uint64_t dpad_since_ns;

// Joystick mode: the source's last position, once known
bool joy_known;
double joy_x, joy_y;

const int DEAD_ZONE = 6554;			// Mouse mode: 20% of the stick's range does nothing
const int JOY_DEAD_ZONE = 2000;		// Joystick mode: only enough to keep a centred stick still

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
	if (code == GAMEPAD_NO_KEY || gamepad_moves_pointer(control, pointer_source))
		return;
	if (code == GAMEPAD_MOUSE_BUTTON || code == GAMEPAD_CONTROL_CLICK) {
		int &holds = click_holds[code - GAMEPAD_MOUSE_BUTTON];
		if (down) {
			if (holds++ == 0)
				video_gamepad_click(code, true);
		} else if (--holds == 0)
			video_gamepad_click(code, false);
		return;
	}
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

// The source's deflection on one pad, -1 to 1 each way: a stick's axes, or
// the D-pad's directions
void source_position(SDL_Gamepad *pad, double &x, double &y, int dead_zone)
{
	if (pointer_source == GAMEPAD_POINTER_DPAD) {
		x = (int)SDL_GetGamepadButton(pad, SDL_GAMEPAD_BUTTON_DPAD_RIGHT) - (int)SDL_GetGamepadButton(pad, SDL_GAMEPAD_BUTTON_DPAD_LEFT);
		y = (int)SDL_GetGamepadButton(pad, SDL_GAMEPAD_BUTTON_DPAD_DOWN) - (int)SDL_GetGamepadButton(pad, SDL_GAMEPAD_BUTTON_DPAD_UP);
		return;
	}
	bool left = pointer_source == GAMEPAD_POINTER_LEFT_STICK;
	int raw[2] = {
		SDL_GetGamepadAxis(pad, left ? SDL_GAMEPAD_AXIS_LEFTX : SDL_GAMEPAD_AXIS_RIGHTX),
		SDL_GetGamepadAxis(pad, left ? SDL_GAMEPAD_AXIS_LEFTY : SDL_GAMEPAD_AXIS_RIGHTY)
	};
	double v[2];
	for (int i = 0; i < 2; i++) {
		int a = raw[i] < 0 ? -raw[i] : raw[i];
		if (a <= dead_zone)
			v[i] = 0;
		else {
			v[i] = (double)(a - dead_zone) / (32767 - dead_zone);
			if (v[i] > 1)
				v[i] = 1;
			if (raw[i] < 0)
				v[i] = -v[i];
		}
	}
	x = v[0];
	y = v[1];
}

double clamp1(double v)
{
	return v < -1 ? -1 : v > 1 ? 1 : v;
}

void move_pointer_by(int dx, int dy)
{
	int x, y, left, top, right, bottom;
	ADBGetMousePosition(x, y);
	video_pointer_bounds(left, top, right, bottom);
	x += dx;
	y += dy;
	x = x < left ? left : x >= right ? right - 1 : x;
	y = y < top ? top : y >= bottom ? bottom - 1 : y;
	ADBMouseMoved(x, y);
}

void tick_mouse(double dt)
{
	double vx = 0, vy = 0;
	bool dpad = false;
	for (gamepad_t &p : pads) {
		double x, y;
		source_position(p.pad, x, y, DEAD_ZONE);
		if (pointer_source == GAMEPAD_POINTER_DPAD)
			dpad |= x != 0 || y != 0;
		else {
			// Squared, for fine control near the centre
			x *= x < 0 ? -x : x;
			y *= y < 0 ? -y : y;
		}
		vx += x;
		vy += y;
	}
	if (pointer_source == GAMEPAD_POINTER_DPAD) {
		// From a quarter speed to full speed over the first second held
		uint64_t now = SDL_GetTicksNS();
		if (!dpad)
			dpad_since_ns = 0;
		else if (dpad_since_ns == 0)
			dpad_since_ns = now;
		double held = (now - dpad_since_ns) / 1e9;
		double ramp = 0.25 + 0.75 * (held > 1 ? 1 : held);
		vx *= ramp;
		vy *= ramp;
	}
	vx = clamp1(vx);
	vy = clamp1(vy);
	if (vx == 0 && vy == 0) {
		frac_x = frac_y = 0;
		return;
	}
	frac_x += vx * pointer_speed * dt;
	frac_y += vy * pointer_speed * dt;
	int dx = (int)frac_x, dy = (int)frac_y;
	frac_x -= dx;
	frac_y -= dy;
	if (dx != 0 || dy != 0)
		move_pointer_by(dx, dy);
}

void tick_joystick(void)
{
	double nx = 0, ny = 0;
	for (gamepad_t &p : pads) {
		double x, y;
		source_position(p.pad, x, y, JOY_DEAD_ZONE);
		nx += x;
		ny += y;
	}
	nx = clamp1(nx);
	ny = clamp1(ny);
	if (joy_known && nx == joy_x && ny == joy_y)
		return;
	bool first = !joy_known;
	joy_known = true;
	joy_x = nx;
	joy_y = ny;
	if (first)
		return;		// Where the source rests at start-up isn't a move

	int x0, y0, w, h;
	video_main_screen(x0, y0, w, h);
	if (w < 2 || h < 2)
		return;
	ADBMouseMoved(x0 + (int)lround((nx + 1) / 2 * (w - 1)), y0 + (int)lround((ny + 1) / 2 * (h - 1)));
}

} // namespace

void gamepad_tick(void)
{
	uint64_t now = SDL_GetTicksNS();
	double dt = last_tick_ns ? (now - last_tick_ns) / 1e9 : 0;
	last_tick_ns = now;
	if (dt > 0.1)
		dt = 0.1;		// After a pause (a video mode switch), don't jump
	if (pointer_source == GAMEPAD_POINTER_NONE || pads.empty())
		return;
	if (pointer_joystick)
		tick_joystick();
	else
		tick_mouse(dt);
}

void gamepad_open_connected(void)
{
	pointer_source = gamepad_pointer_source();
	const char *mode = PrefsFindString("gamepadpointermode");
	pointer_joystick = mode != NULL && !strcmp(mode, "joystick");
	pointer_speed = PrefsFindInt32("gamepadpointerspeed");
	if (pointer_speed < 50)
		pointer_speed = 50;
	else if (pointer_speed > 5000)
		pointer_speed = 5000;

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
