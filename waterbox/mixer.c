/* mixer.c - the core's own sound mixer, in the place of SDL_mixer (see
 * compat/SDL_mixer.h).
 *
 * The game gives it chunks (a sound effect each, converted to the device's
 * format when it is loaded) and plays them on channels. The mixer is the
 * audio callback the core's audio device calls once a frame for that frame's
 * samples (seams.c, h2-driver.cpp), so nothing here runs on another thread
 * and nothing waits.
 *
 * What the game uses of SDL_mixer's channels is reproduced: eight channels by
 * default, a volume for each channel and for each chunk (0 to 128), pausing,
 * looping, "a channel has finished" told to the game after the samples that
 * ended it were mixed, and the place of a sound (an angle and a distance) as
 * stereo pan and loudness. There is no music: a track is accepted and
 * "plays" in silence until it is halted.
 */
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include <SDL.h>

#include "SDL_mixer.h"

struct channel
{
	Mix_Chunk *chunk;
	Uint32 pos;       /* byte offset into the chunk */
	int loops;        /* -1: forever */
	int playing;
	int paused;
	int volume;       /* 0 .. 128 */
	int left, right;  /* the place of the sound, 0 .. 255 each; 255 is no change */
	int near;         /* distance, 255: no change */
};

static struct
{
	int open;
	SDL_AudioSpec spec;
	struct channel *chan;
	int nchan;
	void (*channel_finished)(int);
	void (*music_finished)(void);
	int music_volume;
	int music_playing;
	char error[128];
} m;

static int music_dummy;

const char *Mix_GetError(void) { return SDL_GetError(); }

int Mix_Init(int flags) { (void)flags; return 0; }
void Mix_Quit(void) {}
int Mix_SetSoundFonts(const char *paths) { (void)paths; return 1; }
int Mix_SetTimidityCfg(const char *path) { (void)path; return 1; }

static void mix_callback(void *userdata, Uint8 *stream, int len)
{
	(void)userdata;
	chimera_mixer_run(stream, len);
}

int Mix_OpenAudio(int frequency, Uint16 format, int channels, int chunksize)
{
	if (m.open)
	{
		m.open++;
		return 0;
	}
	SDL_AudioSpec want;
	SDL_zero(want);
	want.freq = frequency;
	want.format = format;
	want.channels = (Uint8)channels;
	want.samples = (Uint16)chunksize;
	want.callback = mix_callback;
	if (SDL_OpenAudio(&want, &m.spec) < 0) return -1;
	m.open = 1;
	m.nchan = 0;
	m.chan = NULL;
	m.music_volume = MIX_MAX_VOLUME;
	Mix_AllocateChannels(MIX_CHANNELS);
	return 0;
}

void Mix_CloseAudio(void)
{
	if (!m.open) return;
	if (--m.open) return;
	SDL_CloseAudio();
	free(m.chan);
	m.chan = NULL;
	m.nchan = 0;
}

int Mix_QuerySpec(int *frequency, Uint16 *format, int *channels)
{
	if (!m.open) return 0;
	if (frequency) *frequency = m.spec.freq;
	if (format) *format = m.spec.format;
	if (channels) *channels = m.spec.channels;
	return m.open;
}

int Mix_AllocateChannels(int numchans)
{
	if (numchans < 0 || numchans == m.nchan) return m.nchan;
	struct channel *c = (struct channel *)realloc(m.chan, (size_t)(numchans ? numchans : 1) * sizeof *c);
	if (!c) return m.nchan;
	for (int i = m.nchan; i < numchans; i++)
	{
		memset(&c[i], 0, sizeof c[i]);
		c[i].volume = MIX_MAX_VOLUME;
		c[i].left = c[i].right = c[i].near = 255;
	}
	m.chan = c;
	m.nchan = numchans;
	return m.nchan;
}

