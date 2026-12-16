/* Task 12: carry all but five to the other side, then say how many there were. docs/tasks/Z12.md. */
#include "screens/carry.h"

enum { LEAST = 7, NUMBERS = 3, FIVE = 5, HIDE = 1102, LAST_LOOK = 4 };

static void new_number(Game *g, Carry *c) { c->task.count = LEAST + task_random(g, NUMBERS); }

static void new_round(Game *g, Carry *c)
{
    carry_reset(g, c);
    for (int i = 0; i < c->task.count; i++) c->looks[i] = i < c->task.count - FIVE ? i : LAST_LOOK;
}

static bool load(Game *g)
{
    Carry *c = g->screen;
    new_number(g, c);
    if (!carry_load(g, c, 12)) return false;
    new_round(g, c);
    return true;
}

static void unload(Game *g) { carry_unload(g->screen); }

static void draw_scene(Game *g, const SpriteTarget *still) { carry_draw_scene(g, g->screen, still); }

static void step_carrying(Game *g, Carry *c)
{
    Task *task = &c->task;
    char name[16];
    if (task->step == START) {
        task->step++;
        return;
    }
    if (task->step >= HIDE) { /* five of them go behind the counter, one by one (0x422e60) */
        int n = task->step - HIDE + 1;
        task->step = START + 2 + n;
        task_play(g, task, "Z12_14", true);
        SDL_snprintf(name, sizeof name, "DLICZ%d", n);
        audio_play(&g->audio, name, VOLUME_FULL);
        c->shown[task->count - n] = false;
        return;
    }
    if (task->step == CARRY_READY || !task_done(g, task)) return;
    switch (task->step++) {
    case START + 1: task_tell_aside(g, task, "DZ%dL1"); break;
    case START + 2:
    case START + 3:
    case START + 4:
    case START + 5:
    case START + 6:
        task->step += HIDE - START - 3;
        task->seconds = 0;
        game_post(g, COMMAND_REDRAW);
        break;
    case START + 7: task_tell(g, task, "DZ%dL2"); break;
    case START + 8:
        task_set_buttons(g, 0, 0, 1, 0, 1, 1);
        task->step = CARRY_READY;
        break;
    case CARRY_READY + 1:
        carry_say_count(g, c);
        if (task->count - c->placed_count == FIVE) task_set_buttons(g, 0, 0, 0, 0, 0, 0);
        else task->step = CARRY_READY;
        break;
    default:
        task->phase = GUESSED;
        task->step = START;
        tiles_reset(&c->tiles);
        break;
    }
}

static void step_placed(Game *g, Carry *c)
{
    Task *task = &c->task;
    if (task->step > START + 1 || !task_done(g, task)) return;
    if (task->step++ == START) {
        task_tell(g, task, "DZ%dL3");
        return;
    }
    c->stage_frame = 1;
    task_set_buttons(g, 1, 1, 0, 0, 1, 1);
    task_introduce_modes(g, task);
}

static void start_asking(Game *g, Carry *c)
{
    carry_start_asking(g, c);
    for (int i = 0; i < c->task.count; i++) c->shown[i] = false;
    if (c->task.mode_a) game_post(g, COMMAND_REDRAW);
}

static void step_asking(Game *g, Carry *c)
{
    Task *task = &c->task;
    switch (task->step) {
    case START:
        if (!task_done(g, task)) return;
        c->panel_shown = true;
        task_tell(g, task, task->mode_a ? "DZ%dL7" : "DZ%dL4");
        break;
    case START + 1:
        if (!task_done(g, task)) return;
        task->step = 0;
        task_set_buttons(g, !task->mode_a, task->mode_a, 1, 0, 1, 1);
        return;
    case CARRY_READY: /* five, and on the fingers the others */
        if (!task_done(g, task)) return;
        task_play(g, task, "Z12_13G5", true);
        audio_play(&g->audio, "DZ12L5", VOLUME_FULL);
        break;
    case CARRY_READY + 1:
        if (!task_nearly_done(g, task)) return;
        break;
    case CARRY_READY + 2:
        if (!task_done(g, task)) return;
        task_play(g, task, "Z12_13C", true);
        audio_play(&g->audio, "DZ12L6", VOLUME_FULL);
        break;
    case CARRY_READY + 3:
        if (task_done_at(g, task, task->count - 3)) task->step = START;
        return;
    default: return;
    }
    task->step++;
}

