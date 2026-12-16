/* Task 17: sixteen is four, four and eight. docs/tasks/Z17.md. */
#include "screens/screens.h"
#include "screens/task.h"

enum { NUMBER = 16, THINGS = 20, GROUPS = 3, CHOICES = 18, OUTCOME = 5, FIGURE_Y = -40 };
enum { CARRY = 198, CARRYING = 200, READY = 300, OPENING_ANSWER = 2 /* three */ };

typedef struct {
    SDL_Point at;
    bool shown, placed, missed;
} Thing;

typedef struct {
    Task task;
    Sprite panel, stage, thing, numbers[CHOICES];
    bool panel_shown, stage_shown;
    Tiles tiles;
    Thing things[THINGS];
    int in_group[GROUPS];
    int dragged;
    bool dragging, full;
    SDL_Point pointer;
} Z17;

/* Where a thing may be dropped (0x419840), how many go there, and where they then lie (0x473278). */
static const struct {
    SDL_Rect zone;
    int room;
    SDL_Point places[8];
} groups[GROUPS] = {
    { { 192, 245, 164, 147 }, 4, { { 218, 333 }, { 299, 333 }, { 218, 362 }, { 299, 362 } } },
    { { 364, 237, 114, 167 }, 4, { { 378, 333 }, { 436, 333 }, { 378, 362 }, { 436, 362 } } },
    { { 494, 214, 144, 183 }, 8, { { 497, 333 }, { 522, 333 }, { 563, 333 }, { 595, 333 },
                                   { 497, 362 }, { 522, 362 }, { 563, 362 }, { 595, 362 } } },
};

static void things_back(Z17 *z, bool shown)
{
    for (int i = 0; i < THINGS; i++)
        z->things[i] = (Thing){ { 3 + 30 * (i & 1), 123 + 27 * (i / 2) }, shown, false, false };
    for (int i = 0; i < GROUPS; i++) z->in_group[i] = 0;
}

static void new_round(Game *g, Z17 *z)
{
    z->task.phase = GUESS;
    z->task.step = START;
    z->panel_shown = z->stage_shown = z->dragging = false;
    things_back(z, false);
    tiles_reset(&z->tiles);
    task_set_buttons(g, 0, 0, 0, 0, 0, 0);
    game_post(g, COMMAND_REDRAW);
}

static void start_counting(Game *g, Z17 *z)
{
    Task *task = &z->task;
    task->phase = COUNT;
    task->step = task->mode_a ? START : CARRY;
    task->mistakes = 0;
    z->panel_shown = false;
    z->stage_shown = !task->mode_a;
    things_back(z, z->stage_shown);
    tiles_reset(&z->tiles);
    task_set_buttons(g, 0, 0, 0, 0, 0, 0);
    game_post(g, COMMAND_REDRAW);
}

static bool load(Game *g)
{
    Z17 *z = g->screen;
    Sprite *sprites[3 + CHOICES] = { &z->panel, &z->stage, &z->thing };
    for (int i = 0; i < CHOICES; i++) sprites[3 + i] = z->tiles.sprites[i] = &z->numbers[i];
    z->tiles.count = CHOICES;
    z->task.count = NUMBER;
    z->task.mode_a = true;
    z->task.y = FIGURE_Y;
    if (!task_load(g, &z->task) || !task_load_bundle(g, "ZADANIA/Z17.GFX", sprites, 3 + CHOICES)) return false;
    new_round(g, z);
    return true;
}

static void unload(Game *g)
{
    Z17 *z = g->screen;
    task_free(&z->task);
    sprite_free(&z->panel);
    sprite_free(&z->stage);
    sprite_free(&z->thing);
    for (int i = 0; i < CHOICES; i++) sprite_free(&z->numbers[i]);
}

static void draw_moving(Game *g, Z17 *z, const SpriteTarget *t)
{
    task_draw(g, &z->task, t);
    if (z->panel_shown) tiles_draw_moving(g, &z->tiles, t);
}

static void draw_scene(Game *g, const SpriteTarget *still)
{
    Z17 *z = g->screen;
    const SpriteTarget here = { still->pixels, still->pixels, still->w, still->h, FAULT_NONE, false };
    if (z->panel_shown) sprite_draw(&z->panel, 0, &here, 0, 0);
    if (z->stage_shown) sprite_draw(&z->stage, 0, &here, 0, 0);
    if (z->panel_shown) tiles_draw_resting(&z->tiles, &here);
    for (int i = 0; i < THINGS; i++) {
        const Thing *b = &z->things[i];
        if (b->shown && !(z->dragging && i == z->dragged)) sprite_draw(&z->thing, 0, &here, b->at.x, b->at.y);
    }
    if (z->dragging) draw_moving(g, z, still);
}

