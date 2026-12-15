/* The font and the cursors among the resources of the EXE, docs/formats/res.md. */
#ifndef MP123_FORMATS_RES_H
#define MP123_FORMATS_RES_H

#include <SDL3/SDL_stdinc.h>

/* RASTERFONT: glyphs of 8 pixels width, one byte per row, leftmost pixel in the top bit. */
typedef struct {
    int height, first, count;
    const Uint8 *rows; /* points into the resource */
} Font;

bool font_load(Font *font, const Uint8 *data, size_t size);

typedef struct {
    int hot_x, hot_y, w, h;
    Uint8 *rgba; /* to be released with SDL_free() */
} Cursor;

/* Cursor resources with 1 or 4 bits per pixel, which is all the game has. */
bool cursor_load(Cursor *cursor, const Uint8 *data, size_t size);

#endif
