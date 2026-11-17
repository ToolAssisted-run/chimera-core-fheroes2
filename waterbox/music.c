/* music.c - the game's music: MIDI played by a software synthesizer.
 *
 * The game converts its music (XMI tracks in its data file) to a standard MIDI
 * file in memory and hands it to SDL_mixer, which plays it through a MIDI
 * synthesizer. The core has no SDL_mixer; this is its stand-in for the music
 * calls the game makes (compat/SDL_mixer.h):
 *
 *   - the file is read into a list of channel events with the time of each in
 *     samples, worked out in whole numbers from the file's ticks and tempos;
 *   - the synthesizer is TinySoundFont (MIT), playing the SoundFont the game
 *     gives (fheroes2's own, built into the core: a trimmed GeneralUser GS);
 *   - the sequencer is driven by the samples the step asks for, never by a
 *     clock, so a step's music is the same in every run and in both builds
 *     (the synthesizer is floating point, and its math functions are
 *     detmath.c's in both builds);
 *   - when a track ends, "music finished" is told to the game where the game
 *     waits (chimera_music_report), not from inside the mixing: the game's
 *     answer starts the next track, which is not something to do from the
 *     middle of a step.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <SDL.h>

#include "SDL_mixer.h"

#define H2_MUSIC_RATE 44100

/* the vorbis decoder (the SoundFont's samples are Ogg Vorbis in an SF3) and the
 * synthesizer, as the single files they are */
#define STB_VORBIS_NO_STDIO
#define STB_VORBIS_NO_PUSHDATA_API
#include "../extern/stb/stb_vorbis.c"
#define TSF_IMPLEMENTATION
#include "../extern/TinySoundFont/tsf.h"

struct midi_event
{
	uint64_t sample;   /* when, in samples from the start of the track */
	uint8_t status;    /* the channel event: 0x80 to 0xEF */
	uint8_t d1, d2;
};

struct _Mix_Music
{
	struct midi_event *events;
	int count;
	uint64_t length;   /* samples */
};

static struct
{
	tsf *font;
	struct _Mix_Music *track;   /* the one playing, or NULL */
	int playing;
	int loops;
	int next;                   /* the next event to apply */
	uint64_t pos;               /* samples played of the track */
	uint64_t fade_samples, faded;
	int volume;                 /* 0 .. 128 */
	void (*finished)(void);
	int report;                 /* the track ended: tell the game when it waits */
} mu = { NULL, NULL, 0, 0, 0, 0, 0, 0, MIX_MAX_VOLUME, NULL, 0 };

/* ----------------------------------------------------------------- the file */

struct raw_event
{
	uint64_t tick;
	uint32_t order;    /* the place in the file, so that equal ticks keep their order */
	uint8_t status, d1, d2;
};

static int cmp_raw(const void *a, const void *b)
{
	const struct raw_event *x = (const struct raw_event *)a, *y = (const struct raw_event *)b;
	if (x->tick != y->tick) return x->tick < y->tick ? -1 : 1;
	return x->order < y->order ? -1 : x->order > y->order;
}

static uint32_t be32(const uint8_t *p) { return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3]; }
static uint32_t be16(const uint8_t *p) { return (uint32_t)p[0] << 8 | p[1]; }

static int read_vlq(const uint8_t **p, const uint8_t *end, uint32_t *out)
{
	uint32_t v = 0;
	for (int i = 0; i < 4; i++)
	{
		if (*p >= end) return 0;
		const uint8_t b = *(*p)++;
		v = v << 7 | (b & 0x7F);
		if (!(b & 0x80)) { *out = v; return 1; }
	}
	return 0;
}

struct tempo_change { uint64_t tick; uint32_t us_per_quarter; };

static struct _Mix_Music *parse_midi(const uint8_t *d, size_t n)
{
	if (n < 14 || memcmp(d, "MThd", 4) || be32(d + 4) < 6) return NULL;
	const unsigned ntracks = be16(d + 10);
	const uint32_t division = be16(d + 12);
	if (division == 0 || (division & 0x8000)) return NULL;   /* ticks per quarter note only */
	size_t at = 8 + be32(d + 4);

