/* Task 14: twelve in three fours. docs/tasks/Z14.md. */
#include "screens/screens.h"
#include "screens/task.h"

enum { NUMBER = 12, BARS = 15, GROUPS = 3, IN_GROUP = 4, CHOICES = 14, OUTCOME = 5, ALL_PLACED = 101, READY = 200,
       BAR_Y = 344 };

typedef struct {
    SDL_Point at;
    bool shown, placed;
} Bar;

typedef struct {
    Task task;
    Sprite panel, animals[GROUPS], bar, numbers[CHOICES];
    Anim moving[GROUPS];
    bool panel_shown;
    Tiles tiles;
    Bar bars[BARS];
    int in_group[GROUPS];
    int dragged;
    bool dragging, over_group;
    SDL_Point pointer;
} Z14;

/* Where a bar may be dropped, besides on the animal itself, and where it then goes: 'step' to the right of the
 * one before (0x4624c0). */
static const struct {
    SDL_Rect zone;
    SDL_Point first;
    int step;
} groups[GROUPS] = { { { 244, 323, 132, 45 }, { 244, 322 }, 33 },
                     { { 422, 317, 56, 45 }, { 422, 316 }, 14 },
                     { { 528, 317, 56, 45 }, { 528, 316 }, 14 } };
static const float rates[GROUPS] = { 1, 2, 4.0f / 3 };

static void bars_back(Z14 *z)
{
    for (int i = 0; i < BARS; i++) {
        z->bars[i].at = (SDL_Point){ 4 + 14 * i, BAR_Y };
        z->bars[i].placed = false;
    }
}

static void new_round(Game *g, Z14 *z)
{
    z->task.phase = GUESS;
    z->task.step = START;
    z->dragging = z->panel_shown = false;
    tiles_reset(&z->tiles);
    bars_back(z);
    for (int i = 0; i < BARS; i++) z->bars[i].shown = false;
    task_set_buttons(g, 0, 0, 0, 0, 0, 0);
}

/* The bars keep their places, so those already in a group stay there. A defect of the original (0x460e60). */
static void start_asking(Game *g, Z14 *z)
{
    z->task.phase = GUESSED;
    z->task.step = START;
    z->panel_shown = false;
    tiles_reset(&z->tiles);
    for (int i = 0; i < GROUPS; i++) z->in_group[i] = 0;
    for (int i = 0; i < BARS; i++) {
        z->bars[i].shown = !z->task.mode_a;
        z->bars[i].placed = false;
    }
    task_set_buttons(g, 0, 0, 0, 0, 0, 0);
}

static bool load(Game *g)
{
    Z14 *z = g->screen;
    Sprite *sprites[1 + GROUPS + 1 + CHOICES] = { &z->panel, &z->animals[0], &z->animals[1], &z->animals[2], &z->bar };
    for (int i = 0; i < CHOICES; i++) sprites[2 + GROUPS + i] = z->tiles.sprites[i] = &z->numbers[i];
    z->tiles.count = CHOICES;
    z->task.count = NUMBER;
    z->task.mode_a = true;
    if (!task_load(g, &z->task) || !task_load_bundle(g, "ZADANIA/Z14.GFX", sprites, 2 + GROUPS + CHOICES))
        return false;
    for (int i = 0; i < GROUPS; i++) {
        anim_start(&z->moving[i], z->animals[i].count, rates[i], true);
        if (i > 0) anim_go_to(&z->moving[i], task_scaled(g, 3));
    }
    new_round(g, z);
    return true;
}

static void unload(Game *g)
{
    Z14 *z = g->screen;
    task_free(&z->task);
    sprite_free(&z->panel);
    sprite_free(&z->bar);
    for (int i = 0; i < GROUPS; i++) sprite_free(&z->animals[i]);
    for (int i = 0; i < CHOICES; i++) sprite_free(&z->numbers[i]);
}

static void draw_moving(Game *g, Z14 *z, const SpriteTarget *t)
{
    if (z->panel_shown) tiles_draw_moving(g, &z->tiles, t);
    for (int i = 0; i < GROUPS; i++) {
        sprite_draw(&z->animals[i], z->moving[i].frame, t, 0, 0);
        if (!g->redraw) anim_advance(&z->moving[i]);
    }
    task_draw(g, &z->task, t);
}

