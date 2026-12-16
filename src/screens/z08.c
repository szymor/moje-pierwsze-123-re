/* Task 8: count by fives and ones; ten can be taken away. docs/tasks/Z08.md. */
#include "screens/screens.h"
#include "screens/task.h"

enum { LEAST = 41, NUMBERS = 4, FIVES = 8, ONES = 5, OUTCOME = 5 };

typedef struct {
    Sprite sprite;
    bool counted;
    int mistakes;
} Group;

typedef struct {
    Task task;
    Sprite panel;
    Group fives[FIVES], ones[ONES];
    Sprite first_tile[NUMBERS], other_tiles[TILES - 1];
    Sprite result[3 * NUMBERS]; /* 41 to 44, 31 to 34, 21 to 24 */
    Tiles tiles;
    bool panel_shown;
    int panel_frame;
    Anim result_anim;
    int first_count; /* before any were taken away */
} Z08;

static void new_number(Game *g, Z08 *z) { z->first_count = LEAST + task_random(g, NUMBERS); }

static Sprite *result(Z08 *z)
{
    int taken = (z->first_count - z->task.count) / 10;
    return &z->result[SDL_clamp(taken, 0, 2) * NUMBERS + z->first_count - LEAST];
}

static void uncount(Z08 *z)
{
    for (int i = 0; i < FIVES; i++) z->fives[i].counted = false;
    for (int i = 0; i < ONES; i++) z->ones[i].counted = false;
}

static void new_round(Game *g, Z08 *z)
{
    z->task.phase = GUESS;
    z->task.step = START;
    z->task.count = z->first_count;
    z->panel_shown = false;
    z->tiles.sprites[0] = &z->first_tile[z->first_count - LEAST];
    tiles_reset(&z->tiles);
    uncount(z);
    task_set_buttons(g, 0, 0, 0, 0, 0, 0);
    game_post(g, COMMAND_REDRAW);
}

static void start_counting(Game *g, Z08 *z)
{
    z->task.phase = COUNT;
    z->task.step = 0;
    uncount(z);
    /* The second button takes ten away once more. */
    task_set_buttons(g, 0, z->task.mode_a || z->task.count >= 30, 1, 0, 1, 1);
    task_play(g, &z->task, "Z08_8M", false);
    game_post(g, COMMAND_REDRAW);
}

static void answered(Game *g, Z08 *z)
{
    char name[16];
    z->task.phase = OUTCOME;
    z->task.step = START;
    z->panel_shown = true;
    z->panel_frame = 1;
    anim_start(&z->result_anim, result(z)->count, SPRITE_FPS, true);
    SDL_snprintf(name, sizeof name, "DEND%d", z->task.count);
    audio_play(&g->audio, name, VOLUME_FULL);
    task_set_buttons(g, 0, 0, 0, 0, 0, 0);
    game_post(g, COMMAND_REDRAW);
}

static bool load(Game *g)
{
    Z08 *z = g->screen;
    if (!task_load(g, &z->task)) return false;
    Sprite *sprites[1 + FIVES + ONES + 4 * NUMBERS + TILES - 1] = { &z->panel };
    int n = 1;
    for (int i = 0; i < FIVES; i++) sprites[n++] = &z->fives[i].sprite;
    for (int i = 0; i < ONES; i++) sprites[n++] = &z->ones[i].sprite;
    for (int i = 0; i < NUMBERS; i++) sprites[n++] = &z->first_tile[i];
    for (int i = 0; i < TILES - 1; i++) sprites[n++] = z->tiles.sprites[i + 1] = &z->other_tiles[i];
    for (int i = 0; i < 3 * NUMBERS; i++) sprites[n++] = &z->result[i];
    if (!task_load_bundle(g, "ZADANIA/Z08.GFX", sprites, n)) return false;
    z->tiles.count = TILES;
    new_number(g, z);
    new_round(g, z);
    return true;
}

static void unload(Game *g)
{
    Z08 *z = g->screen;
    task_free(&z->task);
    sprite_free(&z->panel);
    for (int i = 0; i < FIVES; i++) sprite_free(&z->fives[i].sprite);
    for (int i = 0; i < ONES; i++) sprite_free(&z->ones[i].sprite);
    for (int i = 0; i < NUMBERS; i++) sprite_free(&z->first_tile[i]);
    for (int i = 0; i < TILES - 1; i++) sprite_free(&z->other_tiles[i]);
    for (int i = 0; i < 3 * NUMBERS; i++) sprite_free(&z->result[i]);
}

static void draw_scene(Game *g, const SpriteTarget *still)
{
    Z08 *z = g->screen;
    const SpriteTarget here = { still->pixels, still->pixels, still->w, still->h, FAULT_NONE, false };
    if (z->panel_shown) sprite_draw(&z->panel, z->panel_frame, &here, 0, 0);
    for (int i = 0; i < z->task.count / 5; i++) sprite_draw(&z->fives[i].sprite, z->fives[i].counted, &here, 0, 0);
    for (int i = 0; i < z->task.count % 5; i++) sprite_draw(&z->ones[i].sprite, z->ones[i].counted, &here, 0, 0);
    if (z->panel_shown && !z->panel_frame) tiles_draw_resting(&z->tiles, &here);
}

