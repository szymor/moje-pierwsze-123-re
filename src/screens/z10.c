/* Task 10: count them; some leave; how many are left? docs/tasks/Z10.md. */
#include "screens/screens.h"
#include "screens/task.h"

enum { LEAST = 8, NUMBERS = 3, LEAST_LEAVING = 2, MOST = LEAST + NUMBERS - 1, CHOICES = 14, OUTCOME = 3, REST = 4,
       SITTING_FPS = 6, FLYING_FPS = 12, SPEED = 4, GONE_X = 560 };

typedef struct {
    int x;
    Anim sitting, flying;
    bool counted, leaves;
} Thing;

typedef struct {
    Task task;
    Sprite panel, sitting, flying, numbers[CHOICES];
    bool panel_shown;
    Tiles tiles;
    Thing things[MOST];
    int leaving;                /* how many */
    bool away, now_flying;
} Z10;

static const SDL_Point places[MOST] = { { 186, 96 }, { 469, 284 }, { 228, 186 }, { 296, 70 }, { 352, 222 },
                                        { 390, 116 }, { 496, 189 }, { 496, 72 }, { 242, 294 }, { 386, 320 } };

static void new_numbers(Game *g, Z10 *z)
{
    z->task.count = LEAST + task_random(g, NUMBERS);
    z->leaving = LEAST_LEAVING + task_random(g, NUMBERS);
}

static void sit_down(Game *g, Z10 *z)
{
    for (int i = 0; i < MOST; i++) {
        Thing *a = &z->things[i];
        a->counted = false;
        anim_start(&a->sitting, z->sitting.count, SITTING_FPS, true);
        anim_start(&a->flying, z->flying.count, FLYING_FPS, true);
        task_random_frame(g, &a->sitting);
        task_random_frame(g, &a->flying);
    }
}

static void new_round(Game *g, Z10 *z)
{
    z->task.phase = GUESS;
    z->task.step = START;
    z->panel_shown = z->away = z->now_flying = false;
    tiles_reset(&z->tiles);
    for (int i = 0; i < MOST; i++) {
        z->things[i].x = places[i].x;
        z->things[i].leaves = false;
    }
    sit_down(g, z);
    for (int n = 0; n < z->leaving;) {
        Thing *a = &z->things[task_random(g, z->task.count)];
        n += !a->leaves;
        a->leaves = true;
    }
    task_set_buttons(g, 0, 0, 0, 0, 0, 0);
    game_post(g, COMMAND_REDRAW);
}

static void start_counting(Game *g, Z10 *z)
{
    z->panel_shown = false;
    z->task.phase = GUESSED;
    z->task.step = 0;
    sit_down(g, z);
    task_set_buttons(g, 0, 0, 1, 0, 1, 1);
    game_post(g, COMMAND_REDRAW);
}

static void ask(Game *g, Z10 *z)
{
    z->task.phase = COUNT;
    z->task.step = START;
    z->task.mistakes = 0;
    task_set_buttons(g, 0, 0, 1, 0, 1, 1);
    game_post(g, COMMAND_REDRAW);
}

static bool load(Game *g)
{
    Z10 *z = g->screen;
    Sprite *sprites[3 + CHOICES] = { &z->panel, &z->sitting, &z->flying };
    for (int i = 0; i < CHOICES; i++) sprites[3 + i] = z->tiles.sprites[i] = &z->numbers[i];
    z->tiles.count = CHOICES;
    if (!task_load(g, &z->task)) return false;
    new_numbers(g, z);
    if (!task_load_bundle(g, "ZADANIA/Z10.GFX", sprites, 3 + CHOICES)) return false;
    for (int i = 0; i < MOST; i++) game_random(g); /* frames that new_round() chooses again (0x44b62d) */
    task_hide_modes(g);
    new_round(g, z);
    return true;
}

static void unload(Game *g)
{
    Z10 *z = g->screen;
    task_free(&z->task);
    sprite_free(&z->panel);
    sprite_free(&z->sitting);
    sprite_free(&z->flying);
    for (int i = 0; i < CHOICES; i++) sprite_free(&z->numbers[i]);
}

