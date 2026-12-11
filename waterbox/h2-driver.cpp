/* h2-driver.cpp - fheroes2 (Heroes of Might and Magic II) as a Chimera
 * machine.
 *
 * The game owns its loops: the main menu, the map, a battle and each dialog
 * loop on their own, ask SDL for the events, and wait a millisecond when they
 * have nothing to do. A core is called a sixtieth of a second at a time, so
 * the game runs on a stack of its own (coroutine.c) and hands control back
 * when the sixtieth of a second is over; the next FrameAdvance hands it control
 * again. Nothing is threaded.
 *
 * The clock is the machine's own and counts nanoseconds from power-on. It
 * moves only where the game waits (SDL_Delay, delayforMs) and, by a
 * microsecond, at each time the game reads it: a loop that only polls the
 * clock still finds time passing, the same amount in every run. A wait or a
 * read that crosses the end of a sixtieth of a second ends the step there: step
 * k ends at (k + 1) / 60 s.
 *
 * Input: the buttons held at the start of a step become SDL's events (key
 * presses, the mouse's motion, buttons and wheel) which the game's own event
 * loop reads. A step in which the game never asked for events did not read the
 * controls (a lag step).
 *
 * The picture is what the game draws through SDL's software renderer (the
 * game's whole window, its pointer included), read back each time the game
 * presents it. The sound is the core's mixer (mixer.c), run for exactly one
 * step's samples at its end.
 */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include <SDL.h>

#include <emulibc.h>

#include "coroutine.h"
#include "h2-driver.h"
#include "input-keys.h"
#include "vfs.h"

/* SDL_mixer's call for a step's samples, which the core's mixer answers */
extern "C" void chimera_mixer_run(Uint8 *stream, int len);

/* A text a person reads is a key of languages/en.json, each of its
 * arguments after a TEXT_ARG (chimera docs/translations.md). */
#define TEXT_ARG "\x1f"

int fheroes2_main(int argc, char **argv);
extern "C" void chimera_random_reseed(void);   /* patches/0001 */
extern "C" void chimera_music_report(void);    /* music.c */

namespace {

/* the clock moves this much at each read, so a loop that polls it ends */
const uint64_t READ_NS = 1000;
/* a game that has not drawn a picture by then is not starting */
const long START_FRAMES = 18000;

struct Driver
{
	void *host_sp, *game_sp;
	int on_game;          /* running on the game's stack */
	int over;             /* the game ended */
	int exit_code;
	struct h2_settings settings;

	uint64_t now_ns;      /* nanoseconds since power-on */
	uint64_t frames;      /* steps ended */
	int pictured;         /* a picture was presented since power-on */
	SDL_Renderer *renderer;  /* the one that last presented */
	int input_read;

	uint8_t buttons[H2_BTN_COUNT];
	uint8_t prev[H2_BTN_COUNT];
	int axes[H2_AXIS_COUNT];
	int mouse_x, mouse_y;       /* where the game last was told the pointer is */
	uint32_t mouse_mask;        /* the mouse buttons the game was told are held */

	int width, height;

