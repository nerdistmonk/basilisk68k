#pragma once
#include "config.h"

#include <SDL3/SDL.h>

// Only SDL's PulseAudio driver can record from a "monitor" (what the speakers
// play), so prefer it when sound input is wanted. SDL_AUDIO_DRIVER overrides.
static inline void sound_input_hints(void)
{
	SDL_SetHint(SDL_HINT_AUDIO_INCLUDE_MONITORS, "1");
	SDL_SetHint(SDL_HINT_AUDIO_DRIVER, "pulseaudio,pipewire,alsa");
}