static void draw(Game *g, const SpriteTarget *t)
{
    Carry *c = g->screen;
    if (!carry_draw(g, c, t)) return;
    switch (c->task.phase) {
    case GUESS: step_carrying(g, c); break;
    case GUESSED: step_placed(g, c); break;
    case COUNT: step_asking(g, c); break;
    case CARRY_OUTCOME: carry_step_outcome(g, c); break;
    default: break;
    }
}

static bool choose_number(Game *g, Carry *c, MouseCode code, int x, int y)
{
    Task *task = &c->task;
    int hit = tiles_hit(&c->tiles, x, y);
    if (hit < 0 || code != MOUSE_DOWN) return hit >= 0;
    tiles_reset(&c->tiles);
    task->step = hit;
    if (hit == task->count - 1) {
        tiles_start(&c->tiles, hit, true);
        carry_answered(g, c, task->count);
    } else {
        carry_mistake(g, c);
    }
    return true;
}

static bool mouse(Game *g, MouseCode code, int x, int y)
{
    Carry *c = g->screen;
    Task *task = &c->task;
    bool active = false;
    if (code == MOUSE_DOUBLE) code = MOUSE_DOWN;
    task->seconds = 0;
    c->pointer = (SDL_Point){ x, y };
    if (c->dragging) {
        carry_move(g, c, code, x, y);
        return false;
    }
    if (task->phase == GUESS && (task->step == CARRY_READY || task->step == CARRY_READY + 1)) active = carry_take(g, c, code, x, y);
    else if (task->phase == COUNT && task->step < CARRY_CHOICES) active = choose_number(g, c, code, x, y);
    if (c->dragging) return active;
    return task_mouse(g, task, code, x, y) || active;
}

static int command(Game *g, int number)
{
    Carry *c = g->screen;
    Task *task = &c->task;
    switch (number) {
    case COMMAND_MODE_A:
    case COMMAND_MODE_B:
        task->mode_a = number == COMMAND_MODE_A;
        start_asking(g, c);
        break;
    case COMMAND_REPEAT: /* in phase 2 it says what belongs to the other mode (0x423646) */
        if (task->phase == GUESS || task->phase == GUESSED) task_tell_aside(g, task, "DZ%dL2");
        else if (task->phase == COUNT) task_tell_aside(g, task, task->mode_a ? "DZ%dL4" : "DZ%dL7");
        break;
    case COMMAND_AGAIN:
        g->redraw = true;
        if (task->phase != GUESS) {
            start_asking(g, c);
            break;
        }
        for (int i = 0; i < task->count - FIVE; i++) c->placed[i] = false;
        task->step = CARRY_READY;
        c->placed_count = 0;
        task_set_buttons(g, KEEP, KEEP, KEEP, 0, KEEP, KEEP);
        break;
    case COMMAND_NEW:
        new_number(g, c);
        new_round(g, c);
        break;
    case COMMAND_BACK: return g->settings.menu;
    default: break;
    }
    return 0;
}

/* The original has reminders too, but they can never come: the seconds do not run in the only step that would let
 * them (0x423830). */
static void second(Game *g)
{
    Task *task = &((Carry *)g->screen)->task;
    if (task->phase == PHASE_FINISHED) task_second(g, task);
}

static void describe(Game *g, char *out, size_t size) { task_describe(&((Carry *)g->screen)->task, out, size); }

const ScreenClass z12_screen = { sizeof(Carry), load, unload, mouse, command, second, draw_scene, draw, describe };
