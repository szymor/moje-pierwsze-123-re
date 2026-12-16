#include "screens/carry.h"

enum { BOX_X = 316, BOX_Y = 183, BOX_W = 240, BOX_H = 219, OTHER_X = 320, OTHER_Y = -60 };

/* 0x4736c8 and 0x473028: the same in both tasks. */
static const SDL_Point places[CARRY_MOST] = { { 30, 313 }, { 125, 326 }, { 119, 302 }, { 60, 292 }, { 84, 300 },
                                              { 54, 314 }, { 47, 348 }, { 77, 325 }, { 103, 344 }, { 90, 305 } };

static SDL_Point place(const Carry *c, int i)
{
    SDL_Point p = places[i];
    if (c->other_side) p = (SDL_Point){ p.x + OTHER_X, p.y + OTHER_Y };
    return p;
}

bool carry_load(Game *g, Carry *c, int number)
{
    Sprite *sprites[4 + CARRY_CHOICES] = { &c->panel, &c->stage, &c->thing, &c->unused };
    char path[32];
    for (int i = 0; i < CARRY_CHOICES; i++) sprites[4 + i] = c->tiles.sprites[i] = &c->numbers[i];
    c->tiles.count = CARRY_CHOICES;
    c->task.mode_a = true;
    SDL_snprintf(path, sizeof path, "ZADANIA/Z%d.GFX", number);
    return task_load(g, &c->task) && task_load_bundle(g, path, sprites, 4 + CARRY_CHOICES);
}

void carry_unload(Carry *c)
{
    task_free(&c->task);
    sprite_free(&c->panel);
    sprite_free(&c->stage);
    sprite_free(&c->thing);
    sprite_free(&c->unused);
    for (int i = 0; i < CARRY_CHOICES; i++) sprite_free(&c->numbers[i]);
}

void carry_reset(Game *g, Carry *c)
{
    c->task.phase = GUESS;
    c->task.step = START;
    c->panel_shown = c->other_side = c->dragging = false;
    c->stage_frame = c->placed_count = 0;
    tiles_reset(&c->tiles);
    for (int i = 0; i < c->task.count; i++) {
        c->shown[i] = true;
        c->placed[i] = false;
    }
    task_set_buttons(g, 0, 0, 0, 0, 0, 0);
}

static void draw_before(Game *g, Carry *c, const SpriteTarget *t)
{
    task_draw(g, &c->task, t);
    if (c->panel_shown) tiles_draw_moving(g, &c->tiles, t);
}

void carry_draw_scene(Game *g, Carry *c, const SpriteTarget *still)
{
    const SpriteTarget here = { still->pixels, still->pixels, still->w, still->h, false, false };
    if (c->panel_shown) sprite_draw(&c->panel, 0, &here, 0, 0);
    sprite_draw(&c->stage, c->stage_frame, &here, 0, 0);
    if (c->panel_shown) tiles_draw_resting(&c->tiles, &here);
    for (int i = 0; i < c->task.count; i++) {
        SDL_Point p = place(c, i);
        if (c->shown[i] && !c->placed[i] && !(c->dragging && i == c->dragged))
            sprite_draw(&c->thing, c->looks[i], &here, p.x, p.y);
    }
    /* Everything stands still while something is carried, so it all belongs to the scene. The figure is mixed
     * with the bare background (0x422810). */
    if (c->dragging) draw_before(g, c, still);
}

bool carry_draw(Game *g, Carry *c, const SpriteTarget *t)
{
    if (c->dragging) {
        if (g->redraw) return false;
        SpriteTarget here = *t;
        here.half = !c->over_box;
        int w = (int)c->thing.width, h = (int)c->thing.height;
        int x = c->pointer.x - w / 2, y = c->pointer.y - h / 2;
        x = SDL_clamp(x, 0, t->w - w);
        y = SDL_clamp(y, 0, t->h - h);
        sprite_draw(&c->thing, c->looks[c->dragged], &here, x, y);
        return false;
    }
    draw_before(g, c, t);
    return true;
}