Mix_Chunk *Mix_LoadWAV_RW(SDL_RWops *src, int freesrc)
{
	if (!src) return NULL;
	SDL_AudioSpec wave;
	Uint8 *buf = NULL;
	Uint32 len = 0;
	if (!SDL_LoadWAV_RW(src, freesrc, &wave, &buf, &len)) return NULL;
	SDL_AudioCVT cvt;
	const int built = SDL_BuildAudioCVT(&cvt, wave.format, wave.channels, wave.freq, m.spec.format, m.spec.channels, m.spec.freq);
	if (built < 0)
	{
		SDL_FreeWAV(buf);
		return NULL;
	}
	Mix_Chunk *chunk = (Mix_Chunk *)malloc(sizeof *chunk);
	if (!chunk)
	{
		SDL_FreeWAV(buf);
		return NULL;
	}
	if (built == 0)
	{
		/* already in the device's format */
		chunk->abuf = (Uint8 *)malloc(len ? len : 1);
		memcpy(chunk->abuf, buf, len);
		chunk->alen = len;
	}
	else
	{
		cvt.len = (int)len;
		cvt.buf = (Uint8 *)malloc((size_t)len * (size_t)cvt.len_mult);
		memcpy(cvt.buf, buf, len);
		SDL_ConvertAudio(&cvt);
		chunk->abuf = cvt.buf;
		chunk->alen = (Uint32)cvt.len_cvt;
	}
	SDL_FreeWAV(buf);
	chunk->allocated = 1;
	chunk->volume = MIX_MAX_VOLUME;
	return chunk;
}

void Mix_FreeChunk(Mix_Chunk *chunk)
{
	if (!chunk) return;
	/* a channel still playing it stops (and is not reported: it is the game's doing) */
	for (int i = 0; i < m.nchan; i++)
		if (m.chan[i].chunk == chunk)
		{
			m.chan[i].chunk = NULL;
			m.chan[i].playing = 0;
		}
	if (chunk->allocated) free(chunk->abuf);
	free(chunk);
}

int Mix_Volume(int channel, int volume)
{
	if (channel == -1)
	{
		int sum = 0;
		for (int i = 0; i < m.nchan; i++) sum += Mix_Volume(i, volume);
		return m.nchan ? sum / m.nchan : 0;
	}
	if (channel < 0 || channel >= m.nchan) return 0;
	const int prev = m.chan[channel].volume;
	if (volume >= 0)
		m.chan[channel].volume = volume > MIX_MAX_VOLUME ? MIX_MAX_VOLUME : volume;
	return prev;
}

int Mix_VolumeChunk(Mix_Chunk *chunk, int volume)
{
	if (!chunk) return -1;
	const int prev = chunk->volume;
	if (volume >= 0) chunk->volume = (Uint8)(volume > MIX_MAX_VOLUME ? MIX_MAX_VOLUME : volume);
	return prev;
}

int Mix_PlayChannel(int channel, Mix_Chunk *chunk, int loops)
{
	if (!chunk || !m.open) { SDL_SetError("Tried to play a NULL chunk"); return -1; }
	if (channel < 0)
	{
		for (channel = 0; channel < m.nchan; channel++)
			if (!m.chan[channel].playing) break;
		if (channel == m.nchan) { SDL_SetError("No free channels available"); return -1; }
	}
	else if (channel >= m.nchan)
		return -1;
	struct channel *c = &m.chan[channel];
	c->chunk = chunk;
	c->pos = 0;
	c->loops = loops;
	c->playing = 1;
	c->paused = 0;
	c->left = c->right = c->near = 255;
	return channel;
}

void Mix_Pause(int channel)
{
	for (int i = 0; i < m.nchan; i++)
		if ((channel == -1 || channel == i) && m.chan[i].playing) m.chan[i].paused = 1;
}

void Mix_Resume(int channel)
{
	for (int i = 0; i < m.nchan; i++)
		if (channel == -1 || channel == i) m.chan[i].paused = 0;
}

int Mix_HaltChannel(int channel)
{
	for (int i = 0; i < m.nchan; i++)
		if ((channel == -1 || channel == i) && m.chan[i].playing)
		{
			m.chan[i].playing = 0;
			m.chan[i].paused = 0;
			if (m.channel_finished) m.channel_finished(i);
		}
	return 0;
}

int Mix_Playing(int channel)
{
	int n = 0;
	for (int i = 0; i < m.nchan; i++)
		if ((channel == -1 || channel == i) && m.chan[i].playing) n++;
	return n;
}

/* The place of a sound: the angle is in degrees, 0 in front and 90 on the right, the distance 0 (near)
 * to 255 (far). Stereo only (the device is). Pan by the sine of the angle, loudness by the distance. */