	struct raw_event *raw = NULL;
	size_t nraw = 0, cap = 0;
	struct tempo_change *tempos = NULL;
	size_t ntempo = 0, tcap = 0;
	uint64_t end_tick = 0;
	uint32_t order = 0;

	for (unsigned t = 0; t < ntracks && at + 8 <= n; t++)
	{
		if (memcmp(d + at, "MTrk", 4)) break;
		size_t len = be32(d + at + 4);
		const uint8_t *p = d + at + 8;
		const uint8_t *end = p + (at + 8 + len > n ? n - at - 8 : len);
		at += 8 + len;
		uint64_t tick = 0;
		uint8_t running = 0;
		while (p < end)
		{
			uint32_t dt;
			if (!read_vlq(&p, end, &dt) || p >= end) break;
			tick += dt;
			uint8_t st = *p;
			if (st & 0x80) { p++; if (st < 0xF0) running = st; }
			else st = running;
			if (st == 0xFF)
			{
				if (p >= end) break;
				const uint8_t type = *p++;
				uint32_t mlen;
				if (!read_vlq(&p, end, &mlen) || p + mlen > end) break;
				if (type == 0x51 && mlen == 3)
				{
					if (ntempo == tcap) { tcap = tcap ? tcap * 2 : 16; tempos = (struct tempo_change *)realloc(tempos, tcap * sizeof *tempos); }
					tempos[ntempo].tick = tick;
					tempos[ntempo++].us_per_quarter = (uint32_t)p[0] << 16 | (uint32_t)p[1] << 8 | p[2];
				}
				p += mlen;
				if (type == 0x2F) break;
			}
			else if (st == 0xF0 || st == 0xF7)
			{
				uint32_t slen;
				if (!read_vlq(&p, end, &slen) || p + slen > end) break;
				p += slen;
			}
			else if (st >= 0x80 && st < 0xF0)
			{
				const int two = (st & 0xF0) != 0xC0 && (st & 0xF0) != 0xD0;
				if (p + (two ? 2 : 1) > end) break;
				if (nraw == cap) { cap = cap ? cap * 2 : 1024; raw = (struct raw_event *)realloc(raw, cap * sizeof *raw); }
				raw[nraw].tick = tick;
				raw[nraw].order = order++;
				raw[nraw].status = st;
				raw[nraw].d1 = p[0] & 0x7F;
				raw[nraw].d2 = two ? p[1] & 0x7F : 0;
				nraw++;
				p += two ? 2 : 1;
			}
			else
				break;   /* not a MIDI event: the rest of the track is not understood */
		}
		if (tick > end_tick) end_tick = tick;
	}
	if (!nraw)
	{
		free(raw);
		free(tempos);
		return NULL;
	}
	qsort(raw, nraw, sizeof *raw, cmp_raw);
	/* tempos are in file order within a track; several tracks' are sorted by tick */
	for (size_t i = 1; i < ntempo; i++)
		for (size_t j = i; j > 0 && tempos[j - 1].tick > tempos[j].tick; j--)
		{
			struct tempo_change x = tempos[j];
			tempos[j] = tempos[j - 1];
			tempos[j - 1] = x;
		}

	struct _Mix_Music *m = (struct _Mix_Music *)calloc(1, sizeof *m);
	m->events = (struct midi_event *)malloc(nraw * sizeof *m->events);
	m->count = (int)nraw;
	/* ticks to samples, exactly: the time up to a tick is the sum of its tempo segments */
	uint64_t us_ticks = 0;   /* microseconds times the division, up to last_tick */
	uint64_t last_tick = 0;
	uint32_t tempo = 500000;
	size_t ti = 0;
	uint64_t length = 0;
	for (size_t i = 0; i <= nraw; i++)
	{
		const uint64_t target = i < nraw ? raw[i].tick : end_tick;
		while (ti < ntempo && tempos[ti].tick <= target)
		{
			us_ticks += (tempos[ti].tick - last_tick) * tempo;
			last_tick = tempos[ti].tick;
			tempo = tempos[ti++].us_per_quarter;
		}
		const uint64_t at_us_ticks = us_ticks + (target - last_tick) * tempo;
		const uint64_t sample = at_us_ticks * H2_MUSIC_RATE / ((uint64_t)division * 1000000ull);
		if (i < nraw)
		{
			m->events[i].sample = sample;
			m->events[i].status = raw[i].status;
			m->events[i].d1 = raw[i].d1;
			m->events[i].d2 = raw[i].d2;
		}
		else
			length = sample;
	}
	m->length = length;
	free(raw);
	free(tempos);
	return m;
}

