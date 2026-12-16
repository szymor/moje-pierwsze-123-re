/* Task 5: how many times did the figure do it? docs/tasks/Z05.md. */
#include "screens/screens.h"
#include "screens/task.h"

enum { LEAST = 16, NUMBERS = 4, CHOICES = 23, OUTCOME = 5, WAITING = 1000, FIGURE_Y = -64, SOUND_FRAME = 7 };

typedef struct {
    Task task;
    Sprite panel;
    Sprite pictures[CHOICES]; /* 1 to 23 */
    Tiles tiles;
    bool panel_shown;
} Z05;

static void new_number(Game *g, Z05 *z) { z->task.count = LEAST + task_scaled(g, NUMBERS); }

static void new_round(Game *g, Z05 *z)
{
    z->task.phase = GUESS;
    z->task.step = START;
    z->panel_shown = false;
    tiles_reset(&z->tiles);
    task_set_buttons(g, 0, 0, 0, 0, 0, 0);
    game_post(g, COMMAND_REDRAW);
}

static void show_numbers(Game *g, Z05 *z)
{
    z->task.phase = GUESSED;
    z->task.step = z->task.mode_a ? CHOOSE : START;
    z->panel_shown = true;
    tiles_reset(&z->tiles);
    task_set_buttons(g, 0, 0, 0, 0, 0, 0);
}

static void start_answer(Game *g, Z05 *z)
{
    z->task.phase = COUNT;
    z->task.step = z->task.mode_a ? WAITING : START;
    z->task.seconds = 0;
    tiles_reset(&z->tiles);
    task_set_buttons(g, 0, z->task.mode_a, 1, 0, 1, 1);
    game_post(g, COMMAND_REDRAW);
}

static void answered(Game *g, Z05 *z)
{
    char name[16];
    z->task.phase = OUTCOME;
    z->task.step = START;
    z->panel_shown = true;
    tiles_start(&z->tiles, z->task.count - 1, true);
    SDL_snprintf(name, sizeof name, "DEND%d", z->task.count);
    audio_play(&g->audio, name, VOLUME_FULL);
    task_set_buttons(g, 0, 0, 0, 0, 0, 0);
    game_post(g, COMMAND_REDRAW);
}

static bool load(Game *g)
{
    Z05 *z = g->screen;
    z->task.y = FIGURE_Y;
    if (!task_load(g, &z->task)) return false;
    Sprite *sprites[1 + CHOICES] = { &z->panel };
    for (int i = 0; i < CHOICES; i++) sprites[1 + i] = z->tiles.sprites[i] = &z->pictures[i];
    if (!task_load_bundle(g, "ZADANIA/Z05.GFX", sprites, 1 + CHOICES)) return false;
    z->tiles.count = CHOICES;
    new_number(g, z);
    new_round(g, z);
    return true;
}

static void unload(Game *g)
{
    Z05 *z = g->screen;
    task_free(&z->task);
    sprite_free(&z->panel);
    for (int i = 0; i < CHOICES; i++) sprite_free(&z->pictures[i]);
}

static void draw_scene(Game *g, const SpriteTarget *still)
{
    Z05 *z = g->screen;
    const SpriteTarget here = { still->pixels, still->pixels, still->w, still->h, FAULT_NONE, false };
    if (!z->panel_shown) return;
    sprite_draw(&z->panel, 0, &here, 0, 0);
    tiles_draw_resting(&z->tiles, &here);
}

/* The figure does it once per step (0x403a30). */
static void step_showing(Game *g, Z05 *z, bool sounds)
{
    Task *task = &z->task;
    if (task->step <= task->count) {
        if (!anim_playing(&task->anim)) {
            if (task->step == 0) task_play(g, task, "Z05_10", true);
            else if (task->step < task->count) task_replay(g, task);
            if (++task->step > task->count) task->step = CHOOSE;
        } else if (sounds) {
            audio_play(&g->audio, "DS9", VOLUME_FULL);
        }
        return;
    }
    switch (task->step) {
    case START: break;
    case START + 1:
        if (!task_done(g, task)) return;
        task_tell(g, task, "DZ%dL1");
        break;
    case START + 2:
        if (!task_done(g, task)) return;
        task_play(g, task, "Z05_10C", true);
        break;
    case START + 3:
        if (!task_nearly_done(g, task)) return;
        task->step = 0;
        task_set_buttons(g, KEEP, KEEP, KEEP, KEEP, KEEP, 0);
        return;
    case CHOOSE:
        if (!task_done(g, task)) return;
        task_play(g, task, "Z05_10B", true);
        break;
    case CHOOSE + 1:
        if (!task_nearly_done(g, task)) return;
        task_tell(g, task, "DZ%dL2");
        break;
    case CHOOSE + 2:
        if (!task_done(g, task)) return;
        task_set_buttons(g, 1, 1, 1, 0, 1, 1);
        task->step++;
        task_introduce_modes(g, task);
        return;
    default: return;
    }
    task->step++;
}

