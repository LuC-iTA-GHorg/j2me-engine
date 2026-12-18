/*
 * audio_sdl.c - audio output on SDL2: one device, 32-bit float stereo at AUDIO_RATE, filled by a callback
 * on SDL's audio thread. SDL converts to the format of the hardware. The environment variable
 * SDL_AUDIODRIVER (for example "disk" or "dummy") is honoured by SDL itself. Reliability: certain.
 */
#include "audio.h"

#include <SDL.h>
#include <stdio.h>

#define BUFFER_FRAMES 1024

static SDL_AudioDeviceID device;
static AudioRender render_cb;

static void SDLCALL callback(void *user, Uint8 *stream, int len)
{
	(void)user;
	render_cb((float *)stream, len / (int)(2 * sizeof(float)));
}

int audio_open(AudioRender render)
{
	if (device)
		return 1;
	if (SDL_InitSubSystem(SDL_INIT_AUDIO) != 0) {
		fprintf(stderr, "j2me audio: SDL audio unavailable (%s), music runs without sound\n", SDL_GetError());
		return 0;
	}
	SDL_AudioSpec want = {0}, have;
	want.freq = AUDIO_RATE;
	want.format = AUDIO_F32SYS;
	want.channels = 2;
	want.samples = BUFFER_FRAMES;
	want.callback = callback;
	render_cb = render;
	device = SDL_OpenAudioDevice(NULL, 0, &want, &have, 0);
	if (!device) {
		fprintf(stderr, "j2me audio: no audio device (%s), music runs without sound\n", SDL_GetError());
		return 0;
	}
	SDL_PauseAudioDevice(device, 0);
	return 1;
}

void audio_close(void)
{
	if (device)
		SDL_CloseAudioDevice(device);
	device = 0;
}

void audio_lock(void)
{
	if (device)
		SDL_LockAudioDevice(device);
}

void audio_unlock(void)
{
	if (device)
		SDL_UnlockAudioDevice(device);
}
