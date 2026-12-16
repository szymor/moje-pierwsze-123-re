/* What tasks 12 and 13 share: carry things to the other side, then say how many there were or are left.
 * docs/tasks/Z12.md, docs/tasks/Z13.md. */
#ifndef MP123_CARRY_H
#define MP123_CARRY_H

#include "screens/screens.h"
#include "screens/task.h"

enum { CARRY_MOST = 10, CARRY_CHOICES = 14, CARRY_READY = 200, CARRY_OUTCOME = 5 };

typedef struct {
    Task task; /* count: how many things there are */
    Sprite panel, stage, thing, unused, numbers[CARRY_CHOICES];
    bool panel_shown;
    int stage_frame; /* 0 both sides to be seen, 1 one side hidden, 2 all on the other side */
    Tiles tiles;
    int looks[CARRY_MOST];
    bool shown[CARRY_MOST], placed[CARRY_MOST];
    int placed_count, dragged;
    bool other_side; /* where the things are in the end */
    bool dragging, over_box;
    SDL_Point pointer;
} Carry;

/* 'number' is the task's number; the bundle is ZADANIA/Z<number>.GFX. */
bool carry_load(Game *g, Carry *c, int number);
void carry_unload(Carry *c);
/* Everything back to the start of the round. */
void carry_reset(Game *g, Carry *c);
void carry_draw_scene(Game *g, Carry *c, const SpriteTarget *still);
/* False while something is carried: then nothing else happens. */
bool carry_draw(Game *g, Carry *c, const SpriteTarget *t);
/* Say how many have been carried. */
void carry_say_count(Game *g, Carry *c);
/* Phase 2, from the start. */
void carry_start_asking(Game *g, Carry *c);
/* The number has been found: show the other side and say the number. */
void carry_answered(Game *g, Carry *c, int number);
void carry_step_outcome(Game *g, Carry *c);
/* A wrong number. */
void carry_mistake(Game *g, Carry *c);
bool carry_take(Game *g, Carry *c, MouseCode code, int x, int y);
/* Follow the pointer, or put the thing down. */
void carry_move(Game *g, Carry *c, MouseCode code, int x, int y);

#endif
