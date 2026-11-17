/* seams.c - what the game reaches through SDL and the C library, answered by
 * the core.
 *
 * Linked with -Wl,--wrap=<name> for each __wrap_ below, in both builds
 * (sources.mk). SDL is the real SDL 2, built from source in its minimal
 * configuration (the dummy video driver, no threads, no timers, no CPU
 * feature dispatch); the game uses it as it is, but for:
 *
 *   - time: the machine's clock only a step moves (h2-driver.cpp). SDL's own
 *     readings do not move it. time() is the Starting Clock setting plus the
 *     machine's time (the dates in the game's saved games and its record
 *     table), and the time zone is UTC, in both builds, whatever the host's.
 *   - files: fopen of the game's paths is the machine's (vfs.cpp); anything
 *     else is the real fopen, for what Chimera mounted.
 *   - the environment: there is none (getenv answers nothing), so no setting
 *     of the host's reaches the game.
 *   - threads: SDL makes none; the game's own are made synchronous (patches).
 *   - the sound device: never opened. The core's mixer (mixer.c) is the
 *     device's callback, and the driver runs it for one step's samples.
 *   - the screen: SDL's software renderer on its dummy window, whatever the
 *     game asks for; presenting reads the picture back (h2-driver.cpp). The
 *     display's modes are the ones the game's resolution setting offers.
 *   - the math functions: detmath.c's, in both builds.
 */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

#include <SDL.h>

#include "h2-driver.h"
#include "vfs.h"

/* h2-driver.cpp */
uint64_t chimera_clock_ns(void);
void chimera_delay_us(uint64_t us);

/* the setting the game's dates start from, kept at Init (h2-settings.c) */
static int64_t start_time(void)
{
	static int64_t t;
	static int done;
	if (!done)
	{
		struct h2_settings s;
		h2_settings_read(&s);
		t = s.start_time;
		done = 1;
	}
	return t;
}

/* ----------------------------------------------------------------- files */

FILE *__real_fopen(const char *path, const char *mode);
FILE *__wrap_fopen(const char *path, const char *mode)
{
	int handled = 0;
	FILE *f = h2vfs_fopen(path, mode, &handled);
	return handled ? f : __real_fopen(path, mode);
}

/* ------------------------------------------------------------------ time */

Uint64 __wrap_SDL_GetPerformanceCounter(void) { return h2drv_clock_ns(); }
Uint64 __wrap_SDL_GetPerformanceFrequency(void) { return 1000000000ull; }
Uint32 __wrap_SDL_GetTicks(void) { return (Uint32)(h2drv_clock_ns() / 1000000ull); }
Uint64 __wrap_SDL_GetTicks64(void) { return h2drv_clock_ns() / 1000000ull; }
void __wrap_SDL_Delay(Uint32 ms) { chimera_delay_us((uint64_t)ms * 1000); }

time_t __wrap_time(time_t *t)
{
	const time_t v = (time_t)(start_time() + (int64_t)(h2drv_clock_ns() / 1000000000ull));
	if (t) *t = v;
	return v;
}

struct tm *__wrap_localtime(const time_t *t) { return gmtime(t); }
struct tm *__wrap_localtime_r(const time_t *t, struct tm *result) { return gmtime_r(t, result); }

char *__wrap_getenv(const char *name)
{
	(void)name;
	return NULL;
}

/* ------------------------------------------------------------------- init */

int __real_SDL_Init(Uint32 flags);
int __real_SDL_InitSubSystem(Uint32 flags);
static const Uint32 k_unavailable = SDL_INIT_TIMER | SDL_INIT_JOYSTICK | SDL_INIT_HAPTIC | SDL_INIT_GAMECONTROLLER | SDL_INIT_SENSOR;

int __wrap_SDL_Init(Uint32 flags)
{
	/* the dummy drivers, over whatever the environment says */
	SDL_SetHintWithPriority(SDL_HINT_VIDEODRIVER, "dummy", SDL_HINT_OVERRIDE);
	SDL_SetHintWithPriority(SDL_HINT_AUDIODRIVER, "dummy", SDL_HINT_OVERRIDE);
	return __real_SDL_Init(flags & ~k_unavailable);
}

int __wrap_SDL_InitSubSystem(Uint32 flags)
{
	SDL_SetHintWithPriority(SDL_HINT_AUDIODRIVER, "dummy", SDL_HINT_OVERRIDE);
	return __real_SDL_InitSubSystem(flags & ~k_unavailable);
}

/* ------------------------------------------------------------------ audio */

/* the game's mixer asks for 44100 Hz, signed 16 bits, stereo (engine/audio.cpp); the driver
 * runs its callback for one step's samples at the end of each step */
