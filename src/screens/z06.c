/* Task 6: count the same things twice, in another order; the number stays. docs/tasks/Z06.md. */
#include "screens/screens.h"
#include "screens/task.h"

enum { LEAST = 14, NUMBERS = 3, THINGS = 16, OUTCOME = 5, TURN_FPS = 3, MIX = 200, MIX_STEPS = 64, MIXED = 300,
       RADIUS = 172, MIDDLE_X = 468 };

typedef struct {
    bool counted;
    int mistakes;
    Anim anim;
} Thing;

typedef struct {
    Task task;
    Sprite panel, arrow[2], thing; /* the arrows show where to start */
    Sprite first_tile[NUMBERS], other_tiles[TILES - 1], result[NUMBERS];
    bool panel_shown, tiles_shown, arrow_shown[2];
    int panel_frame;
    bool second_time;
    Tiles tiles;
    Anim result_anim;
    SDL_Point places[THINGS], new_places[THINGS];
    Thing things[THINGS];
} Z06;

static const SDL_Rect field = { 244, 0, 340, 340 }, new_field = { 240, 0, 340, 340 };

static void new_number(Game *g, Z06 *z) { z->task.count = LEAST + task_random(g, NUMBERS); }

static void turn(Game *g, Z06 *z, int i)
{
    z->things[i].counted = false;
    anim_start(&z->things[i].anim, z->thing.count, TURN_FPS, true);
    task_random_frame(g, &z->things[i].anim);
}

static void scatter(Game *g, Z06 *z, SDL_Point *places, int i, SDL_Rect area, bool keep)
{
    task_scatter(g, places, i, area, (int)z->thing.width, (int)z->thing.height, keep);
}

static void new_round(Game *g, Z06 *z)
{
    z->task.phase = GUESS;
    z->task.step = START;
    z->panel_shown = z->tiles_shown = z->arrow_shown[0] = z->arrow_shown[1] = false;
    z->tiles.sprites[0] = &z->first_tile[z->task.count - LEAST];
    for (int i = 1; i < TILES; i++) z->tiles.sprites[i] = &z->other_tiles[i - 1];
    z->tiles.count = TILES;
    tiles_reset(&z->tiles);
    for (int i = 0; i < z->task.count; i++) {
        scatter(g, z, z->places, i, field, false);
        turn(g, z, i);
    }
    task_set_buttons(g, 0, 0, 0, 0, 0, 0);
    game_post(g, COMMAND_REDRAW);
}

static void lay_out(Game *g, Z06 *z)
{
    Task *task = &z->task;
    double angle = -2.3561944901925003;
    task->phase = GUESSED;
    task->step = START;
    z->panel_shown = z->tiles_shown = z->arrow_shown[0] = z->arrow_shown[1] = false;
    for (int i = 0; i < task->count; i++) {
        z->things[i].counted = false;
        z->things[i].mistakes = 0;
        anim_set_rate(&z->things[i].anim, TURN_FPS);
        if (task->mode_a) {
            scatter(g, z, z->places, i, field, true);
            continue;
        }
        /* Three quarters of a circle, the second time from the other end. */
        SDL_Point *p = &z->places[z->second_time ? task->count - 1 - i : i];
        p->x = (int)(SDL_cos(angle) * RADIUS - z->thing.width + MIDDLE_X);
        p->y = (int)(SDL_sin(angle) * RADIUS + RADIUS);
        angle += 4.712388980385 / task->count;
    }
    tiles_reset(&z->tiles);
}

static void start_counting(Game *g, Z06 *z)
{
    z->task.phase = COUNT;
    z->task.step = 0;
    task_set_buttons(g, !z->task.mode_a, z->task.mode_a, 1, 0, 1, 1);
    task_play(g, &z->task, "Z06_8M", false);
    if (!z->task.mode_a) z->arrow_shown[z->second_time] = true;
}

