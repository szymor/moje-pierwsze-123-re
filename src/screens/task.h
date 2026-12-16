/* What all tasks share, docs/re/tasks.md. A task's own data starts with a Task. */
#ifndef MP123_SCREENS_TASK_H
#define MP123_SCREENS_TASK_H

#include "engine/anim.h"
#include "engine/game.h"

#include <SDL3/SDL_rect.h>

enum { PHASE_SPEAK = -1, PHASE_INTRODUCE = -2, PHASE_PARTS = -3, PHASE_INTRODUCE_THIRD = -20, PHASE_FINISHED = 999 };

enum { COMMAND_MODE_A = 0x159, COMMAND_MODE_B, COMMAND_REPEAT, COMMAND_AGAIN, COMMAND_NEW, COMMAND_BACK };

enum { TASK_BUTTONS = 6, KEEP = -1 };

/* The phases that most tasks have. */
enum { GUESS, GUESSED, COUNT, RESULT };
enum { START = 100, CHOOSE = 200 };

/* One part of a longer explanation: frames from-to of an animation, with a recording. Without an animation the last
 * one goes on. Unless from < to, or to is -1 for the end, the picture stands still until the recording is over. The
 * list ends with both at -1. */
typedef struct {
    const char *anim, *sound;
    int from, to;
} TaskPart;

typedef struct {
    int phase, step;
    int count;            /* the number the round is about */
    bool mode_a;
    int mistakes;
    int seconds;          /* since the mouse was last used */
    int x, y;             /* of the figure */

    Sprite figure;
    Anim anim;
    SpriteLayer layer;
    char name[16];        /* the figure's animation, "" if none */
    bool name_spoken;     /* it came with task_speak() */

    int saved_phase, saved_step;
    char saved_name[16], speak_anim[16], speak_sound[16];
    ButtonState saved_buttons[TASK_BUTTONS];
    int blink;
    const TaskPart *part;
    bool part_waits;      /* for the last recording */
} Task;

bool task_load(Game *g, Task *t);
/* With other pictures and recordings for the first two buttons; their commands stay the same. */
bool task_load_modes(Game *g, Task *t, int picture, const char *sound_a, const char *sound_b);
/* The same for all six. */
bool task_load_buttons(Game *g, Task *t, const int *pictures, const char *const *sounds);
void task_free(Task *t);
void task_play(Game *g, Task *t, const char *name, bool moving); /* SEQ/name.SEQ for the figure */
/* Speech and the figure's animation are over, and the picture is up to date (0x43d2f0). */
bool task_done(const Game *g, const Task *t);
void task_replay(Game *g, Task *t); /* the figure's animation once more */
/* Like task_done(), but the figure stops one frame before its last (0x43d380 with -2). */
bool task_nearly_done(const Game *g, Task *t);
bool task_done_at(const Game *g, Task *t, int frame); /* the same with another frame to stop at */
/* 1 on, 0 off, KEEP as it is. */
void task_set_buttons(Game *g, int b1, int b2, int b3, int b4, int b5, int b6);
void task_speak(Game *g, Task *t, const char *anim, const char *sound); /* then go on where it was */
void task_say(Game *g, Task *t, const char *anim, const char *sound); /* the same; the figure keeps its last pose */
void task_introduce_modes(Game *g, Task *t);
void task_introduce_third(Game *g, Task *t);
void task_hide_modes(Game *g); /* for tasks without modes */
void task_play_parts(Game *g, Task *t, const TaskPart *parts); /* then go on where it was */
bool task_mouse(Game *g, Task *t, MouseCode code, int x, int y);
void task_second(Game *g, Task *t); /* counts, and goes back to the map after the end */
void task_draw(Game *g, Task *t, const SpriteTarget *target);
void task_finish(Game *g, Task *t);
void task_remove_figure(Task *t);
void task_stand_still(Task *t);
/* Something held with the mouse: its middle at the pointer, but never beyond the screen. */
void task_draw_carried(const SpriteTarget *t, Sprite *s, int frame, SDL_Point pointer, bool full);
/* Pictures of a task in the order of its bundle; img first, then 'count' sprites one after the other. */
bool task_load_bundle(Game *g, const char *path, Sprite *const *sprites, int count);

/* rand() scaled like the original does it, 0 to n - 1. n itself comes out once in 32768 times, which the
 * original mostly does not expect; here it becomes n - 1. */
int task_random(Game *g, int n);
void task_random_frame(Game *g, Anim *a);

/* As task_random(), with the odd n left in, for places where it does no harm. */
int task_scaled(Game *g, int n);

/* Choose places[i] inside 'area' (its size is the range of the corner) so that a w by h picture touches none of
 * those before. With 'keep' the old place is tried first. */
void task_scatter(Game *g, SDL_Point *places, int i, SDL_Rect area, int w, int h, bool keep);

/* Numbers to choose from: six on the panel in most tasks. */
enum { TILES = 6, MOST_TILES = 25 };
typedef struct {
    int count;
    Sprite *sprites[MOST_TILES];
    Anim anims[MOST_TILES];
    Uint32 ended; /* a bit for every tile that has moved since the last full redraw */
} Tiles;

void tiles_reset(Tiles *tiles);
void tiles_draw_resting(Tiles *tiles, const SpriteTarget *t);
/* Draw the pressed one, the task's step. True when it has ended. */
bool tiles_play(Game *g, Tiles *tiles, int tile, const SpriteTarget *t);
/* Draw those that move, and go on with them. One that has ended stays on top until the next full redraw. */
void tiles_draw_moving(Game *g, Tiles *tiles, const SpriteTarget *t);
void tiles_draw(Tiles *tiles, int tile, const SpriteTarget *t);
int tiles_hit(const Tiles *tiles, int x, int y); /* -1 if none */
void tiles_start(Tiles *tiles, int tile, bool loop); /* the others stop */
void tiles_go(Tiles *tiles, int tile, bool loop); /* the others go on */
bool tiles_mouse(Game *g, Task *task, Tiles *tiles, MouseCode code, int x, int y);

/* One more counted, but not the last: "Z%02d_8M" + DLICZn, and button 4 goes on. */
void task_counted(Game *g, Task *t);
void task_start_result(Game *g, Task *t); /* the last one was counted */
/* Praise after the count: steps 100 to 103, then the task is finished. */
void task_step_result(Game *g, Task *t);
/* The large number turning beside it. */
void task_draw_number(Game *g, Anim *a, Sprite *s, const SpriteTarget *t);
/* A press on something counted before, or wrong: the third one in mode A gets a comment. */
void task_mistake(Game *g, Task *t);
/* Reminders while counting (phase 2): after 30 s, in mode A also after 60 s. */
void task_remind(Game *g, Task *t);
/* Number the task's recordings start with: 3 for DZ3L1, Z3DLS2 and Z03_8M. */
int task_number(const Game *g);
/* Start an animation and a recording: "DZ%dL1". */
void task_tell(Game *g, Task *t, const char *pattern);
void task_tell_aside(Game *g, Task *t, const char *pattern); /* the same with task_speak */

void task_describe(const Task *t, char *out, size_t size);

#endif
