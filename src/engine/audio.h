/* Music, and one slot for speech and effects, docs/re/sound.md.
 * How long a sound lasts is counted in steps of the game, so the game runs the same without a sound device. */
#ifndef MP123_ENGINE_AUDIO_H
#define MP123_ENGINE_AUDIO_H

#include <SDL3/SDL.h>

#include "vfs/vfs.h"

typedef struct {
    Vfs *vfs;
    SDL_AudioDeviceID device;  /* 0 if there is no sound */
    SDL_AudioStream *effect, *music;
    bool effects_on, music_on;
    char name[32];             /* file name without folder and ending, "" if silent */
    int steps_left, steps;     /* to the end, in all */
    int second;                /* bytes */
    char music_name[32], music_wanted[32];
    int wanted_volume;
    Uint8 *music_data;
    Uint32 music_bytes;
    SDL_AudioSpec music_spec;
    int music_volume, fade;    /* steps of fading left */
} Audio;

/* Opens the device if asked to; without one everything else still works. */
void audio_open(Audio *a, Vfs *vfs, bool device);
void audio_close(Audio *a);
/* WAV/name.WAV with a volume of 0-100. Stops what the slot plays. False if there is no such file. */
bool audio_play(Audio *a, const char *name, int volume);
/* The sound of a video, at full volume. Plays with effects switched off too. */
void audio_play_samples(Audio *a, const char *name, const SDL_AudioSpec *spec, const Uint8 *data, Uint32 bytes);
/* Steps since the sound began, by what the device has taken. -1 without a device or sound. */
int audio_heard(const Audio *a);
void audio_stop(Audio *a);
static inline bool audio_playing(const Audio *a) { return a->steps_left > 0; }
/* MUZYKA/name.WAV, for ever. Does nothing if it is playing already. */
void audio_music(Audio *a, const char *name, int volume);
/* Fade out. True while the fading, during which the original stands still, goes on. */
void audio_music_stop(Audio *a);
/* Switch the music; back on, the screen's own starts again. */
void audio_switch_music(Audio *a, bool on);
static inline bool audio_fading(const Audio *a) { return a->fade > 0; }
void audio_step(Audio *a);

#endif
