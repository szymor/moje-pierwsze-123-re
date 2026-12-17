#include "engine/audio.h"

#include "engine/game.h"

enum { FADE_STEPS = GAME_FPS / 2 }; /* 20 steps of 25 ms in the original (0x443100) */

/* The original's volume table (0x475a78) has half the decibels of a linear one. */
static float gain(int volume) { return SDL_sqrtf((float)SDL_clamp(volume, 0, 100) / 100); }

static Uint8 *load(Vfs *vfs, const char *folder, const char *name, SDL_AudioSpec *spec, Uint32 *bytes)
{
    char path[64];
    size_t size;
    SDL_snprintf(path, sizeof path, "%s/%s.WAV", folder, name);
    Uint8 *file = vfs_read_game(vfs, path, &size), *data = NULL;
    if (!file || !SDL_LoadWAV_IO(SDL_IOFromConstMem(file, size), true, spec, &data, bytes)) {
        SDL_Log("%s: %s", path, SDL_GetError());
        data = NULL;
    }
    SDL_free(file);
    return data;
}

void audio_open(Audio *a, Vfs *vfs, bool device)
{
    SDL_zerop(a);
    a->vfs = vfs;
    a->effects_on = a->music_on = true;
    if (!device) return;
    if (SDL_InitSubSystem(SDL_INIT_AUDIO)) a->device = SDL_OpenAudioDevice(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, NULL);
    if (a->device) {
        a->effect = SDL_CreateAudioStream(NULL, NULL);
        a->music = SDL_CreateAudioStream(NULL, NULL);
    }
    if (!a->effect || !a->music) {
        SDL_Log("no sound: %s", SDL_GetError());
        audio_close(a);
    }
}

void audio_close(Audio *a)
{
    SDL_DestroyAudioStream(a->effect);
    SDL_DestroyAudioStream(a->music);
    if (a->device) SDL_CloseAudioDevice(a->device);
    SDL_free(a->music_data);
    a->effect = a->music = NULL;
    a->device = 0;
    a->music_data = NULL;
}

/* A stream takes its format when it is bound to the device. */
static void send(Audio *a, SDL_AudioStream *stream, const SDL_AudioSpec *spec, const Uint8 *data, Uint32 bytes)
{
    if (!stream) return;
    if (!SDL_GetAudioStreamDevice(stream) && !SDL_BindAudioStream(a->device, stream)) return;
    SDL_SetAudioStreamFormat(stream, spec, NULL);
    SDL_PutAudioStreamData(stream, data, (int)bytes);
}

void audio_stop(Audio *a)
{
    if (a->effect) SDL_ClearAudioStream(a->effect);
    a->name[0] = 0;
    a->steps_left = 0;
}

static void start(Audio *a, const char *name, const SDL_AudioSpec *spec, const Uint8 *data, Uint32 bytes, int volume)
{
    if (a->effect) {
        SDL_SetAudioStreamGain(a->effect, gain(volume));
        send(a, a->effect, spec, data, bytes);
        SDL_FlushAudioStream(a->effect);
    }
    Uint64 samples = bytes / SDL_max(SDL_AUDIO_FRAMESIZE(*spec), 1);
    a->steps = a->steps_left = (int)(samples * GAME_FPS / (Uint64)SDL_max(spec->freq, 1)) + 1;
    a->second = SDL_max(spec->freq, 1) * SDL_AUDIO_FRAMESIZE(*spec);
    SDL_strlcpy(a->name, name, sizeof a->name);
}

void audio_play_samples(Audio *a, const char *name, const SDL_AudioSpec *spec, const Uint8 *data, Uint32 bytes)
{
    audio_stop(a);
    if (bytes) start(a, name, spec, data, bytes, 100);
}

int audio_heard(const Audio *a)
{
    if (!a->effect || !a->steps_left) return -1;
    return a->steps - 1 - (int)((Sint64)SDL_GetAudioStreamQueued(a->effect) * GAME_FPS / a->second);
}

bool audio_play(Audio *a, const char *name, int volume)
{
    audio_stop(a);
    if (!a->effects_on) return true;
    SDL_AudioSpec spec;
    Uint32 bytes;
    Uint8 *data = load(a->vfs, "WAV", name, &spec, &bytes);
    if (!data) return false;
    start(a, name, &spec, data, bytes, volume);
    SDL_free(data);
    return true;
}

void audio_music(Audio *a, const char *name, int volume)
{
    SDL_strlcpy(a->music_wanted, name, sizeof a->music_wanted);
    a->wanted_volume = volume;
    if (!a->music_on || SDL_strcmp(a->music_name, name) == 0) return;
    SDL_free(a->music_data);
    if (a->music) SDL_ClearAudioStream(a->music);
    a->music_name[0] = 0;
    a->music_data = load(a->vfs, "MUZYKA", name, &a->music_spec, &a->music_bytes);
    if (!a->music_data) return;
    SDL_strlcpy(a->music_name, name, sizeof a->music_name);
    a->music_volume = volume;
    a->fade = 0;
    if (a->music) SDL_SetAudioStreamGain(a->music, gain(volume));
}

static void end_music(Audio *a)
{
    if (a->music) SDL_ClearAudioStream(a->music);
    SDL_free(a->music_data);
    a->music_data = NULL;
    a->music_name[0] = 0;
    a->fade = 0;
}

void audio_switch_music(Audio *a, bool on)
{
    char name[sizeof a->music_wanted];
    a->music_on = on;
    if (!on) end_music(a);
    SDL_strlcpy(name, a->music_wanted, sizeof name);
    if (on && name[0]) audio_music(a, name, a->wanted_volume);
}

void audio_music_stop(Audio *a)
{
    a->music_wanted[0] = 0;
    if (a->music_name[0] && !a->fade) a->fade = FADE_STEPS;
}

void audio_step(Audio *a)
{
    if (a->steps_left > 0 && --a->steps_left == 0) a->name[0] = 0;
    if (a->fade > 0) {
        a->fade--;
        if (a->music) SDL_SetAudioStreamGain(a->music, gain(a->fade * 100 / FADE_STEPS));
        if (a->fade) return;
        end_music(a);
    }
    if (a->music && a->music_data) {
        int second = a->music_spec.freq * SDL_AUDIO_FRAMESIZE(a->music_spec);
        if (SDL_GetAudioStreamQueued(a->music) < second)
            send(a, a->music, &a->music_spec, a->music_data, a->music_bytes);
    }
}