void carry_say_count(Game *g, Carry *c)
{
    char anim[16], sound[16];
    SDL_snprintf(anim, sizeof anim, "Z%d_8M", task_number(g));
    SDL_snprintf(sound, sizeof sound, "DLICZ%d", c->placed_count);
    task_play(g, &c->task, anim, true);
    audio_play(&g->audio, sound, VOLUME_FULL);
}

void carry_start_asking(Game *g, Carry *c)
{
    Task *task = &c->task;
    task->phase = COUNT;
    task->step = task->mode_a ? START : CARRY_READY;
    task->mistakes = 0;
    task_set_buttons(g, 0, 0, 0, 0, 0, 0);
    c->panel_shown = false;
    c->stage_frame = 1;
    tiles_reset(&c->tiles);
}

void carry_answered(Game *g, Carry *c, int number)
{
    Task *task = &c->task;
    char name[16];
    task->phase = CARRY_OUTCOME;
    task->step = START;
    c->panel_shown = c->other_side = true;
    c->stage_frame = 2;
    for (int i = 0; i < task->count; i++) {
        c->shown[i] = true;
        c->placed[i] = false;
    }
    SDL_snprintf(name, sizeof name, "DEND%d", number);
    audio_play(&g->audio, name, VOLUME_FULL);
    task->anim.frame = 0;
    task->anim.step = 0;
    task_set_buttons(g, 0, 0, 0, 0, 0, 0);
    game_post(g, COMMAND_REDRAW);
}

void carry_step_outcome(Game *g, Carry *c)
{
    Task *task = &c->task;
    char name[16];
    if (!task_done(g, task)) return;
    switch (task->step++) {
    case START: break;
    case START + 1:
        SDL_snprintf(name, sizeof name, "Z%d_8D", task_number(g));
        task_play(g, task, name, true);
        audio_play(&g->audio, "DS3", VOLUME_FULL);
        break;
    case START + 2:
        SDL_snprintf(name, sizeof name, "Z%dDLS4", task_number(g));
        task_play(g, task, name, true);
        audio_play(&g->audio, "DLS4", VOLUME_FULL);
        break;
    default: task_finish(g, task); break;
    }
}

void carry_mistake(Game *g, Carry *c)
{
    Task *task = &c->task;
    char name[16];
    const char *sound = task->mode_a ? "DLS2" : "DLS8";
    if (++task->mistakes < 2) {
        audio_play(&g->audio, "DS2", VOLUME_FULL);
        return;
    }
    SDL_snprintf(name, sizeof name, "Z%d%s", task_number(g), sound);
    task_speak(g, task, name, sound);
    task->mistakes = 0;
}

bool carry_take(Game *g, Carry *c, MouseCode code, int x, int y)
{
    for (int i = c->task.count - 1; i >= 0; i--) {
        SDL_Point p = place(c, i);
        if (c->placed[i] || !c->shown[i] || !sprite_hit(&c->thing, c->looks[i], p.x, p.y, x, y)) continue;
        if (code == MOUSE_DOWN) {
            c->dragged = i;
            c->dragging = true;
            c->over_box = false;
            c->task.anim.frame = 0;
            c->task.anim.step = 0;
            g->redraw = true;
        }
        return true;
    }
    return false;
}

void carry_move(Game *g, Carry *c, MouseCode code, int x, int y)
{
    c->over_box = x >= BOX_X && x < BOX_X + BOX_W && y >= BOX_Y && y < BOX_Y + BOX_H;
    if (code != MOUSE_UP) return;
    c->dragging = false;
    g->redraw = true;
    audio_play(&g->audio, c->over_box ? "DS9" : "DS2", VOLUME_FULL);
    if (!c->over_box) return;
    task_set_buttons(g, KEEP, KEEP, KEEP, 1, KEEP, KEEP);
    c->placed[c->dragged] = true;
    c->placed_count++;
    c->task.step = CARRY_READY + 1;
}
