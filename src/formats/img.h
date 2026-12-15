/* IMG pictures, docs/formats/img.md. */
#ifndef MP123_FORMATS_IMG_H
#define MP123_FORMATS_IMG_H

#include <SDL3/SDL_stdinc.h>

enum { IMG_HEADER = 28 };

typedef struct {
    Uint32 payload;         /* bytes after the header */
    int width, height;
    int bpp;                /* 16: little-endian RGB565; 8: mask values, no palette */
    int method;
    int field24, field26;   /* 0 in every file */
    Uint8 *pixels;
    size_t pixel_bytes;
} Img;

/* Decode the picture at the start of data. On failure nothing needs freeing and
 * SDL_GetError() has the reason. */
bool img_load(Img *img, const Uint8 *data, size_t size);
void img_free(Img *img);

/* The LZW variant shared by pictures and animations. Writes exactly out_size bytes from
 * 'codes' codes (clear codes count) and must use up the input. */
bool lzw_decode(const Uint8 *in, size_t in_size, Uint32 codes, Uint8 *out, size_t out_size);

#endif
