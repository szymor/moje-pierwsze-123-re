/* Playing position of an animation, separate from its pictures: several objects can share one sprite.
 * docs/formats/sprite.md, "Playing". */
#ifndef MP123_ENGINE_ANIM_H
#define MP123_ENGINE_ANIM_H

#include <SDL3/SDL_stdinc.h>

typedef struct {
    int count;       /* frames */
    int frame;
    Sint32 position; /* 16.16 */
    Sint32 step;     /* per drawing, 16.16 */
    bool loop;
    bool started;
} Anim;

/* From frame 0. The rate is in frames per second. */
void anim_start(Anim *a, int count, double rate, bool loop);
void anim_set_rate(Anim *a, double rate); /* keeps the position */
void anim_go_to(Anim *a, int frame); /* and play on from there */
void anim_stop_at(Anim *a, int frame);
bool anim_playing(const Anim *a);
/* Once per drawing. An animation that is played once goes back to frame 0 at its end and stops. */
void anim_advance(Anim *a);

#endif