static void step_guess(Game *g, Z08 *z, const SpriteTarget *t)
{
    Task *task = &z->task;
    if (task->step < TILES) {
        if (!tiles_play(g, &z->tiles, task->step, t)) return;
        task->step = CHOOSE + 1;
        task_speak(g, task, "Z08_8A", "DLS28");
        return;
    }
    if (task->step == CHOOSE || task->step > CHOOSE + 2 || !task_done(g, task)) return;
    switch (task->step++) {
    case START: break;
    case START + 1: task_tell(g, task, "DZ%dL1"); break;
    case START + 2:
        z->panel_shown = true;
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

static void step_asked(Game *g, Z08 *z)
{
    Task *task = &z->task;
    if (!task_done(g, task)) return;
    switch (task->step++) {
    case START:
    case START + 1:
        if (!task->mode_a) {
            task_play(g, task, "Z08_22", true);
            audio_play(&g->audio, "BASET", VOLUME_FULL);
            task->count -= 5;
        } else if (task->step == START + 1) {
            task_tell(g, task, "DZ%dL3");
        }
        break;
    case START + 2:
        if (!task->mode_a) task_tell(g, task, "DZ%dL4");
        break;
    default: start_counting(g, z); break;
    }
}

static void step_outcome(Game *g, Z08 *z)
{
    Task *task = &z->task;
    if (task->step == START + 2) {
        if (task_done(g, task)) task_finish(g, task);
        return;
    }
    if (audio_playing(&g->audio)) return; /* the figure is not waited for */
    if (task->step++ == START) {
        task_play(g, task, "Z08_8D", true);
        audio_play(&g->audio, "DS3", VOLUME_FULL);
    } else {
        task_play(g, task, "Z8DLS4", true);
        audio_play(&g->audio, "DLS4", VOLUME_FULL);
    }
}

static void draw(Game *g, const SpriteTarget *t)
{
    Z08 *z = g->screen;
    task_draw(g, &z->task, t);
    if (z->panel_shown && z->panel_frame) task_draw_number(g, &z->result_anim, result(z), t);
    switch (z->task.phase) {
    case GUESS: step_guess(g, z, t); break;
    case GUESSED: step_asked(g, z); break;
    case OUTCOME: step_outcome(g, z); break;
    default: break;
    }
}

static void count_group(Game *g, Z08 *z, Group *a, int worth)
{
    Task *task = &z->task;
    char name[16];
    if (a->counted) {
        if (++a->mistakes < 3) {
            audio_play(&g->audio, "DS2", VOLUME_FULL);
        } else {
            task_speak(g, task, "Z8DLS2", "DLS2");
            a->mistakes = 0;
        }
        return;
    }
    if (worth == 5) task_set_buttons(g, KEEP, KEEP, KEEP, 1, KEEP, KEEP);
    a->counted = true;
    task->step += worth;
    g->redraw = true;
    if (task->step == task->count) {
        answered(g, z);
        return;
    }
    SDL_snprintf(name, sizeof name, "DLICZ%d", task->step);
    audio_play(&g->audio, name, VOLUME_FULL);
    task_replay(g, task);
}

static bool count_mouse(Game *g, Z08 *z, MouseCode code, int x, int y)
{
    int count = z->task.count;
    /* The ones come last. */
    for (int i = 0; count - z->task.step < 10 && i < count % 5; i++) {
        if (!sprite_hit(&z->ones[i].sprite, z->ones[i].counted, 0, 0, x, y)) continue;
        if (code == MOUSE_DOWN) count_group(g, z, &z->ones[i], 1);
        return true;
    }
    for (int i = 0; i < count / 5; i++) {
        if (!sprite_hit_exact(&z->fives[i].sprite, z->fives[i].counted, 0, 0, x, y)) continue;
        if (code == MOUSE_DOWN) count_group(g, z, &z->fives[i], 5);
        return true;
    }
    return false;
}

static bool mouse(Game *g, MouseCode code, int x, int y)
{
    Z08 *z = g->screen;
    bool active = false;
    if (code == MOUSE_DOUBLE) code = MOUSE_DOWN;
    z->task.seconds = 0;
    if (z->task.phase == GUESS && z->task.step == CHOOSE) active = tiles_mouse(g, &z->task, &z->tiles, code, x, y);
    else if (z->task.phase == COUNT) active = count_mouse(g, z, code, x, y);
    return task_mouse(g, &z->task, code, x, y) || active;
}

static int command(Game *g, int number)
{
    Z08 *z = g->screen;
    Task *task = &z->task;
    switch (number) {
    case COMMAND_MODE_A:
    case COMMAND_MODE_B:
        task->mode_a = number == COMMAND_MODE_A;
        task->phase = GUESSED;
        task->step = START;
        z->panel_shown = false;
        uncount(z);
        task_set_buttons(g, 0, 0, 0, 0, 0, 0);
        game_post(g, COMMAND_REDRAW);
        break;
    case COMMAND_REPEAT:
        if (task->phase == GUESS) task_tell_aside(g, task, "DZ%dL1");
        else if (task->phase == COUNT) task_tell_aside(g, task, task->mode_a ? "DZ%dL4" : "DZ%dL3"); /* so in the original */
        break;
    case COMMAND_AGAIN:
        if (task->phase == COUNT) {
            uncount(z);
            task->step = 0;
            task_set_buttons(g, KEEP, KEEP, KEEP, 0, KEEP, KEEP);
        } else {
            new_round(g, z);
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
    Task *task = &((Z08 *)g->screen)->task;
    task_second(g, task);
    if (task->phase != COUNT || task->seconds != 30) return;
    task_speak(g, task, "Z8DLS1", "DLS1");
    task->seconds = 0;
}

static void describe(Game *g, char *out, size_t size) { task_describe(&((Z08 *)g->screen)->task, out, size); }

const ScreenClass z08_screen = { sizeof(Z08), load, unload, mouse, command, second, draw_scene, draw, describe };
