/*
 *  gamepad_sdl3.h - Gamepad input for the SDL3 video driver
 *
 *  Basilisk68k (C) nerdistmonk (R.Shaklfrd) and Claude
 */

#ifndef GAMEPAD_SDL3_H
#define GAMEPAD_SDL3_H

#include "my_sdl.h"

// Opens the gamepads connected now
void gamepad_open_connected(void);

// Handles gamepad hot-plug and input events
void gamepad_handle_event(const SDL_Event &event);

// Releases every Mac key held by a gamepad control
void gamepad_release_all(void);

// Moves the Mac's pointer from the pointer source; called at each refresh (60 Hz)
void gamepad_tick(void);

// From the video driver (video_sdl3.cpp)
void video_gamepad_click(int binding, bool down);		// GAMEPAD_MOUSE_BUTTON or GAMEPAD_CONTROL_CLICK
void video_main_screen(int &x, int &y, int &w, int &h);	// The main screen's place on the Mac desktop
void video_pointer_bounds(int &left, int &top, int &right, int &bottom);	// Where the pointer can go

#endif
