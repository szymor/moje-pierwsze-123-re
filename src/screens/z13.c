/* Task 13: carry ten to the other side; some come back; how many are there now? docs/tasks/Z13.md. */
#include "screens/carry.h"

enum { TOTAL = 10, LEAST_BACK = 2, NUMBERS = 3, MOST_BACK = LEAST_BACK + NUMBERS - 1, COMING = 1000, FINGERS = 7 };

typedef struct {
    Carry carry;
    int back; /* how many come back */
} Z13;

static void new_round(Game *g, Z13 *z)
{
    z->back = LEAST_BACK + task_random(g, NUMBERS);
    carry_reset(g, &z->carry);
}

static bool load(Game *g)
{
    Z13 *z = g->screen;
    Carry *c = &z->carry;
    c->task.count = TOTAL;
    z->back = LEAST_BACK + task_random(g, NUMBERS);
    for (int i = 0; i < TOTAL; i++) c->looks[i] = i;
    if (!carry_load(g, c, 13)) return false;
    carry_reset(g, c);
    return true;
}

static void unload(Game *g) { carry_unload(&((Z13 *)g->screen)->carry); }

static void draw_scene(Game *g, const SpriteTarget *still) { carry_draw_scene(g, &((Z13 *)g->screen)->carry, still); }

static void step_carrying(Game *g, Carry *c)
{
    Task *task = &c->task;
    if (task->step == CARRY_READY || !task_done(g, task)) return;
    switch (task->step++) {
    case START: break;
    case START + 1: task_tell_aside(g, task, "DZ%dL1"); break;
    case START + 2:
        task_set_buttons(g, 0, 0, 1, 0, 1, 1);
        task->step = CARRY_READY;
        break;
    case CARRY_READY + 1:
        carry_say_count(g, c);
        if (c->placed_count == TOTAL) task_set_buttons(g, 0, 0, 0, 0, 0, 0);
        else task->step = CARRY_READY;
        break;
    default:
        task->phase = GUESSED;
        task->step = START;
        tiles_reset(&c->tiles);
        task_set_buttons(g, 0, 0, 0, 0, 0, 0);
        break;
    }
}

/* The last 'back' of the first four come back, each brought by the figure (0x412570). */
static void step_coming_back(Game *g, Z13 *z)
{
    Task *task = &z->carry.task;
    char name[16];
    if (task->step >= COMING) {
        int i = task->step - COMING - START - 1;
        if (!task_done_at(g, task, task->anim.count - 1)) return;
        SDL_snprintf(name, sizeof name, "DLICZ%d", i + 1 - (MOST_BACK - z->back));
        audio_play(&g->audio, name, VOLUME_FULL);
        z->carry.shown[i] = true;
        z->carry.placed[i] = false;
        task->anim.frame = 0;
        game_post(g, COMMAND_REDRAW);
        task->step = i + 1 == MOST_BACK ? CARRY_READY : START + 1 + i + 1;
        return;
    }
    if (task->step > CARRY_READY + 1 || !task_done(g, task)) return;
    switch (task->step) {
    case START:
        task_tell(g, task, "DZ%dL2");
        task->step = START + 1 + MOST_BACK - z->back;
        break;
    case CARRY_READY:
        task_tell(g, task, "DZ%dL3");
        z->carry.stage_frame = 1;
        task->step++;
        break;
    case CARRY_READY + 1:
        task->step++;
        task_set_buttons(g, 1, 1, 0, 0, 1, 1);
        task_introduce_modes(g, task);
        break;
    default:
        SDL_snprintf(name, sizeof name, "Z13_16%c", 'A' + task->step - START - 1);
        task_play(g, task, name, true);
        task->step += COMING;
        break;
    }
}

static void start_asking(Game *g, Z13 *z)
{
    carry_start_asking(g, &z->carry);
    for (int i = 0; i < TOTAL; i++) z->carry.shown[i] = i >= MOST_BACK - z->back && i < MOST_BACK;
    game_post(g, COMMAND_REDRAW);
}