static void draw_scene(Game *g, const SpriteTarget *still)
{
    Z14 *z = g->screen;
    const SpriteTarget here = { still->pixels, still->pixels, still->w, still->h, false, false };
    if (z->panel_shown) {
        sprite_draw(&z->panel, 0, &here, 0, 0);
        tiles_draw_resting(&z->tiles, &here);
    }
    for (int i = 0; i < BARS; i++) {
        const Bar *b = &z->bars[i];
        if (b->shown && !(z->dragging && i == z->dragged)) sprite_draw(&z->bar, 0, &here, b->at.x, b->at.y);
    }
    if (z->dragging) draw_moving(g, z, still); /* everything stands still meanwhile */
}

static void step_opening(Game *g, Z14 *z)
{
    Task *task = &z->task;
    if (task->step > START + 3 || (task->step > START && !task_done(g, task))) return;
    switch (task->step++) {
    case START: break;
    case START + 1: task_play(g, task, "Z14_8K", true); break;
    case START + 2:
        task_set_buttons(g, KEEP, KEEP, 1, KEEP, KEEP, 1);
        task_tell_aside(g, task, "DZ%dL1");
        break;
    default:
        task_set_buttons(g, 1, 1, 0, 0, 1, 1);
        task_introduce_modes(g, task);
        break;
    }
}

/* Mode B: first put the bars into the groups; then in both modes the number is asked for. */
static void step_asking(Game *g, Z14 *z)
{
    Task *task = &z->task;
    if (task->step < START || task->step >= READY || !task_done(g, task)) return;
    switch (task->step) {
    case START:
        task_tell(g, task, task->mode_a ? "DZ%dL2" : "DZ%dL4");
        task->step = task->mode_a ? READY - 1 : ALL_PLACED + 1;
        break;
    case ALL_PLACED:
        task_tell(g, task, "DZ%dL6");
        task->step = READY - 1;
        break;
    case ALL_PLACED + 1:
        task->step = 0;
        task_set_buttons(g, 0, 0, 1, 0, 1, 1);
        break;
    default:
        task->step = READY;
        task->mistakes = 0;
        z->panel_shown = true;
        task_set_buttons(g, 0, task->mode_a, 1, 0, 1, 1);
        game_post(g, COMMAND_REDRAW);
        break;
    }
}

static void step_outcome(Game *g, Z14 *z)
{
    Task *task = &z->task;
    if (!task_done(g, task)) return;
    switch (task->step++) {
    case START:
        task_play(g, task, "Z14_8D", true);
        audio_play(&g->audio, "DS3", VOLUME_FULL);
        break;
    case START + 1: break;
    case START + 2: task_tell(g, task, "DZ%dL3"); break;
    default: task_finish(g, task); break;
    }
}

static void draw(Game *g, const SpriteTarget *t)
{
    Z14 *z = g->screen;
    if (z->dragging) {
        if (g->redraw) return;
        SpriteTarget here = *t;
        here.half = !z->over_group;
        int w = (int)z->bar.width, h = (int)z->bar.height;
        int x = z->pointer.x - w / 2, y = z->pointer.y - h / 2;
        x = SDL_clamp(x, 0, t->w - w);
        y = SDL_clamp(y, 0, t->h - h);
        sprite_draw(&z->bar, 0, &here, x, y);
        return;
    }
    draw_moving(g, z, t);
    switch (z->task.phase) {
    case GUESS: step_opening(g, z); break;
    case GUESSED: step_asking(g, z); break;
    case OUTCOME: step_outcome(g, z); break;
    default: break;
    }
}

static bool take_bar(Game *g, Z14 *z, MouseCode code, int x, int y)
{
    for (int i = BARS - 1; i >= 0; i--) {
        const Bar *b = &z->bars[i];
        if (b->placed || !b->shown || !sprite_hit(&z->bar, 0, b->at.x, b->at.y, x, y)) continue;
        if (code == MOUSE_DOWN) {
            z->dragged = i;
            z->dragging = true;
            z->over_group = false;
            z->task.anim.frame = 0;
            z->task.anim.step = 0;
            g->redraw = true;
        }
        return true;
    }
    return false;
}

static int group_at(Z14 *z, int x, int y)
{
    const SDL_Point p = { x, y };
    for (int i = 0; i < GROUPS; i++)
        if (sprite_hit(&z->animals[i], z->moving[i].frame, 0, 0, x, y) || SDL_PointInRect(&p, &groups[i].zone)) return i;
    return -1;
}

