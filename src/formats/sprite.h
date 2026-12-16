/* Animations (ASPR, ACSP, SPRT), docs/formats/sprite.md. */
#ifndef MP123_FORMATS_SPRITE_H
#define MP123_FORMATS_SPRITE_H

#include <SDL3/SDL_stdinc.h>

#include "formats/chunk.h"

enum { SPRITE_FPS = 9 }; /* the rate of every speech animation (0x470400) */

typedef struct {
    int x, y, w, h;
    const Uint8 *data; /* packed if the kind is ACSP */
    size_t size;
} SpriteFrame;

typedef struct {
    ChunkKind kind;
    Uint32 width, height;
    Uint32 declared;     /* frames according to the header; more than 'count' if the file is cut off */
    int count;
    SpriteFrame *frames;
    int shown;           /* frame on the screen, -1 before the first */
    Uint8 *data;         /* own copy of the file */
    Uint8 *unpacked;     /* rows of the last ACSP frame */
    size_t unpacked_size;
} Sprite;

/* Two of the original's routines take soft pixels for RGB555: that for the clouds only in runs of one colour
 * (0x4452c0), that for the curtain in task 24 everywhere, and there red is wrong in another way too (0x424c60). */
typedef enum { FAULT_NONE, FAULT_RUNS, FAULT_ALL } SpriteFault;

/* RGB565 pictures of the same size. The background is the scene without this sprite. */
typedef struct {
    Uint16 *pixels;
    const Uint16 *background;
    int w, h;
    SpriteFault fault;
    bool half;         /* half the weight, for things already counted (0x45d210) */
} SpriteTarget;

/* On failure nothing needs freeing and SDL_GetError() has the reason. */
bool sprite_load(Sprite *s, const Uint8 *data, size_t size);
void sprite_free(Sprite *s);

/* Unpack and check the rows of a frame. They stay valid until the next call for this sprite. */
bool sprite_rows(Sprite *s, int frame, const Uint8 **rows, size_t *size);

/* Replace the shown frame with another one, with the sprite's corner at x, y. The frames of an ACSP
 * only hold changes, so the ones in between are drawn too. A damaged frame is left out: the picture
 * before it stays, and the result is false. */
bool sprite_show(Sprite *s, int frame, const SpriteTarget *t, int x, int y);

/* Draw one whole frame without erasing anything. Not for ACSP, whose frames hold only changes. */
bool sprite_draw(Sprite *s, int frame, const SpriteTarget *t, int x, int y);

/* What an animation has drawn so far, apart from the scene behind it. Weight 0 shows the scene. */
typedef struct {
    Uint16 *pixels;
    Uint8 *weight;
    int w, h;
} SpriteLayer;

/* Bring the layer from s->shown to another frame. Going back draws the earlier frame over the later one,
 * as the original does. A damaged frame is left out, and the result is false. */
bool sprite_to_layer(Sprite *s, int frame, const SpriteLayer *layer, int x, int y);
void sprite_layer_clear(Sprite *s, const SpriteLayer *layer);
/* Mix the layer with the target's background. The layer must have the target's size. */
void sprite_layer_draw(const SpriteLayer *layer, const SpriteTarget *t);

/* Frame to show at a moment of the sound that goes with the animation. */
int sprite_frame_at(const Sprite *s, Uint64 samples, int rate);

#endif
