/* Task 3: guess how many there are behind the cover, then count them, laid out in tens. docs/tasks/Z03.md. */
#include "screens/screens.h"
#include "screens/task.h"

enum { LEAST = 33, NUMBERS = 3, THINGS = LEAST + NUMBERS - 1, PICTURES = TILES + 2, FIGURE_Y = -32, TEN = 10,
       LEFT = 226, STEP = 38, ROW_Y = 274, ROW_HEIGHT = 42, COLUMN_Y = 342, COLUMN_WIDTH = 110, SCATTER = 16 };

typedef struct {
    int x, y;
    int frame;
    bool counted;
} Thing;

typedef struct {
    Task task;
    Sprite panel, cover, thing;
    Sprite tile_pictures[PICTURES]; /* the first two tiles have two each */
    Sprite result[NUMBERS];
    bool panel_shown, cover_shown, laid_out;
    int panel_frame;
    Tiles tiles;
    Anim result_anim;
    Thing things[THINGS];
} Z03;

static void new_number(Game *g, Z03 *z) { z->task.count = LEAST + task_random(g, NUMBERS); }

static void new_round(Game *g, Z03 *z)
{
    z->task.phase = GUESS;
    z->task.step = START;
    z->panel_shown = false;
    z->panel_frame = 0;
    z->cover_shown = true;
    z->laid_out = false;
    z->tiles.sprites[0] = &z->tile_pictures[z->task.count == 33 ? 1 : 0];
    z->tiles.sprites[1] = &z->tile_pictures[z->task.count == 34 ? 3 : 2];
    for (int i = 2; i < TILES; i++) z->tiles.sprites[i] = &z->tile_pictures[i + 2];
    z->tiles.count = TILES;
    tiles_reset(&z->tiles);
    for (int i = 0; i < THINGS; i++) z->things[i].frame = task_random(g, z->thing.count);
    task_set_buttons(g, 0, 0, 0, 0, 0, 0);
}

static void start_counting(Game *g, Z03 *z)
{
    z->task.phase = COUNT;
    z->task.step = START;
    z->task.mistakes = z->task.seconds = 0;
    z->panel_shown = z->cover_shown = false;
    z->laid_out = true;
    for (int i = 0; i < THINGS; i++) {
        Thing *a = &z->things[i];
        if (z->task.mode_a) {
            a->x = LEFT + STEP * (i % TEN);
            a->y = ROW_Y - ROW_HEIGHT * (i / TEN);
        } else {
            a->x = LEFT + COLUMN_WIDTH * (i / TEN) + task_random(g, SCATTER);
            a->y = COLUMN_Y - STEP * (i % TEN);
        }
        a->counted = false;
        a->frame = task_random(g, z->thing.count);
    }
    task_set_buttons(g, 0, 0, 0, 0, 0, 0);
}

static bool load(Game *g)
{
    Z03 *z = g->screen;
    z->task.y = FIGURE_Y;
    if (!task_load(g, &z->task)) return false;
    Sprite *sprites[3 + PICTURES + NUMBERS] = { &z->panel, &z->cover, &z->thing };
    int n = 3;
    for (int i = 0; i < PICTURES; i++) sprites[n++] = &z->tile_pictures[i];
    for (int i = 0; i < NUMBERS; i++) sprites[n++] = &z->result[i];
    if (!task_load_bundle(g, "ZADANIA/Z03.GFX", sprites, n)) return false;
    new_number(g, z);
    new_round(g, z);
    return true;
}

static void unload(Game *g)
{
    Z03 *z = g->screen;
    task_free(&z->task);
    sprite_free(&z->panel);
    sprite_free(&z->cover);
    sprite_free(&z->thing);
    for (int i = 0; i < PICTURES; i++) sprite_free(&z->tile_pictures[i]);
    for (int i = 0; i < NUMBERS; i++) sprite_free(&z->result[i]);
}

static void draw_scene(Game *g, const SpriteTarget *still)
{
    Z03 *z = g->screen;
    const SpriteTarget here = { still->pixels, still->pixels, still->w, still->h, FAULT_NONE, false };
    SpriteTarget half = here;
    half.half = true;
    if (z->panel_shown) sprite_draw(&z->panel, z->panel_frame, &here, 0, 0);
    if (z->cover_shown) sprite_draw(&z->cover, 0, &here, 0, 0);
    if (z->panel_shown && !z->panel_frame) tiles_draw_resting(&z->tiles, &here);
    if (!z->laid_out || z->task.phase == GUESS || z->task.phase == GUESSED) return;
    for (int i = 0; i < z->task.count; i++) {
        Thing *a = &z->things[i];
        sprite_draw(&z->thing, a->frame, a->counted ? &half : &here, a->x, a->y);
    }
}