static void show_number(Game *g, Z06 *z, int phase, int step)
{
    char name[16];
    z->task.phase = phase;
    z->task.step = step;
    z->panel_shown = true;
    z->panel_frame = 1;
    anim_start(&z->result_anim, z->result[z->task.count - LEAST].count, SPRITE_FPS, true);
    task_set_buttons(g, 0, 0, 0, 0, 0, 0);
    SDL_snprintf(name, sizeof name, "DEND%d", z->task.count);
    audio_play(&g->audio, name, VOLUME_FULL);
    game_post(g, COMMAND_REDRAW);
}

/* Mode A: after the first count the things will move to other places (0x449640). */
static void start_mixing(Game *g, Z06 *z)
{
    show_number(g, z, RESULT, START);
    for (int i = 0; i < THINGS; i++) {
        scatter(g, z, z->new_places, i, new_field, false);
        turn(g, z, i);
    }
}

static bool load(Game *g)
{
    Z06 *z = g->screen;
    if (!task_load(g, &z->task)) return false;
    Sprite *sprites[4 + 2 * NUMBERS + TILES - 1] = { &z->panel, &z->arrow[0], &z->arrow[1], &z->thing };
    int n = 4;
    for (int i = 0; i < NUMBERS; i++) sprites[n++] = &z->first_tile[i];
    for (int i = 0; i < TILES - 1; i++) sprites[n++] = &z->other_tiles[i];
    for (int i = 0; i < NUMBERS; i++) sprites[n++] = &z->result[i];
    if (!task_load_bundle(g, "ZADANIA/Z06.GFX", sprites, n)) return false;
    new_number(g, z);
    new_round(g, z);
    return true;
}

static void unload(Game *g)
{
    Z06 *z = g->screen;
    task_free(&z->task);
    sprite_free(&z->panel);
    sprite_free(&z->arrow[0]);
    sprite_free(&z->arrow[1]);
    sprite_free(&z->thing);
    for (int i = 0; i < NUMBERS; i++) {
        sprite_free(&z->first_tile[i]);
        sprite_free(&z->result[i]);
    }
    for (int i = 0; i < TILES - 1; i++) sprite_free(&z->other_tiles[i]);
}

static void draw_scene(Game *g, const SpriteTarget *still)
{
    Z06 *z = g->screen;
    const SpriteTarget here = { still->pixels, still->pixels, still->w, still->h, FAULT_NONE, false };
    if (!z->panel_shown) return;
    sprite_draw(&z->panel, z->panel_frame, &here, 0, 0);
    if (!z->panel_frame && z->tiles_shown) tiles_draw_resting(&z->tiles, &here);
}

static void draw_things(Game *g, Z06 *z, const SpriteTarget *t)
{
    for (int i = 0; i < z->task.count; i++) {
        sprite_draw(&z->thing, z->things[i].anim.frame, t, z->places[i].x, z->places[i].y);
        if (!g->redraw) anim_advance(&z->things[i].anim);
    }
}

static void step_guess(Game *g, Z06 *z, const SpriteTarget *t)
{
    Task *task = &z->task;
    if (task->step < TILES) {
        if (!tiles_play(g, &z->tiles, task->step, t)) return;
        task->step = CHOOSE + 1;
        task_speak(g, task, "Z06_8A", "DLS28");
        return;
    }
    if (task->step == CHOOSE || task->step > CHOOSE + 2 || !task_done(g, task)) return;
    switch (task->step++) {
    case START: break;
    case START + 1: task_tell(g, task, "DZ%dL1"); break;
    case START + 2:
        z->panel_shown = z->tiles_shown = true;
        z->panel_frame = 0;
        tiles_reset(&z->tiles);
        task_set_buttons(g, 0, 0, 1, 0, 1, 1);
        task->step = CHOOSE;
        game_post(g, COMMAND_REDRAW);
        break;
    case CHOOSE + 1: task_tell(g, task, "DZ%dL2"); break;
    default:
        z->panel_shown = false;
        task_set_buttons(g, 1, 1, 1, 0, 1, 1);
        task_introduce_modes(g, task);
        break;
    }
}