static void step_asking(Game *g, Z13 *z)
{
    Carry *c = &z->carry;
    Task *task = &c->task;
    switch (task->step) {
    case START:
        if (!task_done(g, task)) return;
        task_tell(g, task, task->mode_a ? "DZ%dL7" : "DZ%dL4");
        break;
    case START + 1:
        if (!task_done(g, task)) return;
        tiles_reset(&c->tiles);
        c->panel_shown = true;
        task_set_buttons(g, !task->mode_a, task->mode_a, 1, 0, 1, 1);
        task->step = 0;
        game_post(g, COMMAND_REDRAW);
        return;
    case CARRY_READY: /* ten fingers, then without those that came back */
        if (!task_done(g, task)) return;
        task_play(g, task, "Z13_13G", true);
        audio_play(&g->audio, "DZ13L5", VOLUME_FULL);
        break;
    case CARRY_READY + 1:
        if (!task_done_at(g, task, task->anim.count - 3)) return;
        task_play(g, task, "Z13_13B", true);
        audio_play(&g->audio, "DZ13L6", VOLUME_FULL);
        break;
    case CARRY_READY + 2:
        if (task_done_at(g, task, z->back * 2 + FINGERS)) task->step = START;
        return;
    default: return;
    }
    task->step++;
}

static void draw(Game *g, const SpriteTarget *t)
{
    Z13 *z = g->screen;
    if (!carry_draw(g, &z->carry, t)) return;
    switch (z->carry.task.phase) {
    case GUESS: step_carrying(g, &z->carry); break;
    case GUESSED: step_coming_back(g, z); break;
    case COUNT: step_asking(g, z); break;
    case CARRY_OUTCOME: carry_step_outcome(g, &z->carry); break;
    default: break;
    }
}

static bool choose_number(Game *g, Z13 *z, MouseCode code, int x, int y)
{
    Carry *c = &z->carry;
    int hit = tiles_hit(&c->tiles, x, y);
    if (hit < 0 || code != MOUSE_DOWN) return hit >= 0;
    tiles_start(&c->tiles, hit, false);
    if (hit != TOTAL - z->back - 1) {
        carry_mistake(g, c);
        return true;
    }
    tiles_start(&c->tiles, hit, true);
    carry_answered(g, c, TOTAL - z->back);
    for (int i = 0; i < z->back; i++) c->placed[i] = true;
    return true;
}

static bool mouse(Game *g, MouseCode code, int x, int y)
{
    Z13 *z = g->screen;
    Carry *c = &z->carry;
    Task *task = &c->task;
    bool active = false;
    if (code == MOUSE_DOUBLE) code = MOUSE_DOWN;
    task->seconds = 0;
    c->pointer = (SDL_Point){ x, y };
    if (c->dragging) {
        carry_move(g, c, code, x, y);
        return false;
    }
    if (task->phase == GUESS && (task->step == CARRY_READY || task->step == CARRY_READY + 1))
        active = carry_take(g, c, code, x, y);
    else if (task->phase == COUNT && task->step < TOTAL) active = choose_number(g, z, code, x, y);
    if (c->dragging) return active;
    return task_mouse(g, task, code, x, y) || active;
}

static int command(Game *g, int number)
{
    Z13 *z = g->screen;
    Carry *c = &z->carry;
    Task *task = &c->task;
    switch (number) {
    case COMMAND_MODE_A:
    case COMMAND_MODE_B:
        task->mode_a = number == COMMAND_MODE_A;
        start_asking(g, z);
        break;
    case COMMAND_REPEAT: /* in phase 2 it says what belongs to the other mode, as in task 12 (0x412e00) */
        if (task->phase == GUESS) task_tell_aside(g, task, "DZ%dL1");
        else if (task->phase == GUESSED || task->phase == COUNT)
            task_tell_aside(g, task, task->mode_a ? "DZ%dL4" : "DZ%dL7");
        break;
    case COMMAND_AGAIN:
        g->redraw = true;
        if (task->phase != GUESS || (task->step != CARRY_READY && task->step != CARRY_READY + 1)) {
            start_asking(g, z);
            break;
        }
        for (int i = 0; i < TOTAL; i++) c->placed[i] = false;
        c->placed_count = 0;
        task_set_buttons(g, KEEP, KEEP, KEEP, 0, KEEP, KEEP);
        break;
    case COMMAND_NEW: new_round(g, z); break;
    case COMMAND_BACK: return g->settings.menu;
    default: break;
    }
    return 0;
}

/* As in task 12, the original's reminders can never come (0x413120). */
static void second(Game *g)
{
    Task *task = &((Z13 *)g->screen)->carry.task;
    if (task->phase == PHASE_FINISHED) task_second(g, task);
}

static void describe(Game *g, char *out, size_t size) { task_describe(&((Z13 *)g->screen)->carry.task, out, size); }

const ScreenClass z13_screen = { sizeof(Z13), load, unload, mouse, command, second, draw_scene, draw, describe };
