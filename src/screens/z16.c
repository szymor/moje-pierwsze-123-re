/* Task 16: nine groups; a few of them drive away; how many? docs/tasks/Z16.md. */
#include "screens/screens.h"
#include "screens/task.h"

enum { THINGS = 9, LEAST_TAKEN = 2, TAKEN_RANGE = 3, OUTCOME = 4, LEAVING = 100, ALL_COUNTED = 200, EXPLAIN = 200,
       SPEED = 2, GONE_X = 560 };

typedef struct {
    Sprite sprite;
    int frame, x;
    bool shown, waiting; /* waiting to be counted */
    bool taken;
} Thing;

typedef struct {
    Task task;
    Sprite panel, numbers[THINGS];
    bool panel_shown;
    Tiles tiles;
    Thing things[THINGS];
    int taken;
    bool leaving; /* those taken are out of the scene */
} Z16;

static void new_number(Game *g, Z16 *z)
{
    z->taken = LEAST_TAKEN + task_random(g, TAKEN_RANGE);
}

static void choose_taken(Game *g, Z16 *z)
{
    for (int i = 0; i < THINGS; i++) z->things[i].taken = false;
    for (int n = 0; n < z->taken;) {
        Thing *a = &z->things[task_random(g, THINGS)];
        n += !a->taken;
        a->taken = true;
    }
}

static void uncount(Z16 *z, bool all)
{
    for (int i = 0; i < THINGS; i++) {
        Thing *a = &z->things[i];
        if (a->taken && !all) continue;
        a->waiting = true;
        a->frame = 0;
    }
}

static void new_round(Game *g, Z16 *z)
{
    z->task.mistakes = 0;
    z->task.phase = GUESS;
    z->task.step = START;
    z->leaving = z->panel_shown = false;
    tiles_reset(&z->tiles);
    for (int i = 0; i < THINGS; i++) {
        z->things[i].x = 0;
        z->things[i].shown = true;
    }
    uncount(z, true);
    task_set_buttons(g, 0, 0, 0, 0, 0, 0);
    game_post(g, COMMAND_REDRAW);
}

static bool load(Game *g)
{
    Z16 *z = g->screen;
    Sprite *sprites[1 + 2 * THINGS] = { &z->panel };
    for (int i = 0; i < THINGS; i++) {
        sprites[1 + i] = &z->things[i].sprite;
        sprites[1 + THINGS + i] = z->tiles.sprites[i] = &z->numbers[i];
    }
    z->tiles.count = THINGS;
    z->task.count = THINGS;
    if (!task_load(g, &z->task)) return false;
    new_number(g, z);
    if (!task_load_bundle(g, "ZADANIA/Z16.GFX", sprites, 1 + 2 * THINGS)) return false;
    choose_taken(g, z);
    new_round(g, z);
    return true;
}

static void unload(Game *g)
{
    Z16 *z = g->screen;
    task_free(&z->task);
    sprite_free(&z->panel);
    for (int i = 0; i < THINGS; i++) {
        sprite_free(&z->things[i].sprite);
        sprite_free(&z->numbers[i]);
    }
}

static void draw_scene(Game *g, const SpriteTarget *still)
{
    Z16 *z = g->screen;
    const SpriteTarget here = { still->pixels, still->pixels, still->w, still->h, FAULT_NONE, false };
    if (z->panel_shown) sprite_draw(&z->panel, 0, &here, 0, 0);
    for (int i = 0; i < THINGS; i++) {
        Thing *a = &z->things[i];
        if (a->shown && !(z->leaving && a->taken)) sprite_draw(&a->sprite, a->frame, &here, a->x, 0);
    }
    if (z->panel_shown) tiles_draw_resting(&z->tiles, &here);
}

static void start_counting(Game *g, Z16 *z)
{
    z->task.phase = GUESSED;
    z->task.step = 0;
    z->panel_shown = true;
    task_play(g, &z->task, "Z16_8M", false);
    uncount(z, true);
    task_set_buttons(g, 0, 0, 0, 0, 0, 0);
    game_post(g, COMMAND_REDRAW);
}

/* Count the rest, or ask for those that left: the same beginning. */
static void start_phase(Game *g, Z16 *z, int phase, int step)
{
    z->task.mistakes = 0;
    z->task.phase = phase;
    z->task.step = step;
    z->panel_shown = false;
    tiles_reset(&z->tiles);
    uncount(z, false);
    task_set_buttons(g, 0, 0, 0, 0, 0, 0);
    game_post(g, COMMAND_REDRAW);
}

static void step_telling(Game *g, Z16 *z)
{
    Task *task = &z->task;
    if (!task_done(g, task)) return;
    switch (task->step++) {
    case START: break;
    case START + 1: task_speak(g, task, "Z16_8K", ""); break;
    case START + 2: task_tell(g, task, "DZ%dL1"); break;
    default: start_counting(g, z); break;
    }
}