static void step_opening(Game *g, Z17 *z)
{
    Task *task = &z->task;
    if (task->step < START || (task->step > START && !task_done(g, task))) return;
    switch (task->step++) {
    case START: break;
    case START + 1: task_tell_aside(g, task, "DZ%dL1"); break;
    default:
        z->panel_shown = true;
        task->step = 0;
        task_set_buttons(g, 0, 0, 1, 0, 1, 1);
        game_post(g, COMMAND_REDRAW);
        break;
    }
}

static void step_guessed(Game *g, Z17 *z)
{
    Task *task = &z->task;
    if (task->step > START + 2 || !task_done(g, task)) return;
    switch (task->step++) {
    case START: task_speak(g, task, "Z17_8M", "DLICZ3"); break;
    case START + 1: task_tell(g, task, "DZ%dL2"); break;
    default:
        z->panel_shown = false;
        task_set_buttons(g, 1, 1, 0, 0, 1, 1);
        task_introduce_modes(g, task);
        break;
    }
}

static void step_counting(Game *g, Z17 *z)
{
    Task *task = &z->task;
    if (task->step >= CARRYING || !task_done(g, task)) return;
    switch (task->step++) {
    case START:
        tiles_reset(&z->tiles);
        for (int i = 0; i < THINGS; i++) z->things[i].shown = z->things[i].placed;
        task_tell(g, task, task->mode_a ? "DZ%dL3" : "DZ%dL7");
        break;
    case START + 1:
        z->panel_shown = true;
        task->step = READY;
        task_stand_still(task);
        task_set_buttons(g, 0, task->mode_a, 1, 0, 1, 1);
        game_post(g, COMMAND_REDRAW);
        break;
    case CARRY: task_tell(g, task, "DZ%dL5"); break;
    default:
        task_set_buttons(g, 1, 0, 1, 0, 1, 1);
        game_post(g, COMMAND_REDRAW);
        break;
    }
}

static void step_outcome(Game *g, Task *task)
{
    if (!task_done(g, task)) return;
    switch (task->step++) {
    case START:
        task_play(g, task, "Z17_8D", true);
        audio_play(&g->audio, "DS3", VOLUME_FULL);
        break;
    case START + 1: break;
    case START + 2: task_tell_aside(g, task, "DZ%dL4"); break;
    default: task_finish(g, task); break;
    }
}

static void draw(Game *g, const SpriteTarget *t)
{
    Z17 *z = g->screen;
    if (z->dragging) {
        if (!g->redraw) task_draw_carried(t, &z->thing, 0, z->pointer, z->full);
        return;
    }
    draw_moving(g, z, t);
    switch (z->task.phase) {
    case GUESS: step_opening(g, z); break;
    case GUESSED: step_guessed(g, z); break;
    case COUNT: step_counting(g, z); break;
    case OUTCOME: step_outcome(g, &z->task); break;
    default: break;
    }
}

static bool guess(Game *g, Z17 *z, MouseCode code, int x, int y)
{
    int hit = tiles_hit(&z->tiles, x, y);
    if (hit < 0 || code != MOUSE_DOWN) return hit >= 0;
    tiles_go(&z->tiles, hit, hit == OPENING_ANSWER);
    if (hit == OPENING_ANSWER) {
        z->task.phase = GUESSED;
        z->task.step = START;
        task_set_buttons(g, 0, 0, 0, 0, 0, 0);
        game_post(g, COMMAND_REDRAW);
    } else {
        audio_play(&g->audio, "DS2", VOLUME_FULL);
    }
    return true;
}

static bool choose_number(Game *g, Z17 *z, MouseCode code, int x, int y)
{
    Task *task = &z->task;
    int hit = tiles_hit(&z->tiles, x, y);
    if (hit < 0 || code != MOUSE_DOWN) return hit >= 0;
    tiles_start(&z->tiles, hit, hit == NUMBER - 1);
    if (hit == NUMBER - 1) {
        task->phase = OUTCOME;
        task->step = START;
        audio_play(&g->audio, "DEND16", VOLUME_FULL);
        task_stand_still(task);
        task_set_buttons(g, 0, 0, 0, 0, 0, 0);
        game_post(g, COMMAND_REDRAW);
    } else if (++task->mistakes < 2) {
        audio_play(&g->audio, "DS2", VOLUME_FULL);
    } else {
        if (task->mode_a) task_speak(g, task, "Z17DLS2", "DLS2");
        else task_speak(g, task, "Z17DLS8", "DLS8");
        task->mistakes = 0;
    }
    return true;
}

