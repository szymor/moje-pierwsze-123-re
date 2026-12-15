/* The viewer for pictures and animations: mp123 --view NAME. */
#ifndef MP123_PLAYER_VIEWER_H
#define MP123_PLAYER_VIEWER_H

#include <SDL3/SDL.h>

#include "vfs/vfs.h"

typedef struct Viewer Viewer;

/* Takes over the disc. With 'shot' it saves the frame there and does not open a window. *out must be
 * closed whatever the result. */
SDL_AppResult viewer_open(Viewer **out, Vfs *vfs, const char *view, const char *back, const char *shot, const char *at);
SDL_AppResult viewer_event(Viewer *app, const SDL_Event *event);
void viewer_step(Viewer *app);
void viewer_close(Viewer *app);

#endif