static void step_leaving(Game *g, Z16 *z, const SpriteTarget *t)
{
    Task *task = &z->task;
    int gone = 0;
    if (task->step == THINGS) {
        z->leaving = true;
        task->step = LEAVING;
        audio_play(&g->audio, "SAMOCH", VOLUME_FULL);
        for (int i = 0; i < THINGS; i++)
            if (z->things[i].taken) z->things[i].frame = 0;
        task_set_buttons(g, 0, 0, 0, 0, 0, 0);
        game_post(g, COMMAND_REDRAW);
        return;
    }
    if (task->step != LEAVING) return;
    for (int i = 0; i < THINGS; i++) {
        Thing *a = &z->things[i];
        if (!a->taken) continue;
        if (a->shown) sprite_draw(&a->sprite, a->frame, t, a->x, 0);
        if (a->x < GONE_X && !g->redraw) a->x += SPEED;
        if (a->x < GONE_X) continue;
        a->shown = false;
        gone++;
    }
    if (gone < z->taken) return;
    z->leaving = false;
    start_phase(g, z, COUNT, START);
}

static void step_rest(Game *g, Z16 *z)
{
    Task *task = &z->task;
    if (task->step == THINGS - z->taken) {
        z->leaving = true;
        task->step = ALL_COUNTED;
        task_set_buttons(g, 0, 0, 0, 0, 0, 0);
        game_post(g, COMMAND_REDRAW);
    }
    if (task->step < START || task->step > ALL_COUNTED + 1 || !task_done(g, task)) return;
    switch (task->step++) {
    case START: task_tell_aside(g, task, "DZ%dL2"); break;
    case START + 1:
        z->panel_shown = true;
        task_set_buttons(g, 0, 0, 1, 0, 1, 1);
        game_post(g, COMMAND_REDRAW);
        task->step = 0;
        break;
    case ALL_COUNTED: task_tell(g, task, "DZ%dL3"); break;
    default:
        z->panel_shown = false;
        tiles_reset(&z->tiles);
        task_set_buttons(g, 1, 1, 0, 0, 1, 1);
        task_introduce_modes(g, task);
        game_post(g, COMMAND_REDRAW);
        break;
    }
}

static const TaskPart nine[] = {
    { "Z16_13B", NULL, 0, 4 }, { NULL, "DLICZ1", 4, 0 }, { NULL, "DLICZ2", 5, 0 }, { NULL, "DLICZ3", 6, 0 },
    { NULL, "DLICZ4", 7, 0 },  { NULL, "DLICZ5", 8, 0 }, { "Z16_13C", NULL, 0, 3 }, { NULL, "DLICZ6", 3, 0 },
    { NULL, "DLICZ7", 4, 0 },  { NULL, "DLICZ8", 5, 0 }, { NULL, "DLICZ9", 6, 0 }, { NULL, NULL, -1, -1 },
};

static void step_asking(Game *g, Z16 *z)
{
    Task *task = &z->task;
    if (task->step < START) return;
    if (task->step == EXPLAIN + 3) {
        if (!task_done_at(g, task, z->taken)) return;
        task->step = START;
        task_play(g, task, "Z16_8M", false);
        return;
    }
    if (!task_done(g, task)) return;
    switch (task->step++) {
    case START: break;
    case START + 1: task_tell_aside(g, task, "DZ%dL4"); break;
    case START + 2:
        task_set_buttons(g, 0, task->mode_a, 1, 0, 1, 1);
        z->panel_shown = true;
        game_post(g, COMMAND_REDRAW);
        task->step = 0;
        break;
    case EXPLAIN: task_play_parts(g, task, nine); break;
    case EXPLAIN + 1: audio_play(&g->audio, "DZ16L5", VOLUME_FULL); break;
    default:
        task_play(g, task, "Z16_13CR", true);
        audio_play(&g->audio, "DZ16L6", VOLUME_FULL);
        break;
    }
}

static void step_outcome(Game *g, Z16 *z)
{
    Task *task = &z->task;
    if (!task_done(g, task)) return;
    switch (task->step++) {
    case START:
        task_play(g, task, "Z16_8D", true);
        audio_play(&g->audio, "DS3", VOLUME_FULL);
        break;
    case START + 1: break;
    default:
        task_finish(g, task);
        task_speak(g, task, "Z16DLS4", "DLS4");
        break;
    }
}

static void draw(Game *g, const SpriteTarget *t)
{
    Z16 *z = g->screen;
    task_draw(g, &z->task, t);
    if (z->panel_shown) tiles_draw_moving(g, &z->tiles, t);
    switch (z->task.phase) {
    case GUESS: step_telling(g, z); break;
    case GUESSED: step_leaving(g, z, t); break;
    case COUNT: step_rest(g, z); break;
    case RESULT: step_asking(g, z); break;
    case OUTCOME: step_outcome(g, z); break;
    default: break;
    }
}