static bool take(Game *g, Z17 *z, MouseCode code, int x, int y)
{
    for (int i = THINGS - 1; i >= 0; i--) {
        const Thing *b = &z->things[i];
        if (b->placed || !b->shown || !sprite_hit(&z->thing, 0, b->at.x, b->at.y, x, y)) continue;
        if (code == MOUSE_DOWN) {
            z->dragged = i;
            z->dragging = true;
            z->full = !b->missed;
            task_stand_still(&z->task);
            g->redraw = true;
        }
        return true;
    }
    return false;
}

static void carry(Game *g, Z17 *z, MouseCode code, int x, int y)
{
    Task *task = &z->task;
    Thing *b = &z->things[z->dragged];
    const SDL_Point p = { x, y };
    int i = 0;
    while (i < GROUPS && !SDL_PointInRect(&p, &groups[i].zone)) i++;
    z->full = i < GROUPS && z->in_group[i] < groups[i].room;
    if (z->full) task_set_buttons(g, KEEP, KEEP, KEEP, 1, KEEP, KEEP); /* already before it is dropped */
    b->missed = !z->full;
    if (code != MOUSE_UP) return;
    z->dragging = false;
    g->redraw = true;
    if (z->full) {
        SDL_Point place = groups[i].places[z->in_group[i]++];
        b->at = (SDL_Point){ place.x + 2, place.y };
        b->placed = true;
        audio_play(&g->audio, "DS12", VOLUME_FULL);
        if (++task->step == CARRYING + NUMBER) {
            task_set_buttons(g, 0, 0, 0, 0, 0, 0);
            task->step = START;
        }
    } else if (i < GROUPS) {
        task_tell_aside(g, task, "DZ%dL6");
    } else {
        audio_play(&g->audio, "DS2", VOLUME_FULL);
    }
}

static bool carrying(const Task *task)
{
    return task->phase == COUNT && task->step >= CARRYING && task->step < READY;
}

static bool mouse(Game *g, MouseCode code, int x, int y)
{
    Z17 *z = g->screen;
    Task *task = &z->task;
    bool active = false;
    if (code == MOUSE_DOUBLE) code = MOUSE_DOWN;
    task->seconds = 0;
    z->pointer = (SDL_Point){ x, y };
    if (z->dragging) {
        carry(g, z, code, x, y);
        return false;
    }
    if (task->phase == GUESS && task->step == 0) active = guess(g, z, code, x, y);
    else if (carrying(task)) active = take(g, z, code, x, y);
    else if (task->phase == COUNT && task->step == READY) active = choose_number(g, z, code, x, y);
    if (z->dragging) return active;
    return task_mouse(g, task, code, x, y) || active;
}

static int command(Game *g, int number)
{
    Z17 *z = g->screen;
    Task *task = &z->task;
    switch (number) {
    case COMMAND_MODE_A:
    case COMMAND_MODE_B:
        if (task->phase == OUTCOME) {
            new_round(g, z);
            break;
        }
        task->mode_a = number == COMMAND_MODE_A;
        start_counting(g, z);
        break;
    case COMMAND_REPEAT:
        if (task->phase == GUESS) task_tell_aside(g, task, "DZ%dL1");
        else if (task->phase != GUESSED && task->phase != COUNT) break;
        else if (task->mode_a) task_tell_aside(g, task, "DZ%dL3");
        else task_tell_aside(g, task, task->step <= CARRYING || task->step >= READY ? "DZ%dL7" : "DZ%dL5");
        break;
    case COMMAND_AGAIN:
        g->redraw = true;
        if (!carrying(task)) {
            new_round(g, z);
            break;
        }
        things_back(z, !task->mode_a);
        task->step = CARRYING;
        task_set_buttons(g, KEEP, KEEP, KEEP, 0, KEEP, KEEP);
        break;
    case COMMAND_NEW: new_round(g, z); break;
    case COMMAND_BACK: return g->settings.menu;
    default: break;
    }
    return 0;
}

static void second(Game *g)
{
    Task *task = &((Z17 *)g->screen)->task;
    if (task->phase == PHASE_FINISHED) {
        task_second(g, task);
        return;
    }
    if (task->phase != COUNT || task->step != READY) return;
    task->seconds++;
    if (task->seconds >= 60) {
        if (task->mode_a) task_speak(g, task, "Z17DLS2", "DLS2");
        else task_speak(g, task, "Z17DLS8", "DLS8");
        task->seconds = 0;
    } else if (task->seconds == 30) {
        task_speak(g, task, "Z17DLS5", "DLS5");
    }
}

static void describe(Game *g, char *out, size_t size) { task_describe(&((Z17 *)g->screen)->task, out, size); }

const ScreenClass z17_screen = { sizeof(Z17), load, unload, mouse, command, second, draw_scene, draw, describe };