int Mix_SetPosition(int channel, Sint16 angle, Uint8 distance)
{
	if (channel < 0 || channel >= m.nchan) { SDL_SetError("Invalid channel number"); return 0; }
	struct channel *c = &m.chan[channel];
	if (angle == 0 && distance == 0)
	{
		c->left = c->right = c->near = 255;
		return 1;
	}
	int a = angle % 360;
	if (a < 0) a += 360;
	const double rad = (double)a * 3.14159265358979323846 / 180.0;
	const double pan = sin(rad); /* -1 left, +1 right */
	c->left = (int)(255.0 * (1.0 - (pan > 0 ? pan : 0)));
	c->right = (int)(255.0 * (1.0 + (pan < 0 ? pan : 0)));
	c->near = 255 - (int)distance;
	return 1;
}

void Mix_ChannelFinished(void (*channel_finished)(int channel)) { m.channel_finished = channel_finished; }

/* ------------------------------------------------------------------ music */

Mix_Music *Mix_LoadMUS(const char *file) { (void)file; SDL_SetError("the core has no music"); return NULL; }
Mix_Music *Mix_LoadMUS_RW(SDL_RWops *src, int freesrc)
{
	(void)src; (void)freesrc;
	return (Mix_Music *)&music_dummy;
}
void Mix_FreeMusic(Mix_Music *music) { (void)music; }
int Mix_FadeInMusic(Mix_Music *music, int loops, int ms) { (void)music; (void)loops; (void)ms; m.music_playing = 1; return 0; }
int Mix_FadeInMusicPos(Mix_Music *music, int loops, int ms, double position) { (void)position; return Mix_FadeInMusic(music, loops, ms); }
int Mix_PlayMusic(Mix_Music *music, int loops) { return Mix_FadeInMusic(music, loops, 0); }
int Mix_VolumeMusic(int volume)
{
	const int prev = m.music_volume;
	if (volume >= 0) m.music_volume = volume > MIX_MAX_VOLUME ? MIX_MAX_VOLUME : volume;
	return prev;
}
int Mix_HaltMusic(void) { m.music_playing = 0; return 0; }
int Mix_PlayingMusic(void) { return m.music_playing; }
void Mix_HookMusicFinished(void (*music_finished)(void)) { m.music_finished = music_finished; }

/* ------------------------------------------------------------------ mixing */

static Sint16 clamp16(int v) { return (Sint16)(v > 32767 ? 32767 : v < -32768 ? -32768 : v); }

void chimera_mixer_run(Uint8 *stream, int len)
{
	memset(stream, 0, (size_t)len);
	if (!m.open || m.spec.format != AUDIO_S16SYS || m.spec.channels != 2) return;
	int finished[64];
	int nfinished = 0;
	for (int i = 0; i < m.nchan; i++)
	{
		struct channel *c = &m.chan[i];
		if (!c->playing || c->paused || !c->chunk) continue;
		Sint16 *out = (Sint16 *)stream;
		const int frames = len / 4;
		for (int f = 0; f < frames; f++)
		{
			if (c->pos + 4 > c->chunk->alen)
			{
				if (c->loops == 0 || c->chunk->alen < 4)
				{
					c->playing = 0;
					if (nfinished < 64) finished[nfinished++] = i;
					break;
				}
				if (c->loops > 0) c->loops--;
				c->pos = 0;
			}
			const Sint16 *in = (const Sint16 *)(c->chunk->abuf + c->pos);
			const int vol = c->volume * c->chunk->volume / MIX_MAX_VOLUME;
			int l = in[0] * vol / MIX_MAX_VOLUME;
			int r = in[1] * vol / MIX_MAX_VOLUME;
			l = l * c->left / 255 * c->near / 255;
			r = r * c->right / 255 * c->near / 255;
			out[f * 2] = clamp16(out[f * 2] + l);
			out[f * 2 + 1] = clamp16(out[f * 2 + 1] + r);
			c->pos += 4;
		}
		/* a one-shot ends the moment its last sample was taken */
		if (c->playing && c->loops == 0 && c->pos >= c->chunk->alen)
		{
			c->playing = 0;
			if (nfinished < 64) finished[nfinished++] = i;
		}
	}
	for (int k = 0; k < nfinished; k++)
		if (m.channel_finished) m.channel_finished(finished[k]);
}