/* Mode B: once more, with the numbers lighting up and counting aloud (0x403d10). */
static void count_aloud(Game *g, Z05 *z, const SpriteTarget *t)
{
    Task *task = &z->task;
    if (!task->mode_a && !anim_playing(&task->anim)) {
        if (task->step < task->count) {
            char name[16];
            SDL_snprintf(name, sizeof name, "DLICZ%d", task->step + 1);
            audio_play(&g->audio, name, VOLUME_FULL);
            task_replay(g, task);
            for (int i = task->step - 1; i >= 0; i--) {
                anim_stop_at(&z->tiles.anims[i], 0);
                tiles_draw(&z->tiles, i, t);
            }
            anim_start(&z->tiles.anims[task->step], z->pictures[task->step].count, SPRITE_FPS, false);
        }
        if (++task->step > task->count) {
            task->step = CHOOSE;
            return;
        }
    }
    if (task->step > 0) tiles_play(g, &z->tiles, task->step - 1, t);
}

static void step_numbers(Game *g, Z05 *z, const SpriteTarget *t)
{
    Task *task = &z->task;
    if (task->step <= task->count) {
        count_aloud(g, z, t);
        return;
    }
    switch (task->step) {
    case START:
        if (!task_done(g, task)) return;
        task_play(g, task, "Z05_10C", true);
        break;
    case START + 1:
        if (!task_nearly_done(g, task)) return;
        task_play(g, task, "Z05_10", false);
        task->step = 0;
        return;
    case CHOOSE:
        if (!task_done(g, task)) return;
        if (!task->mode_a) task_play(g, task, "Z05_10B", true);
        break;
    case CHOOSE + 1:
        if (task->mode_a ? !task_done(g, task) : !task_nearly_done(g, task)) return;
        task_tell(g, task, task->mode_a ? "DZ%dL3" : "DZ%dL4");
        break;
    case CHOOSE + 2:
        if (!task_done(g, task)) return;
        task_set_buttons(g, 0, task->mode_a, 1, 0, 1, 1);
        break;
    default:
        if (task_done(g, task)) start_answer(g, z);
        return;
    }
    task->step++;
}

static void step_outcome(Game *g, Z05 *z)
{
    Task *task = &z->task;
    if (!task_done(g, task)) return;
    switch (task->step++) {
    case START: task_play(g, task, task->mode_a ? "Z05_8C" : "Z05_8A", true); break;
    case START + 1:
        task_play(g, task, "Z05_8D", true);
        audio_play(&g->audio, "DS3", VOLUME_FULL);
        break;
    case START + 2:
        task_play(g, task, "Z5DLS4", true);
        audio_play(&g->audio, "DLS4", VOLUME_FULL);
        break;
    default: task_finish(g, task); break;
    }
}

static void draw(Game *g, const SpriteTarget *t)
{
    Z05 *z = g->screen;
    Task *task = &z->task;
    int frame = task->anim.frame;
    task_draw(g, task, t);
    switch (task->phase) {
    case GUESS: step_showing(g, z, frame == SOUND_FRAME - 1 && task->anim.frame == SOUND_FRAME); break;
    case GUESSED: step_numbers(g, z, t); break;
    case COUNT:
        if (task->mode_a && task->step < CHOICES) tiles_play(g, &z->tiles, task->step, t);
        break;
    case OUTCOME:
        tiles_play(g, &z->tiles, task->count - 1, t);
        step_outcome(g, z);
        break;
    case PHASE_FINISHED: tiles_draw(&z->tiles, task->count - 1, t); break;
    default: break;
    }
}

static bool choose_number(Game *g, Z05 *z, MouseCode code, int x, int y)
{
    Task *task = &z->task;
    int hit = tiles_hit(&z->tiles, x, y);
    if (hit < 0 || code != MOUSE_DOWN) return hit >= 0;
    tiles_start(&z->tiles, hit, false);
    if (hit == task->count - 1) {
        answered(g, z);
    } else if (!task->mode_a) { /* shown once more */
        task_tell(g, task, "DZ%dL5");
        show_numbers(g, z);
    } else if (task->step == hit) {
        z->tiles.anims[hit].step = 0;
        task_speak(g, task, "Z5DLS5", "DLS5");
    } else {
        audio_play(&g->audio, "DS2", VOLUME_FULL);
        task->step = hit;
    }
    return true;
}

static bool mouse(Game *g, MouseCode code, int x, int y)
{
    Z05 *z = g->screen;
    if (code == MOUSE_DOUBLE) code = MOUSE_DOWN;
    z->task.seconds = 0;
    bool active = z->task.phase == COUNT && choose_number(g, z, code, x, y);
    return task_mouse(g, &z->task, code, x, y) || active;
}

static int command(Game *g, int number)
{
    Z05 *z = g->screen;
    Task *task = &z->task;
    switch (number) {
    case COMMAND_MODE_A:
    case COMMAND_MODE_B:
        task->mode_a = number == COMMAND_MODE_A;
        show_numbers(g, z);
        break;
    case COMMAND_REPEAT:
        if (task->phase == GUESS || task->phase == GUESSED) task_tell_aside(g, task, "DZ%dL2");
        else if (task->phase == COUNT) task_tell_aside(g, task, task->mode_a ? "DZ%dL3" : "DZ%dL4");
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
    Task *task = &((Z05 *)g->screen)->task;
    task_second(g, task);
    if (task->phase != COUNT || task->seconds != 30) return;
    task_speak(g, task, "Z5DLS5", "DLS5");
    if (task->mode_a) task->seconds = 0;
}

static void describe(Game *g, char *out, size_t size) { task_describe(&((Z05 *)g->screen)->task, out, size); }

const ScreenClass z05_screen = { sizeof(Z05), load, unload, mouse, command, second, draw_scene, draw, describe };
