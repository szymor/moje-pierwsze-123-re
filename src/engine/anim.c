#include "engine/anim.h"

#include "engine/game.h"

void anim_start(Anim *a, int count, double rate, bool loop)
{
    *a = (Anim){ .count = count, .loop = loop, .started = true };
    anim_set_rate(a, rate);
}

void anim_set_rate(Anim *a, double rate) { a->step = (Sint32)SDL_min(rate * 65536 / GAME_FPS, 65536); }

void anim_go_to(Anim *a, int frame)
{
    a->frame = SDL_clamp(frame, 0, SDL_max(a->count - 1, 0));
    a->position = a->frame << 16;
}

void anim_stop_at(Anim *a, int frame)
{
    anim_go_to(a, frame);
    a->step = 0;
}

bool anim_playing(const Anim *a) { return a->started && a->step && a->count > 0; }

void anim_advance(Anim *a)
{
    if (!anim_playing(a)) return;
    int last = a->frame;
    a->position += a->step;
    if (a->position >> 16 >= a->count) a->position -= a->count << 16;
    a->frame = a->position >> 16;
    if (!a->frame && last == a->count - 1 && !a->loop) a->started = false;
}