	void (*audio_cb)(void *, Uint8 *, int);
	void *audio_user;
	int16_t audio[H2_AUDIO_SAMPLES * 2];
	int audio_frames;
};

Driver g;

/* The picture handed out is in no savestate: a Turbo seek runs steps without
 * reading it back, and a state stored on the way must be the same bytes as one
 * stored after the same steps read. Every step read copies the whole window
 * again and nothing reads it back, so it is only output. */
ECL_INVISIBLE uint32_t g_picture[H2_MAX_W * H2_MAX_H];

uint64_t frame_end(uint64_t k) { return (k + 1) * 1000000000ull / H2_FPS; }

/* the sound of one step */
void run_audio()
{
	memset(g.audio, 0, sizeof g.audio);
	if (g.audio_cb) g.audio_cb(g.audio_user, (Uint8 *)g.audio, (int)sizeof g.audio);
	g.audio_frames = H2_AUDIO_SAMPLES;
}

/* the end of a step: its sound, then back to FrameAdvance */
void end_frame()
{
	const uint64_t end = frame_end(g.frames);
	if (g.now_ns < end) g.now_ns = end;
	run_audio();
	g.frames++;
	g.on_game = 0;
	chimera_co_switch(&g.game_sp, g.host_sp);
}

/* ------------------------------------------------------------------ input */

int modifiers()
{
	int mod = 0;
	for (int i = 0; i < H2_BTN_COUNT; i++)
	{
		if (!g.buttons[i] || k_controls[i].kind != H2_CTRL_KEY) continue;
		switch (k_controls[i].scancode)
		{
		case SDL_SCANCODE_LSHIFT: mod |= KMOD_LSHIFT; break;
		case SDL_SCANCODE_RSHIFT: mod |= KMOD_RSHIFT; break;
		case SDL_SCANCODE_LCTRL: mod |= KMOD_LCTRL; break;
		case SDL_SCANCODE_RCTRL: mod |= KMOD_RCTRL; break;
		case SDL_SCANCODE_LALT: mod |= KMOD_LALT; break;
		case SDL_SCANCODE_RALT: mod |= KMOD_RALT; break;
		default: break;
		}
	}
	return mod;
}

/* the buttons and the pointer, as SDL's events: what changed since the last step */
void send_input()
{
	/* the pointer: the axes are 0 to 65535 across and down the picture */
	const int w = g.width > 0 ? g.width : g.settings.width;
	const int h = g.height > 0 ? g.height : g.settings.height;
	int x = (int)((int64_t)g.axes[0] * w / 65536);
	int y = (int)((int64_t)g.axes[1] * h / 65536);
	if (x >= w) x = w - 1;
	if (y >= h) y = h - 1;
	if (x != g.mouse_x || y != g.mouse_y)
	{
		SDL_Event ev;
		memset(&ev, 0, sizeof ev);
		ev.type = SDL_MOUSEMOTION;
		ev.motion.state = g.mouse_mask;
		ev.motion.x = x;
		ev.motion.y = y;
		ev.motion.xrel = x - g.mouse_x;
		ev.motion.yrel = y - g.mouse_y;
		SDL_PushEvent(&ev);
		g.mouse_x = x;
		g.mouse_y = y;
	}

	const int mod = modifiers();
	for (int i = 0; i < H2_BTN_COUNT; i++)
	{
		const int want = g.buttons[i];
		if (want == g.prev[i]) continue;
		g.prev[i] = (uint8_t)want;
		const struct h2_control &c = k_controls[i];
		SDL_Event ev;
		memset(&ev, 0, sizeof ev);
		if (c.kind == H2_CTRL_MOUSE)
		{
			ev.type = want ? SDL_MOUSEBUTTONDOWN : SDL_MOUSEBUTTONUP;
			ev.button.button = (Uint8)c.code;
			ev.button.state = want ? SDL_PRESSED : SDL_RELEASED;
			ev.button.clicks = 1;
			ev.button.x = g.mouse_x;
			ev.button.y = g.mouse_y;
			if (want) g.mouse_mask |= SDL_BUTTON(c.code); else g.mouse_mask &= ~SDL_BUTTON(c.code);
			SDL_PushEvent(&ev);
		}
		else if (c.kind == H2_CTRL_WHEEL)
		{
			if (!want) continue; /* one step of the wheel when the control goes down */
			ev.type = SDL_MOUSEWHEEL;
			ev.wheel.y = c.code;
			ev.wheel.direction = SDL_MOUSEWHEEL_NORMAL;
			SDL_PushEvent(&ev);
		}
		else
		{
			ev.type = want ? SDL_KEYDOWN : SDL_KEYUP;
			ev.key.state = want ? SDL_PRESSED : SDL_RELEASED;
			ev.key.keysym.scancode = (SDL_Scancode)c.scancode;
			ev.key.keysym.sym = c.sym;
			ev.key.keysym.mod = (Uint16)mod;
			SDL_PushEvent(&ev);
		}
	}
}

} // namespace

