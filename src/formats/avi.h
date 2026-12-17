/* AVI files with one video stream and one PCM sound stream, docs/formats/avi.md. */
#ifndef MP123_FORMATS_AVI_H
#define MP123_FORMATS_AVI_H

#include <SDL3/SDL_audio.h>
#include <SDL3/SDL_stdinc.h>

typedef struct {
    Uint32 offset, size; /* size 0: the picture before it stays */
} AviPicture;

typedef struct {
    char codec[5];
    int width, height, bits;
    Uint32 rate, scale;   /* rate / scale pictures a second */
    int frames;           /* length by the main header; there may be fewer pictures */
    AviPicture *pictures; /* into the file */
    int count;
    SDL_AudioSpec sound;  /* freq 0 if there is none */
    Uint8 *samples;
    Uint32 bytes;
} Avi;

bool avi_load(Avi *avi, const Uint8 *data, size_t size);
void avi_free(Avi *avi);

#endif
