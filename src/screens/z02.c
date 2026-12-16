/* Task 2: guess how many animals hide behind the cover, then count them. docs/tasks/Z02.md. */
#include "screens/screens.h"
#include "screens/task.h"

enum { LEAST = 11, NUMBERS = 3, ANIMALS = LEAST + NUMBERS - 1, PICTURES = TILES + 2, FIGURE_Y = -40,
       ROW_X = 540, ROW_Y = 325, ROW_STEP = 76, ROW_END = 236, ROW_HEIGHT = 80 };

typedef struct {
    int x, y;
    bool counted;
    Anim anim, counted_anim;
} Animal;

typedef struct {
    Task task;
    Sprite panel, cover, animal, counted;
    Sprite tile_pictures[PICTURES]; /* the fifth and the sixth tile have two each */
    Sprite result[NUMBERS];
    bool panel_shown, cover_shown;
    int panel_frame;
    Tiles tiles;
    Anim cover_anim, result_anim;
    Animal animals[ANIMALS];
} Z02;

static const int places[ANIMALS][2] = { { 536, 333 }, { 177, 52 }, { 279, 112 }, { 396, 208 }, { 212, 292 },
                                        { 405, 107 }, { 525, 61 }, { 511, 239 }, { 352, 302 }, { 272, 22 },
                                        { 409, 19 },  { 503, 153 }, { 291, 216 } };

static void new_number(Game *g, Z02 *z) { z->task.count = LEAST + task_random(g, NUMBERS); }

static void random_frames(Game *g, Animal *a)
{
    task_random_frame(g, &a->anim);
    task_random_frame(g, &a->counted_anim);
}

static void new_round(Game *g, Z02 *z)
{
    z->task.phase = GUESS;
    z->task.step = START;
    z->panel_shown = false;
    z->panel_frame = 0;
    z->cover_shown = true;
    for (int i = 0; i < TILES - 2; i++) z->tiles.sprites[i] = &z->tile_pictures[i];
    z->tiles.sprites[4] = &z->tile_pictures[z->task.count == 11 ? 5 : 4];
    z->tiles.sprites[5] = &z->tile_pictures[z->task.count == 13 ? 7 : 6];
    z->tiles.count = TILES;
    tiles_reset(&z->tiles);
    for (int i = 0; i < ANIMALS; i++) {
        Animal *a = &z->animals[i]; /* one counted before keeps its looks until counting starts */
        a->x = places[i][0];
        a->y = places[i][1];
        anim_start(&a->anim, z->animal.count, SPRITE_FPS, true);
        random_frames(g, a);
    }
    task_set_buttons(g, 0, 0, 0, 0, 0, 0);
    game_post(g, COMMAND_REDRAW);
}

static void start_counting(Game *g, Z02 *z)
{
    int x = ROW_X, y = ROW_Y;
    z->task.phase = COUNT;
    z->task.step = START;
    z->task.mistakes = z->task.seconds = 0;
    z->panel_shown = z->cover_shown = false;
    for (int i = 0; i < ANIMALS; i++) {
        Animal *a = &z->animals[i];
        a->x = z->task.mode_a ? places[i][0] : x;
        a->y = z->task.mode_a ? places[i][1] : y;
        x -= ROW_STEP;
        if (x < ROW_END) {
            x = ROW_X;
            y -= ROW_HEIGHT;
        }
        a->counted = false;
        random_frames(g, a);
        anim_set_rate(&a->anim, (game_random(g) * 4 / 32767 + 2) * 0.03 * GAME_FPS);
    }
    task_set_buttons(g, 0, 0, 0, 0, 0, 0);
    task_tell(g, &z->task, "DZ%dL3");
}

static bool load(Game *g)
{
    Z02 *z = g->screen;
    z->task.y = FIGURE_Y;
    if (!task_load(g, &z->task)) return false;
    Sprite *sprites[4 + PICTURES + NUMBERS] = { &z->panel, &z->cover, &z->animal, &z->counted };
    int n = 4;
    for (int i = 0; i < PICTURES; i++) sprites[n++] = &z->tile_pictures[i];
    for (int i = 0; i < NUMBERS; i++) sprites[n++] = &z->result[i];
    if (!task_load_bundle(g, "ZADANIA/Z02.GFX", sprites, n)) return false;
    anim_start(&z->cover_anim, z->cover.count, 0, true);
    for (int i = 0; i < ANIMALS; i++) anim_start(&z->animals[i].counted_anim, z->counted.count, 0, false);
    new_number(g, z);
    new_round(g, z);
    return true;
}

static void unload(Game *g)
{
    Z02 *z = g->screen;
    task_free(&z->task);
    sprite_free(&z->panel);
    sprite_free(&z->cover);
    sprite_free(&z->animal);
    sprite_free(&z->counted);
    for (int i = 0; i < PICTURES; i++) sprite_free(&z->tile_pictures[i]);
    for (int i = 0; i < NUMBERS; i++) sprite_free(&z->result[i]);
}