/* ------------------------------------------------------------------- the API */

int Mix_SetSoundFonts(const char *paths)
{
	if (!paths || !*paths) return 1;
	char first[512];
	size_t k = 0;
	while (paths[k] && paths[k] != ';' && k < sizeof first - 1) { first[k] = paths[k]; k++; }
	first[k] = 0;
	FILE *f = fopen(first, "rb");
	if (!f) { SDL_SetError("no SoundFont at %s", first); return 0; }
	fseek(f, 0, SEEK_END);
	const long size = ftell(f);
	fseek(f, 0, SEEK_SET);
	uint8_t *data = (uint8_t *)malloc(size > 0 ? (size_t)size : 1);
	const size_t got = size > 0 ? fread(data, 1, (size_t)size, f) : 0;
	fclose(f);
	tsf *font = got == (size_t)size ? tsf_load_memory(data, (int)size) : NULL;
	free(data);
	if (!font) { SDL_SetError("the SoundFont %s could not be read", first); return 0; }
	if (mu.font) tsf_close(mu.font);
	mu.font = font;
	tsf_set_output(font, TSF_STEREO_INTERLEAVED, H2_MUSIC_RATE, 0.0f);
	tsf_set_max_voices(font, 48);
	return 1;
}

Mix_Music *Mix_LoadMUS(const char *file) { (void)file; SDL_SetError("the core plays the game's own MIDI music only"); return NULL; }

Mix_Music *Mix_LoadMUS_RW(SDL_RWops *src, int freesrc)
{
	if (!src) return NULL;
	const Sint64 size = SDL_RWsize(src);
	struct _Mix_Music *m = NULL;
	if (size > 0 && size < (64 << 20))
	{
		uint8_t *data = (uint8_t *)malloc((size_t)size);
		if (data && SDL_RWread(src, data, 1, (size_t)size) == (size_t)size) m = parse_midi(data, (size_t)size);
		free(data);
	}
	if (freesrc) SDL_RWclose(src);
	if (!m) SDL_SetError("not a MIDI file the core can play");
	return m;
}

void Mix_FreeMusic(Mix_Music *music)
{
	if (!music) return;
	if (mu.track == music)
	{
		mu.track = NULL;
		mu.playing = 0;
	}
	free(music->events);
	free(music);
}

/* the controls before a point: how the channels stand when a track is begun there */
static void apply(const struct midi_event *e, int notes)
{
	tsf *f = mu.font;
	const int ch = e->status & 0x0F;
	switch (e->status & 0xF0)
	{
	case 0x90:
		if (!notes) break;
		if (e->d2) tsf_channel_note_on(f, ch, e->d1, e->d2 / 127.0f);
		else tsf_channel_note_off(f, ch, e->d1);
		break;
	case 0x80: if (notes) tsf_channel_note_off(f, ch, e->d1); break;
	case 0xB0: tsf_channel_midi_control(f, ch, e->d1, e->d2); break;
	case 0xC0: tsf_channel_set_presetnumber(f, ch, e->d1, ch == 9); break;
	case 0xE0: tsf_channel_set_pitchwheel(f, ch, e->d1 | e->d2 << 7); break;
	default: break;
	}
}

static void restart_synth(void)
{
	tsf *f = mu.font;
	tsf_reset(f);
	/* channel 10 is the drums, as General MIDI has it */
	tsf_channel_set_bank_preset(f, 9, 128, 0);
}