static void step_mixing(Game *g, Z06 *z, const SpriteTarget *t)
{
    Task *task = &z->task;
    if (task->step >= MIX && task->step < MIX + MIX_STEPS) {
        const SpriteTarget here = { t->pixels, t->pixels, t->w, t->h, FAULT_NONE, false };
        if (task->step == MIX) audio_play(&g->audio, "DS10", VOLUME_FULL);
        int k = ++task->step - MIX;
        SDL_Point old[THINGS];
        SDL_memcpy(old, z->places, sizeof old);
        for (int i = 0; i < THINGS; i++) {
            z->places[i].x = (z->new_places[i].x * k + old[i].x * (MIX_STEPS - k)) >> 6;
            z->places[i].y = (z->new_places[i].y * k + old[i].y * (MIX_STEPS - k)) >> 6;
        }
        draw_things(g, z, &here);
        if (k < MIX_STEPS) {
            SDL_memcpy(z->places, old, sizeof old);
        } else {
            task->step = MIXED;
            game_post(g, COMMAND_REDRAW);
        }
        return;
    }
    draw_things(g, z, t);
    switch (task->step) {
    case START:
        if (task_done(g, task)) task->step++;
        break;
    case START + 1:
        if (z->result_anim.frame != z->result_anim.count - 1) break;
        z->panel_shown = false;
        task->step = MIX;
        game_post(g, COMMAND_REDRAW);
        break;
    case MIXED:
        if (!task_done(g, task)) break;
        task_tell(g, task, "DZ%dL6");
        task->step++;
        break;
    default:
        if (task_done(g, task)) start_counting(g, z);
        break;
    }
}

static void step_outcome(Game *g, Z06 *z)
{
    Task *task = &z->task;
    /* These two do not wait for the figure. */
    if (task->step == START || task->step == START + 1) {
        if (audio_playing(&g->audio)) return;
        if (task->step++ == START) {
            task_play(g, task, "Z06_8D", true);
            audio_play(&g->audio, "DS3", VOLUME_FULL);
        } else if (task->mode_a) {
            task_play(g, task, "Z6DLS4", true);
            audio_play(&g->audio, "DLS4", VOLUME_FULL);
        }
        return;
    }
    if (!task_done(g, task)) return;
    switch (task->step++) {
    case START + 2:
        if (task->mode_a) {
            task_finish(g, task);
        } else if (z->second_time) {
            task_play(g, task, "Z6DLS7", true);
            audio_play(&g->audio, "DLS7", VOLUME_FULL);
        } else {
            task_play(g, task, "Z06_8B", true);
        }
        break;
    case START + 3:
        if (z->second_time) {
            task_finish(g, task);
        } else {
            z->panel_shown = false;
            task_tell(g, task, "DZ%dL5");
        }
        break;
    case START + 4: break;
    case START + 5:
        z->second_time = true;
        lay_out(g, z);
        start_counting(g, z);
        break;
    case CHOOSE:
        task_tell(g, task, "DZ%dL7");
        task->step = START;
        break;
    default: break;
    }
}

static void draw(Game *g, const SpriteTarget *t)
{
    Z06 *z = g->screen;
    Task *task = &z->task;
    for (int i = 0; i < 2; i++)
        if (z->arrow_shown[i]) sprite_draw(&z->arrow[i], 0, t, 0, 0);
    task_draw(g, task, t);
    if (z->panel_shown && z->panel_frame) task_draw_number(g, &z->result_anim, &z->result[task->count - LEAST], t);
    if (task->phase != RESULT) draw_things(g, z, t);
    switch (task->phase) {
    case GUESS: step_guess(g, z, t); break;
    case GUESSED:
        if (!task_done(g, task)) break;
        if (task->step++ == START) {
            task_tell(g, task, task->mode_a ? "DZ%dL4" : "DZ%dL3");
        } else {
            task->seconds = 0;
            start_counting(g, z);
        }
        break;
    case RESULT: step_mixing(g, z, t); break;
    case OUTCOME: step_outcome(g, z); break;
    default: break;
    }
}