static bool is_gone(const Z10 *z, const Thing *a) { return a->leaves && (z->away || z->now_flying); }

static void draw_scene(Game *g, const SpriteTarget *still)
{
    Z10 *z = g->screen;
    const SpriteTarget here = { still->pixels, still->pixels, still->w, still->h, FAULT_NONE, false };
    if (z->panel_shown) sprite_draw(&z->panel, 0, &here, 0, 0);
    for (int i = 0; i < z->task.count; i++) {
        const Thing *a = &z->things[i];
        if (a->counted && !is_gone(z, a)) sprite_draw(&z->sitting, a->sitting.frame, &here, places[i].x, places[i].y);
    }
}

/* Some fly off to the right. */
static void step_flying(Game *g, Z10 *z, const SpriteTarget *t)
{
    int arrived = 0;
    for (int i = 0; i < z->task.count; i++) {
        Thing *a = &z->things[i];
        if (!a->leaves) continue;
        if (a->x < GONE_X - SPEED) {
            sprite_draw(&z->flying, a->flying.frame, t, a->x, places[i].y);
            if (!g->redraw) anim_advance(&a->flying);
        }
        a->x = SDL_min(a->x + SPEED, GONE_X);
        arrived += a->x == GONE_X;
    }
    if (arrived < z->leaving) return;
    task_play(g, &z->task, "Z10_8J", true);
    z->now_flying = false;
    z->away = true;
    z->task.step++;
}

static void step_outcome(Game *g, Z10 *z, const SpriteTarget *t)
{
    Task *task = &z->task;
    if (task->step == START + 3) {
        step_flying(g, z, t);
        return;
    }
    if (!task_done(g, task)) return;
    switch (task->step++) {
    case START:
        task_play(g, task, "Z10_8D", true);
        audio_play(&g->audio, "DS3", VOLUME_FULL);
        break;
    case START + 1: task_tell_aside(g, task, "DZ%dL3"); break;
    case START + 2:
        z->panel_shown = false;
        tiles_reset(&z->tiles);
        z->now_flying = true;
        game_post(g, COMMAND_REDRAW);
        break;
    case START + 4: task_tell_aside(g, task, "DZ%dL4"); break;
    default:
        z->panel_shown = true;
        ask(g, z);
        break;
    }
}

static void draw(Game *g, const SpriteTarget *t)
{
    Z10 *z = g->screen;
    Task *task = &z->task;
    task_draw(g, task, t);
    for (int i = 0; i < task->count; i++) {
        Thing *a = &z->things[i];
        if (a->counted || is_gone(z, a)) continue;
        sprite_draw(&z->sitting, a->sitting.frame, t, places[i].x, places[i].y);
        if (!g->redraw) anim_advance(&a->sitting);
    }
    for (int i = 0; z->panel_shown && i < CHOICES; i++) tiles_play(g, &z->tiles, i, t);
    switch (task->phase) {
    case GUESS:
        if (!task_done(g, task)) break;
        task->step++;
        if (task->step == START + 2) task_tell_aside(g, task, "DZ%dL1");
        else if (task->step == START + 3) start_counting(g, z);
        break;
    case GUESSED:
        if (task->step == task->count && !audio_playing(&g->audio)) ask(g, z);
        break;
    case COUNT:
        if (task->step < START || !task_done(g, task)) break;
        if (task->step++ == START) {
            z->panel_shown = true;
            if (!z->away) task_tell_aside(g, task, "DZ%dL2");
        } else {
            task->step = 0;
        }
        break;
    case OUTCOME: step_outcome(g, z, t); break;
    case REST:
        if (!task_done(g, task)) break;
        if (task->step++ == START) {
            task_play(g, task, "Z10_8D", true);
            audio_play(&g->audio, "DS3", VOLUME_FULL);
        } else {
            task_finish(g, task);
            task_speak(g, task, "Z10DLS4", "DLS4");
        }
        break;
    default: break;
    }
}