/* ------------------------------------------------------------ the game's seams */

/* the game's clock and waits (patches/0001) */
extern "C" uint64_t chimera_clock_ns(void)
{
	if (!g.on_game) return g.now_ns;
	g.now_ns += READ_NS;
	if (g.now_ns >= frame_end(g.frames)) end_frame();
#ifdef H2_HOST_CLOCK
	/* the test build the "stall" test is shown to fail on (docs/PLAN.md): the computer's own
	 * time added to the machine's, which no core build has */
	{
		struct timespec ts;
		clock_gettime(CLOCK_MONOTONIC, &ts);
		static uint64_t first;
		const uint64_t host = (uint64_t)ts.tv_sec * 1000000000ull + (uint64_t)ts.tv_nsec;
		if (!first) first = host;
		return g.now_ns + (host - first);
	}
#endif
	return g.now_ns;
}

extern "C" void chimera_delay_us(uint64_t us)
{
	if (!g.on_game) return;
	/* where the game waits, it is told that a music track ended (music.c) */
	chimera_music_report();
	const uint64_t target = g.now_ns + us * 1000;
	/* a wait past the end of the step ends it, and goes on in the next */
	while (target >= frame_end(g.frames))
	{
		g.now_ns = frame_end(g.frames);
		end_frame();
	}
	g.now_ns = target;
}

/* patches/0001: the project's random seed */
extern "C" uint64_t chimera_random_seed(void) { return g.settings.random_seed; }

