/*
 *  gamepad_sdl3.h - Gamepad input for the SDL3 video driver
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

#endif
