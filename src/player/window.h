/* The window: a 640x480 frame in RGB565, scaled with its proportions kept. */
#ifndef MP123_PLAYER_WINDOW_H
#define MP123_PLAYER_WINDOW_H

#include <SDL3/SDL.h>

#include "engine/screen_size.h"

typedef struct {
    SDL_Window *window;
    SDL_Renderer *renderer;
    SDL_Texture *texture;
    bool smooth;
} Window;

bool window_open(Window *w, const char *title);
void window_show(Window *w, const Uint16 *frame);
void window_smooth(Window *w);
void window_fullscreen(Window *w);
void window_close(Window *w);
bool window_save(Uint16 *frame, const char *path); /* as a BMP; needs no window */

#endif
