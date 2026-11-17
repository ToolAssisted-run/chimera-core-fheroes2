/* h2-driver.h - fheroes2 (Heroes of Might and Magic II) as a machine that is
 * stepped.
 *
 * The same driver is compiled for the miniBox guest and for the native
 * reference (run-native); wbx-entry.c puts the guest ABI on top of it.
 *
 * Wire format (waterbox.config "input", same order): the mouse's three
 * buttons and its wheel, then the keyboard's keys the game reacts to
* (input-names.h, written by gen-config.py), and two axes: the pointer's
 * place across and down the picture, 0 to 65535 each.
 */
#ifndef H2_DRIVER_H
#define H2_DRIVER_H

#include <stdint.h>

#include "input-names.h"

#ifdef __cplusplus
extern "C" {
#endif

/* stereo, 44100 frames a second; one step is one sixtieth of a second, 735 frames */
#define H2_AUDIO_RATE 44100
#define H2_FPS 60
#define H2_AUDIO_SAMPLES (H2_AUDIO_RATE / H2_FPS)

/* the picture: the game's window, as large as its resolution setting (the
 * game's own options screen can change it), at most this */
#define H2_MAX_W 1920
#define H2_MAX_H 1200

/* what the settings say (h2-settings.c) */
struct h2_settings
{
	int64_t start_time;     /* the calendar at power-on, seconds since 1970 (UTC) */
	uint64_t random_seed;
	int width, height;      /* the game's resolution */
	int heroes_speed, ai_speed, battle_speed;
};
void h2_settings_read(struct h2_settings *s);

/* 0 on failure, with the reason in err (a key of the language tables) */
int h2drv_init(char *err, int errsize);
void h2drv_set_button(int index, int down);
void h2drv_set_axis(int index, int value);
/* runs the game through its next sixtieth of a second */
void h2drv_frame(int render);
const uint32_t *h2drv_video(int *w, int *h);
const int16_t *h2drv_audio(int *samples);   /* stereo frames, left then right */
int h2drv_input_was_read(void);
uint64_t h2drv_frames(void);
uint64_t h2drv_clock_ns(void);

/* the calls the seams answer (seams.c, from the driver's state) */
void h2drv_audio_open(void (*cb)(void *, uint8_t *, int), void *user);
void h2drv_event_polled(void);
int h2drv_modifiers(void);
void h2drv_present(void *renderer);
void h2drv_renderer_gone(void *renderer);
int h2drv_on_game_stack(void);
void h2drv_game_exit(int code);

/* game-state.cpp: the property block and the table */
void gamestate_from_game(void);
void gamestate_to_game(void);
int h2drv_domain_count(void);
const char *h2drv_domain_name(int i);
uint8_t *h2drv_domain_ptr(int i);
int64_t h2drv_domain_size(int i);
int h2drv_domain_writable(int i);
const char *h2drv_game_properties(void);

/* the files the game wrote (its saved games) for Emulator > Export Save Data */
int32_t h2vfs_saves_count(void);
const char *h2vfs_saves_name(int32_t i);
int64_t h2vfs_saves_size(int32_t i);
const uint8_t *h2vfs_saves_data(int32_t i);

#ifdef __cplusplus
}
#endif

#endif