static bool count_thing(Game *g, Z06 *z, MouseCode code, int x, int y)
{
    Task *task = &z->task;
    char name[16];
    int hit = -1;
    for (int i = 0; i < task->count && hit < 0; i++)
        if (sprite_hit(&z->thing, z->things[i].anim.frame, z->places[i].x, z->places[i].y, x, y)) hit = i;
    if (hit < 0 || code != MOUSE_DOWN) return hit >= 0;
    Thing *a = &z->things[hit];
    if (a->counted || (!task->mode_a && task->step != hit)) {
        if (++a->mistakes < 2 || !task->mode_a) {
            audio_play(&g->audio, "DS2", VOLUME_FULL);
        } else {
            task_speak(g, task, "Z6DLS1", "DLS1");
            a->mistakes = 0;
        }
        return true;
    }
    z->arrow_shown[0] = z->arrow_shown[1] = false;
    a->counted = true;
    a->anim.step = 0;
    g->redraw = true;
    if (++task->step == task->count) {
        if (!task->mode_a || z->second_time) {
            show_number(g, z, OUTCOME, task->mode_a ? CHOOSE : START);
        } else {
            z->second_time = true;
            start_mixing(g, z);
        }
        return true;
    }
    SDL_snprintf(name, sizeof name, "DLICZ%d", task->step);
    audio_play(&g->audio, name, VOLUME_FULL);
    task_replay(g, task);
    task_set_buttons(g, KEEP, KEEP, KEEP, 1, KEEP, KEEP);
    return true;
}

static bool mouse(Game *g, MouseCode code, int x, int y)
{
    Z06 *z = g->screen;
    bool active = false;
    if (code == MOUSE_DOUBLE) code = MOUSE_DOWN;
    z->task.seconds = 0;
    if (z->task.phase == GUESS && z->task.step == CHOOSE) active = tiles_mouse(g, &z->task, &z->tiles, code, x, y);
    else if (z->task.phase == COUNT) active = count_thing(g, z, code, x, y);
    return task_mouse(g, &z->task, code, x, y) || active;
}

static int command(Game *g, int number)
{
    Z06 *z = g->screen;
    Task *task = &z->task;
    switch (number) {
    case COMMAND_MODE_A:
    case COMMAND_MODE_B:
        task->mode_a = number == COMMAND_MODE_A;
        z->second_time = false;
        task_set_buttons(g, !task->mode_a, task->mode_a, KEEP, KEEP, KEEP, KEEP);
        lay_out(g, z);
        break;
    case COMMAND_REPEAT:
        if (task->phase == GUESS || task->phase == GUESSED) task_tell_aside(g, task, "DZ%dL1");
        else if (task->phase == COUNT)
            task_tell_aside(g, task, task->mode_a ? "DZ%dL4" : z->second_time ? "DZ%dL5" : "DZ%dL3");
        break;
    case COMMAND_AGAIN:
        if (task->phase == COUNT) {
            for (int i = 0; i < THINGS; i++) {
                turn(g, z, i);
                z->things[i].mistakes = 0;
            }
            task->step = 0;
            task_set_buttons(g, KEEP, KEEP, KEEP, 0, KEEP, KEEP);
        } else {
            lay_out(g, z);
        }
        g->redraw = true;
        break;
    case COMMAND_NEW:
        new_number(g, z);
        new_round(g, z);
        break;
    case COMMAND_BACK: return g->settings.menu;
    default: break;
    }
    return 0;
}

static void second(Game *g)
{
    Task *task = &((Z06 *)g->screen)->task;
    task_second(g, task);
    task_remind(g, task);
}

static void describe(Game *g, char *out, size_t size) { task_describe(&((Z06 *)g->screen)->task, out, size); }

const ScreenClass z06_screen = { sizeof(Z06), load, unload, mouse, command, second, draw_scene, draw, describe };
