/* SDL_mixer.h - the part of SDL_mixer's interface the game uses, answered by
 * the core's own mixer (mixer.c).
 *
 * The game plays its sound effects through SDL_mixer: chunks of sound on
 * channels, with a volume for each and a place in the stereo field. The core
 * has no sound device and one thread, so the mixer is a small one of its own,
 * run by the core once a frame for exactly that frame's samples, on top of
 * SDL's own audio conversion code (SDL_BuildAudioCVT). It is not SDL_mixer:
 * the music is MIDI played by a software synthesizer (music.c), nothing else.
 *
 * The names, values and behaviour follow SDL_mixer 2.8's where the game
 * looks at them.
 */
#ifndef CHIMERA_SDL_MIXER_H
#define CHIMERA_SDL_MIXER_H

#include <SDL_audio.h>
#include <SDL_error.h>
#include <SDL_rwops.h>
#include <SDL_stdinc.h>

#ifdef __cplusplus
extern "C" {
#endif

#define SDL_MIXER_MAJOR_VERSION 2
#define SDL_MIXER_MINOR_VERSION 8
#define SDL_MIXER_PATCHLEVEL 1
#define SDL_MIXER_VERSION_ATLEAST(X, Y, Z) \
	((SDL_MIXER_MAJOR_VERSION >= X) && (SDL_MIXER_MAJOR_VERSION > X || SDL_MIXER_MINOR_VERSION >= Y) && \
	 (SDL_MIXER_MAJOR_VERSION > X || SDL_MIXER_MINOR_VERSION > Y || SDL_MIXER_PATCHLEVEL >= Z))

#define MIX_CHANNELS 8
#define MIX_MAX_VOLUME SDL_MIX_MAXVOLUME

typedef enum
{
	MIX_INIT_FLAC = 0x00000001,
	MIX_INIT_MOD = 0x00000002,
	MIX_INIT_MP3 = 0x00000008,
	MIX_INIT_OGG = 0x00000010,
	MIX_INIT_MID = 0x00000020,
	MIX_INIT_OPUS = 0x00000040
} MIX_InitFlags;

typedef struct Mix_Chunk
{
	int allocated;
	Uint8 *abuf;
	Uint32 alen;
	Uint8 volume;
} Mix_Chunk;

typedef struct _Mix_Music Mix_Music;

int Mix_Init(int flags);
void Mix_Quit(void);
int Mix_OpenAudio(int frequency, Uint16 format, int channels, int chunksize);
void Mix_CloseAudio(void);
int Mix_QuerySpec(int *frequency, Uint16 *format, int *channels);
const char *Mix_GetError(void);

int Mix_AllocateChannels(int numchans);
Mix_Chunk *Mix_LoadWAV_RW(SDL_RWops *src, int freesrc);
void Mix_FreeChunk(Mix_Chunk *chunk);
int Mix_Volume(int channel, int volume);
int Mix_VolumeChunk(Mix_Chunk *chunk, int volume);
int Mix_PlayChannel(int channel, Mix_Chunk *chunk, int loops);
void Mix_Pause(int channel);
void Mix_Resume(int channel);
int Mix_HaltChannel(int channel);
int Mix_Playing(int channel);
int Mix_SetPosition(int channel, Sint16 angle, Uint8 distance);
void Mix_ChannelFinished(void (*channel_finished)(int channel));

Mix_Music *Mix_LoadMUS(const char *file);
Mix_Music *Mix_LoadMUS_RW(SDL_RWops *src, int freesrc);
void Mix_FreeMusic(Mix_Music *music);
int Mix_FadeInMusic(Mix_Music *music, int loops, int ms);
int Mix_FadeInMusicPos(Mix_Music *music, int loops, int ms, double position);
int Mix_PlayMusic(Mix_Music *music, int loops);
int Mix_VolumeMusic(int volume);
int Mix_HaltMusic(void);
int Mix_PlayingMusic(void);
void Mix_HookMusicFinished(void (*music_finished)(void));
int Mix_SetSoundFonts(const char *paths);
int Mix_SetTimidityCfg(const char *path);

/* the core's: its own mixer's call for a frame's samples, run by the driver */
void chimera_mixer_run(Uint8 *stream, int len);
/* music.c: the music's samples added to a step's (stereo, signed 16 bits), and the
 * "music finished" report the game asked for, made where the game waits */
void chimera_music_mix(Sint16 *out, int frames);
void chimera_music_report(void);

#ifdef __cplusplus
}
#endif

#endif