SDL_AudioDeviceID __wrap_SDL_OpenAudioDevice(const char *device, int iscapture, const SDL_AudioSpec *desired,
                                             SDL_AudioSpec *obtained, int allowed_changes)
{
	(void)device; (void)iscapture; (void)allowed_changes;
	if (!desired || desired->freq != H2_AUDIO_RATE || desired->format != AUDIO_S16SYS || desired->channels != 2 || !desired->callback)
	{
		SDL_SetError("the core's sound device is 44100 Hz, signed 16 bits, stereo");
		return 0;
	}
	if (obtained)
	{
		*obtained = *desired;
		obtained->silence = 0;
	}
	h2drv_audio_open(desired->callback, desired->userdata);
	return 1;
}

int __wrap_SDL_OpenAudio(SDL_AudioSpec *desired, SDL_AudioSpec *obtained)
{
	return __wrap_SDL_OpenAudioDevice(NULL, 0, desired, obtained, 0) ? 0 : -1;
}

void __wrap_SDL_PauseAudioDevice(SDL_AudioDeviceID dev, int pause_on) { (void)dev; (void)pause_on; }
void __wrap_SDL_PauseAudio(int pause_on) { (void)pause_on; }
void __wrap_SDL_CloseAudioDevice(SDL_AudioDeviceID dev) { (void)dev; h2drv_audio_open(NULL, NULL); }
void __wrap_SDL_CloseAudio(void) { h2drv_audio_open(NULL, NULL); }
void __wrap_SDL_LockAudio(void) {}
void __wrap_SDL_UnlockAudio(void) {}
void __wrap_SDL_LockAudioDevice(SDL_AudioDeviceID dev) { (void)dev; }
void __wrap_SDL_UnlockAudioDevice(SDL_AudioDeviceID dev) { (void)dev; }

/* --------------------------------------------------------------- threads */

SDL_Thread *__wrap_SDL_CreateThread(SDL_ThreadFunction fn, const char *name, void *data)
{
	(void)name;
	if (fn) fn(data);
	return NULL;
}

/* ------------------------------------------------------------ the screen */

/* the game asks for an accelerated renderer, and the dummy video driver's only one is SDL's
 * software renderer: it is given that */
SDL_Renderer *__real_SDL_CreateRenderer(SDL_Window *window, int index, Uint32 flags);
SDL_Renderer *__wrap_SDL_CreateRenderer(SDL_Window *window, int index, Uint32 flags)
{
	(void)flags; (void)index;
	return __real_SDL_CreateRenderer(window, -1, SDL_RENDERER_SOFTWARE);
}

void __wrap_SDL_RenderPresent(SDL_Renderer *renderer) { h2drv_present(renderer); }

void __real_SDL_DestroyRenderer(SDL_Renderer *renderer);
void __wrap_SDL_DestroyRenderer(SDL_Renderer *renderer)
{
	h2drv_renderer_gone(renderer);
	__real_SDL_DestroyRenderer(renderer);
}

/* the dummy display has one mode; the game takes its resolutions from the display's modes, so the
 * display offers the ones its resolution setting lists, and is the largest of them */
static const int k_modes[][2] = { { 640, 480 }, { 800, 600 }, { 1024, 768 }, { 1280, 720 }, { 1280, 1024 }, { 1600, 1200 }, { 1920, 1080 }, { 1920, 1200 } };
#define NMODES ((int)(sizeof k_modes / sizeof k_modes[0]))

int __wrap_SDL_GetNumDisplayModes(int display) { return display == 0 ? NMODES : SDL_SetError("no such display"); }

int __wrap_SDL_GetDisplayMode(int display, int index, SDL_DisplayMode *mode)
{
	if (display != 0 || index < 0 || index >= NMODES) return SDL_SetError("no such display mode");
	memset(mode, 0, sizeof *mode);
	mode->format = SDL_PIXELFORMAT_RGB888;
	mode->w = k_modes[index][0];
	mode->h = k_modes[index][1];
	mode->refresh_rate = 60;
	return 0;
}

int __wrap_SDL_GetCurrentDisplayMode(int display, SDL_DisplayMode *mode) { return __wrap_SDL_GetDisplayMode(display, NMODES - 1, mode); }
int __wrap_SDL_GetDesktopDisplayMode(int display, SDL_DisplayMode *mode) { return __wrap_SDL_GetDisplayMode(display, NMODES - 1, mode); }

int __wrap_SDL_GetDisplayBounds(int display, SDL_Rect *rect)
{
	if (display != 0) return SDL_SetError("no such display");
	rect->x = 0;
	rect->y = 0;
	rect->w = k_modes[NMODES - 1][0];
	rect->h = k_modes[NMODES - 1][1];
	return 0;
}

/* ---------------------------------------------------------------- input */

int __real_SDL_PollEvent(SDL_Event *event);
int __wrap_SDL_PollEvent(SDL_Event *event)
{
	h2drv_event_polled();
	return __real_SDL_PollEvent(event);
}

SDL_Keymod __wrap_SDL_GetModState(void) { return (SDL_Keymod)h2drv_modifiers(); }