extern "C" {

/* SDL's own readings of the clock do not move it: SDL asks from inside its own calls */
uint64_t h2drv_clock_ns(void) { return g.now_ns; }

void h2drv_audio_open(void (*cb)(void *, uint8_t *, int), void *user)
{
	g.audio_cb = cb;
	g.audio_user = user;
}

void h2drv_event_polled(void) { g.input_read = 1; }
int h2drv_modifiers(void) { return modifiers(); }
int h2drv_on_game_stack(void) { return g.on_game; }

/* The game presents its window: what it drew goes into the window now, whether the
 * picture is read back or not, so that SDL's renderer, its queue of drawing commands
 * and the memory they use are the same in Turbo as in play; the size is kept. The
 * picture is read at the end of a step that wants it (read_picture): a step's end
 * never falls between a clear and a present (the game's own render draws and presents
 * without reading the clock), so the window then holds a whole picture. */
void h2drv_present(void *renderer)
{
	SDL_Renderer *r = (SDL_Renderer *)renderer;
	int w = 0, h = 0;
	if (r) SDL_RenderFlush(r);
	if (!r || SDL_GetRendererOutputSize(r, &w, &h) != 0 || w <= 0 || h <= 0 || w > H2_MAX_W || h > H2_MAX_H) return;
	g.width = w;
	g.height = h;
	g.pictured = 1;
	g.renderer = r;
}

/* the window the game last presented, into the picture handed out. Read from the
 * window's surface directly: SDL_RenderReadPixels takes and gives back memory, which a
 * step not read would not, and the states would differ. */
static void read_picture(void)
{
	SDL_Window *win = g.renderer ? SDL_RenderGetWindow(g.renderer) : NULL;
	SDL_Surface *s = win ? SDL_GetWindowSurface(win) : NULL;
	if (!s || !s->pixels || s->format->BytesPerPixel != 4) return;
	const int w = s->w < g.width ? s->w : g.width, h = s->h < g.height ? s->h : g.height;
	const SDL_PixelFormat *f = s->format;
	for (int y = 0; y < h; y++)
	{
		const uint8_t *row = (const uint8_t *)s->pixels + (size_t)y * s->pitch;
		uint32_t *out = g_picture + (size_t)y * g.width;
		for (int x = 0; x < w; x++)
		{
			uint32_t px;
			memcpy(&px, row + (size_t)x * 4, 4);
			out[x] = 0xFF000000u | ((px & f->Rmask) >> f->Rshift) << 16 | ((px & f->Gmask) >> f->Gshift) << 8 | (px & f->Bmask) >> f->Bshift;
		}
	}
}

void h2drv_renderer_gone(void *renderer)
{
	if (g.renderer == (SDL_Renderer *)renderer) g.renderer = NULL;
}

void h2drv_game_exit(int code)
{
	g.over = 1;
	g.exit_code = code;
	for (;;)
	{
		/* the machine stays: every step from here has no new picture and is silent,
		 * as the screen of a finished program would be */
		memset(g.audio, 0, sizeof g.audio);
		g.audio_frames = H2_AUDIO_SAMPLES;
		g.frames++;
		g.on_game = 0;
		chimera_co_switch(&g.game_sp, g.host_sp);
		g.now_ns = frame_end(g.frames - 1);
	}
}

/* the game's stack starts here */
void chimera_co_entry(void)
{
	char arg0[] = "/h2/fheroes2";
	char *argv[] = { arg0, NULL };
	int code = 1;
	try
	{
		code = fheroes2_main(1, argv);
	}
	catch (...)
	{
		fprintf(stderr, "[fheroes2] the game ended with an exception it did not catch\n");
	}
	h2drv_game_exit(code);
}

int h2drv_init(char *err, int errsize)
{
	err[0] = 0;
	h2_settings_read(&g.settings);
	g.width = g.settings.width;
	g.height = g.settings.height;
	for (int i = 0; i < H2_MAX_W * H2_MAX_H; i++) g_picture[i] = 0xFF000000u;
	for (int i = 0; i < H2_AXIS_COUNT; i++) g.axes[i] = 32768;
	g.mouse_x = g.mouse_y = -1;
	chimera_random_reseed();
	if (!h2vfs_init(&g.settings, err, errsize)) return 0;
	h2drv_game_properties(); /* the table is made now, not when a tool first asks */

	/* The game starts on its own stack and runs until it has drawn its first
	 * picture: its loading and its start-up are steps before the movie's first. */
	g.game_sp = chimera_co_create(8u << 20);
	if (!g.game_sp)
	{
		snprintf(err, (size_t)errsize, "error.no_memory_for_the_game_s_stack");
		return 0;
	}
	do
	{
		g.on_game = 1;
		chimera_co_switch(&g.host_sp, g.game_sp);
	} while (!g.pictured && !g.over && (long)g.frames < START_FRAMES);
	if (!g.pictured)
	{
		if (g.over)
			snprintf(err, (size_t)errsize, "error.the_game_did_not_start_its_data_file_may_not_be_the_game_s");
		else
			snprintf(err, (size_t)errsize, "error.the_game_did_not_draw_its_first_picture" TEXT_ARG "%d", (int)START_FRAMES);
		return 0;
	}
	read_picture();
	return 1;
}

void h2drv_set_button(int index, int down)
{
	if (index >= 0 && index < H2_BTN_COUNT) g.buttons[index] = down ? 1 : 0;
}

void h2drv_set_axis(int index, int value)
{
	if (index >= 0 && index < H2_AXIS_COUNT) g.axes[index] = value < 0 ? 0 : value > 65535 ? 65535 : value;
}

void h2drv_frame(int render)
{
	g.input_read = 0;
	gamestate_to_game();
	send_input();
	g.on_game = 1;
	chimera_co_switch(&g.host_sp, g.game_sp);
	/* whatever the step drew goes into the window, read or not (h2drv_present) */
	if (g.renderer) SDL_RenderFlush(g.renderer);
	if (render) read_picture();
	gamestate_from_game();
}

const uint32_t *h2drv_video(int *w, int *h)
{
	*w = g.width;
	*h = g.height;
	return g_picture;
}

const int16_t *h2drv_audio(int *samples)
{
	*samples = g.audio_frames;
	return g.audio;
}

int h2drv_input_was_read(void) { return g.input_read; }
uint64_t h2drv_frames(void) { return g.frames; }

} // extern "C"