int Mix_FadeInMusicPos(Mix_Music *music, int loops, int ms, double position)
{
	if (!music || !mu.font) { SDL_SetError(music ? "no SoundFont" : "no music"); return -1; }
	restart_synth();
	mu.track = music;
	mu.loops = loops;
	mu.next = 0;
	mu.pos = 0;
	mu.report = 0;
	mu.faded = 0;
	mu.fade_samples = ms > 0 ? (uint64_t)ms * H2_MUSIC_RATE / 1000 : 0;
	if (position > 0)
	{
		const uint64_t target = (uint64_t)(position * H2_MUSIC_RATE);
		while (mu.next < music->count && music->events[mu.next].sample < target) apply(&music->events[mu.next++], 0);
		mu.pos = target;
	}
	mu.playing = 1;
	return 0;
}

int Mix_FadeInMusic(Mix_Music *music, int loops, int ms) { return Mix_FadeInMusicPos(music, loops, ms, 0); }
int Mix_PlayMusic(Mix_Music *music, int loops) { return Mix_FadeInMusicPos(music, loops, 0, 0); }

int Mix_VolumeMusic(int volume)
{
	const int prev = mu.volume;
	if (volume >= 0) mu.volume = volume > MIX_MAX_VOLUME ? MIX_MAX_VOLUME : volume;
	return prev;
}

int Mix_HaltMusic(void)
{
	if (mu.playing && mu.font) tsf_note_off_all(mu.font);
	mu.playing = 0;
	mu.report = 0;
	return 0;
}

int Mix_PlayingMusic(void) { return mu.playing; }
void Mix_HookMusicFinished(void (*music_finished)(void)) { mu.finished = music_finished; }
int Mix_SetTimidityCfg(const char *path) { (void)path; return 1; }

/* ------------------------------------------------------------------- playing */

void chimera_music_mix(Sint16 *out, int frames)
{
	if (!mu.playing || !mu.track || !mu.font) return;
	float buf[2 * 256];
	while (frames > 0 && mu.playing)
	{
		/* the notes of the events that are due */
		while (mu.next < mu.track->count && mu.track->events[mu.next].sample <= mu.pos) apply(&mu.track->events[mu.next++], 1);
		uint64_t stop = mu.track->length;
		if (mu.next < mu.track->count && mu.track->events[mu.next].sample < stop) stop = mu.track->events[mu.next].sample;
		uint64_t todo = stop > mu.pos ? stop - mu.pos : 0;
		if (todo > (uint64_t)frames) todo = (uint64_t)frames;
		if (todo > 256) todo = 256;
		if (todo)
		{
			tsf_render_float(mu.font, buf, (int)todo, 0);
			for (int i = 0; i < (int)todo; i++)
			{
				int gain = mu.volume;   /* 0 .. 128, then the fade's share of it */
				if (mu.faded < mu.fade_samples) gain = (int)((uint64_t)gain * mu.faded / mu.fade_samples);
				mu.faded++;
				for (int c = 0; c < 2; c++)
				{
					float v = buf[i * 2 + c] * 32767.0f;
					if (v > 32767.0f) v = 32767.0f;
					if (v < -32768.0f) v = -32768.0f;
					int sum = out[i * 2 + c] + (int)v * gain / MIX_MAX_VOLUME;
					out[i * 2 + c] = (Sint16)(sum > 32767 ? 32767 : sum < -32768 ? -32768 : sum);
				}
			}
			out += todo * 2;
			frames -= (int)todo;
			mu.pos += todo;
		}
		if (mu.pos >= mu.track->length)
		{
			if (mu.loops != 0)
			{
				if (mu.loops > 0) mu.loops--;
				restart_synth();
				mu.next = 0;
				mu.pos = 0;
			}
			else
			{
				tsf_note_off_all(mu.font);
				mu.playing = 0;
				mu.report = 1;
			}
		}
	}
}

/* where the game waits: it is told that a track ended */
void chimera_music_report(void)
{
	if (!mu.report) return;
	mu.report = 0;
	if (mu.finished) mu.finished();
}