static void draw_scene(Game *g, const SpriteTarget *still)
{
    Z02 *z = g->screen;
    const SpriteTarget here = { still->pixels, still->pixels, still->w, still->h, FAULT_NONE, false };
    if (!z->panel_shown) return;
    sprite_draw(&z->panel, z->panel_frame, &here, 0, 0);
    if (!z->panel_frame) tiles_draw_resting(&z->tiles, &here);
}

static void step_guess(Game *g, Z02 *z, const SpriteTarget *t)
{
    Task *task = &z->task;
    if (task->step < TILES) {
        if (!tiles_play(g, &z->tiles, task->step, t)) return;
        task->phase = GUESSED;
        task->step = START;
        task_set_buttons(g, 0, 0, 0, 0, 0, 0);
        task_speak(g, task, "Z02_8A", "DLS28");
        return;
    }
    if (task->step == CHOOSE || !task_done(g, task)) return;
    switch (task->step++) {
    case START: break;
    case START + 1:
        anim_set_rate(&z->cover_anim, SPRITE_FPS * 0.5);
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

static void step_guessed(Game *g, Z02 *z)
{
    Task *task = &z->task;
    if (task->step > START + 2 || !task_done(g, task)) return;
    if (task->step++ == START) {
        z->panel_shown = false;
        task_tell(g, task, "DZ%dL2");
    } else if (task->step > START + 2) {
        task_set_buttons(g, 1, 1, KEEP, 0, KEEP, 1);
        task_introduce_modes(g, task);
    }
}

static void draw(Game *g, const SpriteTarget *t)
{
    Z02 *z = g->screen;
    Task *task = &z->task;
    Sprite *number = &z->result[task->count - LEAST];
    if (z->cover_shown) {
        sprite_draw(&z->cover, z->cover_anim.frame, t, 0, 0);
        if (!g->redraw) anim_advance(&z->cover_anim);
    }
    task_draw(g, task, t);
    for (int i = 0; i < task->count && !z->cover_shown; i++) {
        Animal *a = &z->animals[i];
        sprite_draw(a->counted ? &z->counted : &z->animal, a->counted ? a->counted_anim.frame : a->anim.frame, t,
                    a->x, a->y);
        if (!a->counted && !g->redraw) anim_advance(&a->anim);
    }
    switch (task->phase) {
    case GUESS: step_guess(g, z, t); break;
    case GUESSED: step_guessed(g, z); break;
    case COUNT:
        if (task->step != START || !task_done(g, task)) break;
        task_set_buttons(g, !task->mode_a, task->mode_a, 1, 0, 1, 1);
        task->step = 0;
        break;
    case RESULT:
        task_draw_number(g, &z->result_anim, number, t);
        task_step_result(g, task);
        break;
    case PHASE_FINISHED: sprite_draw(number, z->result_anim.frame, t, 0, 0); break;
    default: break;
    }
}

static bool count_animal(Game *g, Z02 *z, MouseCode code, int x, int y)
{
    Task *task = &z->task;
    Animal *a = NULL;
    for (int i = 0; i < task->count && !a; i++) {
        Animal *c = &z->animals[i];
        if (sprite_hit(&z->animal, c->anim.frame, c->x, c->y, x, y)) a = c;
    }
    if (!a || code != MOUSE_DOWN) return a != NULL;
    if (a->counted) {
        task_mistake(g, task);
        return true;
    }
    a->counted = true;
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
    Z02 *z = g->screen;
    bool active = false;
    if (code == MOUSE_DOUBLE) code = MOUSE_DOWN;
    z->task.seconds = 0;
    if (z->task.phase == GUESS && z->task.step == CHOOSE) active = tiles_mouse(g, &z->task, &z->tiles, code, x, y);
    else if (z->task.phase == COUNT && z->task.step < START) active = count_animal(g, z, code, x, y);
    return task_mouse(g, &z->task, code, x, y) || active;
}

static int command(Game *g, int number)
{
    Z02 *z = g->screen;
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
            for (int i = 0; i < ANIMALS; i++) {
                z->animals[i].counted = false;
                anim_set_rate(&z->animals[i].anim, SPRITE_FPS);
                random_frames(g, &z->animals[i]);
            }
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
    Task *task = &((Z02 *)g->screen)->task;
    task_second(g, task);
    task_remind(g, task);
}

static void describe(Game *g, char *out, size_t size) { task_describe(&((Z02 *)g->screen)->task, out, size); }

const ScreenClass z02_screen = { sizeof(Z02), load, unload, mouse, command, second, draw_scene, draw, describe };