static void step_guess(Game *g, Z03 *z, const SpriteTarget *t)
{
    Task *task = &z->task;
    if (task->step < TILES) {
        if (!tiles_play(g, &z->tiles, task->step, t)) return;
        task->phase = GUESSED;
        task->step = START;
        task_set_buttons(g, 0, 0, 0, 0, 0, 0);
        task_speak(g, task, "Z03_8A", "DLS28");
        return;
    }
    if (task->step == CHOOSE || !task_done(g, task)) return;
    switch (task->step++) {
    case START: break;
    case START + 1:
        task_tell(g, task, "DZ%dL1");
        break;
    default:
        z->panel_shown = true;
        z->panel_frame = 0;
        task_set_buttons(g, 0, 0, 1, 0, 1, 1);
        task->step = CHOOSE;
        game_post(g, COMMAND_REDRAW);
        break;
    }
}

static void step_guessed(Game *g, Z03 *z)
{
    Task *task = &z->task;
    if (task->step > START + 2 || !task_done(g, task)) return;
    if (task->step++ == START) {
        z->panel_shown = false;
        task_tell_aside(g, task, "DZ%dL2");
    } else if (task->step > START + 2) {
        task_set_buttons(g, 1, 1, KEEP, 0, KEEP, 1);
        task_introduce_modes(g, task);
    }
}

static void draw(Game *g, const SpriteTarget *t)
{
    Z03 *z = g->screen;
    Task *task = &z->task;
    Sprite *number = &z->result[task->count - LEAST];
    task_draw(g, task, t);
    switch (task->phase) {
    case GUESS: step_guess(g, z, t); break;
    case GUESSED: step_guessed(g, z); break;
    case COUNT:
        if (task->step < START || !task_done(g, task)) break;
        if (task->step++ == START) {
            task_tell(g, task, "DZ%dL3");
            task_set_buttons(g, !task->mode_a, task->mode_a, 1, 0, 1, 1);
        } else {
            task->step = 0;
        }
        break;
    case RESULT:
        task_draw_number(g, &z->result_anim, number, t);
        task_step_result(g, task);
        break;
    case PHASE_FINISHED: sprite_draw(number, z->result_anim.frame, t, 0, 0); break;
    default: break;
    }
}

static bool count_thing(Game *g, Z03 *z, MouseCode code, int x, int y)
{
    Task *task = &z->task;
    Thing *a = NULL;
    for (int i = 0; i < task->count && !a; i++) {
        Thing *c = &z->things[i];
        if (x >= c->x + 2 && x <= c->x + 42 && y >= c->y + 22 && y <= c->y + 58) a = c;
    }
    if (!a || code != MOUSE_DOWN) return a != NULL;
    if (a->counted) {
        task_mistake(g, task);
        return true;
    }
    a->counted = true;
    g->redraw = true;
    if (++task->step < task->count) {
        task_counted(g, task);
        return true;
    }
    z->panel_shown = true;
    z->panel_frame = 1;
    anim_start(&z->result_anim, z->result[task->count - LEAST].count, SPRITE_FPS, true);
    task_start_result(g, task);
    return true;
}

static bool mouse(Game *g, MouseCode code, int x, int y)
{
    Z03 *z = g->screen;
    bool active = false;
    if (code == MOUSE_DOUBLE) code = MOUSE_DOWN;
    z->task.seconds = 0;
    if (z->task.phase == GUESS && z->task.step == CHOOSE) active = tiles_mouse(g, &z->task, &z->tiles, code, x, y);
    else if (z->task.phase == COUNT && z->task.step < START) active = count_thing(g, z, code, x, y);
    return task_mouse(g, &z->task, code, x, y) || active;
}

static int command(Game *g, int number)
{
    Z03 *z = g->screen;
    Task *task = &z->task;
    switch (number) {
    case COMMAND_MODE_A:
    case COMMAND_MODE_B:
        if (task->phase == RESULT) new_number(g, z);
        task->mode_a = number == COMMAND_MODE_A;
        start_counting(g, z);
        break;
    case COMMAND_REPEAT:
        if (task->phase == GUESS) task_tell_aside(g, task, "DZ%dL1");
        else if (task->phase == GUESSED || task->phase == COUNT) task_tell_aside(g, task, "DZ%dL3");
        break;
    case COMMAND_AGAIN:
        if (task->phase == COUNT) {
            for (int i = 0; i < THINGS; i++) z->things[i].counted = false;
            task_set_buttons(g, KEEP, KEEP, KEEP, 0, KEEP, KEEP);
            task->step = 0;
        } else {
            start_counting(g, z);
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
    Task *task = &((Z03 *)g->screen)->task;
    task_second(g, task);
    task_remind(g, task);
}

static void describe(Game *g, char *out, size_t size) { task_describe(&((Z03 *)g->screen)->task, out, size); }

const ScreenClass z03_screen = { sizeof(Z03), load, unload, mouse, command, second, draw_scene, draw, describe };