static bool count_thing(Game *g, Z16 *z, MouseCode code, int x, int y)
{
    Task *task = &z->task;
    char name[16];
    const bool all = task->phase == GUESSED;
    const int last = all ? THINGS : THINGS - z->taken;
    for (int i = 0; i < THINGS; i++) {
        Thing *a = &z->things[i];
        if ((a->taken && !all) || !a->shown || !sprite_hit(&a->sprite, a->frame, a->x, 0, x, y)) continue;
        if (code != MOUSE_DOWN) return true;
        if (!a->waiting) {
            audio_play(&g->audio, "DS2", VOLUME_FULL);
            return true;
        }
        a->waiting = false;
        a->frame = 1;
        anim_start(&z->tiles.anims[task->step], z->numbers[task->step].count, SPRITE_FPS, task->step + 1 == last);
        task->step++;
        g->redraw = true;
        task_set_buttons(g, KEEP, KEEP, KEEP, 1, KEEP, KEEP);
        SDL_snprintf(name, sizeof name, "DLICZ%d", task->step);
        if (task->step < last) {
            task_play(g, task, "Z16_8M", true);
            audio_play(&g->audio, name, VOLUME_FULL);
            return true;
        }
        if (all) task_set_buttons(g, 0, 0, 0, 0, 0, 0);
        task_speak(g, task, "Z16_8M", name);
        return true;
    }
    return false;
}

static bool choose_number(Game *g, Z16 *z, MouseCode code, int x, int y)
{
    Task *task = &z->task;
    char name[16];
    int hit = -1;
    for (int i = 0; i < THINGS; i++)
        if (sprite_hit(&z->numbers[i], z->tiles.anims[i].frame, 0, 0, x, y)) hit = i;
    if (hit < 0 || code != MOUSE_DOWN) return hit >= 0;
    tiles_start(&z->tiles, hit, hit == z->taken - 1);
    if (hit == z->taken - 1) {
        task->phase = OUTCOME;
        task->step = START;
        SDL_snprintf(name, sizeof name, "DEND%d", z->taken);
        audio_play(&g->audio, name, VOLUME_FULL);
        task_set_buttons(g, 0, 0, 0, 0, 0, 0);
        game_post(g, COMMAND_REDRAW);
    } else if (++task->mistakes < 2) {
        audio_play(&g->audio, "DS2", VOLUME_FULL);
    } else {
        task->mistakes = 0;
        if (task->mode_a) task_speak(g, task, "Z16DLS2", "DLS2");
        else task_speak(g, task, "Z16DLS8", "DLS8");
    }
    return true;
}

static bool mouse(Game *g, MouseCode code, int x, int y)
{
    Z16 *z = g->screen;
    Task *task = &z->task;
    bool active = false;
    if (code == MOUSE_DOUBLE) code = MOUSE_DOWN;
    task->seconds = 0;
    if (task->step < START) {
        if (task->phase == GUESSED || task->phase == COUNT) active = count_thing(g, z, code, x, y);
        else if (task->phase == RESULT) active = choose_number(g, z, code, x, y);
    }
    return game_buttons(g, code, x, y) || active;
}

static int command(Game *g, int number)
{
    Z16 *z = g->screen;
    Task *task = &z->task;
    switch (number) {
    case COMMAND_MODE_A:
    case COMMAND_MODE_B:
        task->mode_a = number == COMMAND_MODE_A;
        start_phase(g, z, RESULT, task->mode_a ? START : EXPLAIN);
        break;
    case COMMAND_REPEAT:
        if (task->phase == GUESSED) task_tell_aside(g, task, "DZ%dL1");
        else if (task->phase == COUNT) task_tell_aside(g, task, "DZ%dL2");
        else if (task->phase == RESULT || task->phase == OUTCOME) task_tell_aside(g, task, "DZ%dL4");
        break;
    case COMMAND_AGAIN:
        g->redraw = true;
        if (task->phase != GUESSED && task->phase != COUNT) {
            new_round(g, z);
            break;
        }
        uncount(z, task->phase == GUESSED);
        tiles_reset(&z->tiles);
        task->step = 0;
        task_set_buttons(g, KEEP, KEEP, KEEP, 0, KEEP, KEEP);
        break;
    case COMMAND_NEW:
        new_number(g, z);
        choose_taken(g, z);
        new_round(g, z);
        break;
    case COMMAND_BACK: return g->settings.menu;
    default: break;
    }
    return 0;
}

static void second(Game *g)
{
    Task *task = &((Z16 *)g->screen)->task;
    if (task->phase == PHASE_FINISHED) {
        task_second(g, task);
        return;
    }
    if (task->phase != RESULT) return;
    task->seconds++;
    if (task->seconds >= 60) {
        if (task->mode_a) task_speak(g, task, "Z16DLS8", "DLS8");
        else task_speak(g, task, "Z16DLS52", "DLS2"); /* no such animation */
        task->seconds = 0;
    } else if (task->seconds == 30) {
        task_speak(g, task, "Z16DLS5", "DLS5");
    }
}

static void describe(Game *g, char *out, size_t size) { task_describe(&((Z16 *)g->screen)->task, out, size); }

const ScreenClass z16_screen = { sizeof(Z16), load, unload, mouse, command, second, draw_scene, draw, describe };
