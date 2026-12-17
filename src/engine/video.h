/* A video over the game's picture. Decoding needs FFmpeg's libavcodec; a build without it opens none. */
#ifndef MP123_ENGINE_VIDEO_H
#define MP123_ENGINE_VIDEO_H

#include "formats/avi.h"
#include "vfs/vfs.h"

typedef struct Video Video;

/* NULL on failure, with the reason in SDL_GetError(). */
Video *video_open(Vfs *vfs, const char *path);
void video_close(Video *v);
const Avi *video_avi(const Video *v);
/* Decode up to this picture, counted from 0. Going back is not possible; after the last one it stays. */
void video_seek(Video *v, int picture);
/* Its RGB565 pixels on a w x h screen. */
void video_draw(const Video *v, Uint16 *out, int w, int h, int x, int y);

#endif
