/* Task 9: things appear one by one; how many are there? docs/tasks/Z09.md. */
#include "screens/screens.h"
#include "screens/task.h"

enum { LEAST = 8, NUMBERS = 3, MOST = LEAST + NUMBERS - 1, CHOICES = 14, OUTCOME = 5, APPEAR = 1000, APPEAR_STEPS = 32 };

typedef struct {
    Task task;
    Sprite panel, things[MOST], numbers[CHOICES];
    bool panel_shown;
    int shown; /* things */
    Tiles tiles;
} Z09;

static void new_number(Game *g, Z09 *z) { z->task.count = LEAST + task_random(g, NUMBERS); }

static void new_round(Game *g, Z09 *z)
{
    z->task.phase = GUESS;
    z->task.step = START;
    z->panel_shown = false;
    z->shown = 0;
    tiles_reset(&z->tiles);
    task_set_buttons(g, 0, 0, 0, 0, 0, 0);
    game_post(g, COMMAND_REDRAW);
}

static bool load(Game *g)
{
    Z09 *z = g->screen;
    Sprite *sprites[1 + MOST + CHOICES] = { &z->panel };
    int n = 1;
    for (int i = 0; i < MOST; i++) sprites[n++] = &z->things[i];
    for (int i = 0; i < CHOICES; i++) sprites[n++] = z->tiles.sprites[i] = &z->numbers[i];
    z->tiles.count = CHOICES;
    new_number(g, z);
    if (!task_load(g, &z->task) || !task_load_bundle(g, "ZADANIA/Z09.GFX", sprites, n)) return false;
    task_hide_modes(g);
    new_round(g, z);
    return true;
}

static void unload(Game *g)
{
    Z09 *z = g->screen;
    task_free(&z->task);
    sprite_free(&z->panel);
    for (int i = 0; i < MOST; i++) sprite_free(&z->things[i]);
    for (int i = 0; i < CHOICES; i++) sprite_free(&z->numbers[i]);
}

static void draw_things(Z09 *z, const SpriteTarget *t)
{
    for (int i = 0; i < z->shown; i++) sprite_draw(&z->things[i], 0, t, 0, 0);
}

static void draw_scene(Game *g, const SpriteTarget *still)
{
    Z09 *z = g->screen;
    const SpriteTarget here = { still->pixels, still->pixels, still->w, still->h, false, false };
    if (z->panel_shown) {
        sprite_draw(&z->panel, 0, &here, 0, 0);
        tiles_draw_resting(&z->tiles, &here);
    }
    draw_things(z, &here);
}

static void step_appearing(Game *g, Z09 *z)
{
    Task *task = &z->task;
    if (task->step >= APPEAR) {
        int passed = task->step - APPEAR;
        if (passed == task->count * APPEAR_STEPS) {
            task->step = CHOOSE;
        } else {
            if (task->step % APPEAR_STEPS == 0) {
                z->shown = passed / APPEAR_STEPS + 1;
                game_post(g, COMMAND_REDRAW);
            }
            task->step++;
        }
    }
    if (task->step == START) {
        task->step++;
    } else if (task->step == START + 1 && task_done(g, task)) {
        task_tell(g, task, "DZ%dL1");
        task->step = APPEAR;
    } else if (task->step == CHOOSE && task_done(g, task)) {
        task->phase = GUESSED;
        task->step = START;
        z->panel_shown = true;
        tiles_reset(&z->tiles);
    }
}

static void step_asking(Game *g, Z09 *z)
{
    Task *task = &z->task;
    if (!task_done(g, task)) return;
    if (task->step++ == START) {
        task_tell(g, task, "DZ%dL2");
        return;
    }
    task->phase = COUNT;
    task->step = task->seconds = task->mistakes = 0;
    task_set_buttons(g, KEEP, KEEP, 1, 0, 1, 1);
    game_post(g, COMMAND_REDRAW);
}

static void step_outcome(Game *g, Z09 *z)
{
    Task *task = &z->task;
    char name[16];
    if (!task_done(g, task)) return;
    switch (task->step++) {
    case START:
        SDL_snprintf(name, sizeof name, "DEND%d", task->count);
        audio_play(&g->audio, name, VOLUME_FULL);
        break;
    case START + 1:
        task_play(g, task, "Z08_8D", true); /* that of task 8 */
        audio_play(&g->audio, "DS3", VOLUME_FULL);
        break;
    case START + 2:
        task_play(g, task, "Z9DLS4", true);
        audio_play(&g->audio, "DLS4", VOLUME_FULL);
        break;
    default: task_finish(g, task); break;
    }
}

static void draw(Game *g, const SpriteTarget *t)
{
    Z09 *z = g->screen;
    const SpriteTarget here = { t->pixels, t->pixels, t->w, t->h, t->shifted_runs, t->half };
    task_draw(g, &z->task, t);
    if (z->panel_shown) tiles_draw_moving(g, &z->tiles, t);
    switch (z->task.phase) {
    case GUESS: step_appearing(g, z); break;
    case GUESSED: step_asking(g, z); break;
    case COUNT: draw_things(z, &here); break; /* once more, over themselves (0x410c30) */
    case OUTCOME: step_outcome(g, z); break;
    default: break;
    }
}

static bool choose_number(Game *g, Z09 *z, MouseCode code, int x, int y)
{
    Task *task = &z->task;
    int hit = tiles_hit(&z->tiles, x, y);
    if (hit < 0 || code != MOUSE_DOWN) return hit >= 0;
    task->step = hit;
    if (hit == task->count - 1) {
        tiles_start(&z->tiles, hit, true);
        task->phase = OUTCOME;
        task->step = START;
        task_set_buttons(g, 0, 0, 0, 0, 0, 0);
        game_post(g, COMMAND_REDRAW);
        return true;
    }
    tiles_start(&z->tiles, hit, false);
    if (++task->mistakes == 1) {
        audio_play(&g->audio, "DS2", VOLUME_FULL);
    } else {
        task_speak(g, task, "Z9DLS8", "DLS8");
        task->mistakes = 0;
    }
    return true;
}

static bool mouse(Game *g, MouseCode code, int x, int y)
{
    Z09 *z = g->screen;
    if (code == MOUSE_DOUBLE) code = MOUSE_DOWN;
    z->task.seconds = 0;
    bool active = z->task.phase == COUNT && choose_number(g, z, code, x, y);
    return task_mouse(g, &z->task, code, x, y) || active;
}

static int command(Game *g, int number)
{
    Z09 *z = g->screen;
    Task *task = &z->task;
    switch (number) {
    case COMMAND_REPEAT:
        if (task->phase == GUESS || task->phase == GUESSED) task_tell_aside(g, task, "DZ%dL1");
        else if (task->phase == COUNT) task_tell_aside(g, task, "DZ%dL2");
        break;
    case COMMAND_AGAIN:
        new_round(g, z);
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
    Task *task = &((Z09 *)g->screen)->task;
    if (task->phase == PHASE_FINISHED) task_second(g, task);
    else if (task->phase == COUNT && ++task->seconds == 30) task_speak(g, task, "Z9DLS8", "DLS5");
}

static void describe(Game *g, char *out, size_t size) { task_describe(&((Z09 *)g->screen)->task, out, size); }

const ScreenClass z09_screen = { sizeof(Z09), load, unload, mouse, command, second, draw_scene, draw, describe };