static bool count_thing(Game *g, Z10 *z, MouseCode code, int x, int y)
{
    for (int i = 0; i < z->task.count; i++) {
        Thing *a = &z->things[i];
        if (!sprite_hit(&z->sitting, a->sitting.frame, places[i].x, places[i].y, x, y)) continue;
        if (code != MOUSE_DOWN) return true;
        if (a->counted) {
            audio_play(&g->audio, "DS2", VOLUME_FULL);
            return true;
        }
        task_set_buttons(g, KEEP, KEEP, KEEP, 1, KEEP, KEEP);
        a->counted = true;
        z->task.step++;
        game_post(g, COMMAND_REDRAW);
        audio_play(&g->audio, "DS11", VOLUME_FULL);
        return true;
    }
    return false;
}

static bool choose_number(Game *g, Z10 *z, MouseCode code, int x, int y)
{
    Task *task = &z->task;
    char name[16];
    int hit = -1, left = task->count - (z->away ? z->leaving : 0);
    for (int i = 0; i < CHOICES; i++)
        if (sprite_hit(&z->numbers[i], 1, 0, 0, x, y)) hit = i;
    if (hit < 0 || code != MOUSE_DOWN) return hit >= 0;
    tiles_reset(&z->tiles);
    if (hit == left - 1) {
        tiles_start(&z->tiles, hit, true);
        task->phase = z->away ? REST : OUTCOME;
        task->step = START;
        if (z->away) task_set_buttons(g, 0, 0, 1, 0, 1, 1);
        else task_set_buttons(g, 0, 0, 0, 0, 0, 0);
        SDL_snprintf(name, sizeof name, "DEND%d", left);
        audio_play(&g->audio, name, VOLUME_FULL);
        game_post(g, COMMAND_REDRAW);
    } else if (++task->mistakes < 2) {
        audio_play(&g->audio, "DS2", VOLUME_FULL);
    } else {
        task->mistakes = 0;
        task_speak(g, task, "Z10DLS8", "DLS8");
    }
    return true;
}

static bool mouse(Game *g, MouseCode code, int x, int y)
{
    Z10 *z = g->screen;
    Task *task = &z->task;
    bool active = false;
    if (code == MOUSE_DOUBLE) code = MOUSE_DOWN;
    if (code != MOUSE_MOVE) task->seconds = 0;
    if (task->phase == GUESSED) active = count_thing(g, z, code, x, y);
    else if (task->phase == COUNT && task->step < START) active = choose_number(g, z, code, x, y);
    return task_mouse(g, task, code, x, y) || active;
}

static int command(Game *g, int number)
{
    Z10 *z = g->screen;
    Task *task = &z->task;
    switch (number) {
    case COMMAND_REPEAT:
        if (task->phase == GUESSED) task_tell_aside(g, task, "DZ%dL1");
        else if (task->phase == COUNT) task_tell_aside(g, task, "DZ%dL2");
        else if (task->phase == OUTCOME || task->phase == REST) task_tell_aside(g, task, "DZ%dL4");
        break;
    case COMMAND_AGAIN: /* only while counting; later it gives new numbers like the button beside it */
        g->redraw = true;
        if (task->phase == GUESSED) {
            start_counting(g, z);
            break;
        }
        new_numbers(g, z);
        new_round(g, z);
        break;
    case COMMAND_NEW:
        new_numbers(g, z);
        new_round(g, z);
        break;
    case COMMAND_BACK: return g->settings.menu;
    default: break;
    }
    return 0;
}

static void second(Game *g)
{
    Task *task = &((Z10 *)g->screen)->task;
    if (task->phase == PHASE_FINISHED) {
        task_second(g, task);
    } else if (task->phase == COUNT) {
        if (++task->seconds >= 60) {
            task_speak(g, task, "Z10DLS8", "DLS8");
            task->seconds = 0;
        } else if (task->seconds == 30) {
            task_speak(g, task, "Z10DLS5", "DLS5");
        }
    }
}

static void describe(Game *g, char *out, size_t size) { task_describe(&((Z10 *)g->screen)->task, out, size); }

const ScreenClass z10_screen = { sizeof(Z10), load, unload, mouse, command, second, draw_scene, draw, describe };