static void carry_bar(Game *g, Z14 *z, MouseCode code, int x, int y)
{
    Task *task = &z->task;
    Bar *b = &z->bars[z->dragged];
    int i = group_at(z, x, y);
    bool full = i >= 0 && z->in_group[i] >= IN_GROUP;
    z->over_group = i >= 0 && !full;
    if (code != MOUSE_UP) return;
    z->dragging = false;
    g->redraw = true;
    if (full) {
        task_tell_aside(g, task, "DZ%dL5");
    } else if (i < 0) {
        audio_play(&g->audio, "DS2", VOLUME_FULL);
    } else {
        task_set_buttons(g, KEEP, KEEP, KEEP, 1, KEEP, KEEP);
        b->placed = true;
        b->at = (SDL_Point){ groups[i].first.x + z->in_group[i]++ * groups[i].step, groups[i].first.y };
        audio_play(&g->audio, "DS12", VOLUME_FULL);
        if (++task->step == NUMBER) task->step = ALL_PLACED;
    }
}

static bool choose_number(Game *g, Z14 *z, MouseCode code, int x, int y)
{
    Task *task = &z->task;
    int hit = tiles_hit(&z->tiles, x, y);
    if (hit < 0 || code != MOUSE_DOWN) return hit >= 0;
    tiles_start(&z->tiles, hit, hit == NUMBER - 1);
    if (hit == NUMBER - 1) {
        task->phase = OUTCOME;
        task->step = START;
        for (int i = 0; i < NUMBER; i++) z->bars[i].shown = !task->mode_a;
        audio_play(&g->audio, "DEND12", VOLUME_FULL);
        task->anim.frame = 0;
        task->anim.step = 0;
        task_set_buttons(g, 0, 0, 0, 0, 0, 0);
        game_post(g, COMMAND_REDRAW);
    } else if (++task->mistakes < 2) {
        audio_play(&g->audio, "DS2", VOLUME_FULL);
    } else {
        if (task->mode_a) task_speak(g, task, "Z14DLS2", "DLS2");
        else task_speak(g, task, "Z14DLS8", "DLS8");
        task->mistakes = 0;
    }
    return true;
}

static bool mouse(Game *g, MouseCode code, int x, int y)
{
    Z14 *z = g->screen;
    Task *task = &z->task;
    bool active = false;
    if (code == MOUSE_DOUBLE) code = MOUSE_DOWN;
    task->seconds = 0;
    z->pointer = (SDL_Point){ x, y };
    if (z->dragging) {
        carry_bar(g, z, code, x, y);
        return false;
    }
    if (task->phase == GUESSED && task->step < NUMBER && !task->mode_a) active = take_bar(g, z, code, x, y);
    else if (task->phase == GUESSED && task->step == READY) active = choose_number(g, z, code, x, y);
    if (z->dragging) return active;
    return task_mouse(g, task, code, x, y) || active;
}

static int command(Game *g, int number)
{
    Z14 *z = g->screen;
    Task *task = &z->task;
    switch (number) {
    case COMMAND_MODE_A:
    case COMMAND_MODE_B:
        task->mode_a = number == COMMAND_MODE_A;
        start_asking(g, z);
        break;
    case COMMAND_REPEAT:
        if (task->phase != GUESSED) break;
        if (task->mode_a) task_tell_aside(g, task, "DZ%dL2");
        else task_tell_aside(g, task, task->step < NUMBER ? "DZ%dL4" : "DZ%dL6");
        break;
    case COMMAND_AGAIN:
        g->redraw = true;
        if (task->phase != GUESSED || task->step >= NUMBER) {
            start_asking(g, z);
            break;
        }
        bars_back(z);
        for (int i = 0; i < BARS; i++) z->bars[i].shown = true;
        for (int i = 0; i < GROUPS; i++) z->in_group[i] = 0;
        task->step = 0;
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
    Task *task = &((Z14 *)g->screen)->task;
    if (task->phase == PHASE_FINISHED) {
        task_second(g, task);
        return;
    }
    if (task->phase != GUESSED || task->step != READY) return;
    task->seconds++;
    if (task->seconds >= 60) {
        task_play(g, task, task->mode_a ? "Z14_8E" : "Z14_8L", true);
        if (task->mode_a) task_speak(g, task, "Z14DLS2", "DLS2");
        else task_speak(g, task, "Z14DLS8", "DLS8");
        task->seconds = 0;
    } else if (task->seconds == 30) {
        task_play(g, task, "Z14_8N", true);
        task_speak(g, task, "Z14DLS5", "DLS5");
    }
}

static void describe(Game *g, char *out, size_t size) { task_describe(&((Z14 *)g->screen)->task, out, size); }

const ScreenClass z14_screen = { sizeof(Z14), load, unload, mouse, command, second, draw_scene, draw, describe };
