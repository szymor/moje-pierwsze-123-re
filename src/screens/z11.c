/* Task 11: twenty in fives and in tens, on the panel and in trays. docs/tasks/Z11.md. */
#include "screens/screens.h"
#include "screens/task.h"

enum { NUMBER = 20, CHOICES = 23, FIVE = 5, TEN = 10, AGAIN = 4, OUTCOME = 5, END_OF_PARTS = 1103, FIVES = START,
       SECOND_FIVE = FIVES + FIVE, FIRST_FULL = 300, BOTH_FULL = 400, ONE_TRAY = 402, TENS = 500 };

typedef struct {
    Task task;
    Sprite holes_of_fives, holes_of_ten; /* where to press, a frame each */
    Sprite panel, hint[2], fives[2], ten[2], numbers[CHOICES], in_fives[TEN], in_ten[TEN], sum[2];
    bool panel_shown, hint_shown[2], fives_shown[2], ten_shown;
    bool in_fives_shown[TEN], in_ten_shown[TEN];
    Anim sum_anim[2];
    bool sum_shown[2];
    Tiles tiles;
} Z11;

static const TaskPart explanation[] = {
    { "Z11_13A", "DZ11L1", 0, 0 }, { NULL, NULL, 0, 13 }, { "Z11_13B", NULL, 0, 4 }, { NULL, "DLICZ1", 4, 0 },
    { NULL, "DLICZ2", 5, 0 }, { NULL, "DLICZ3", 6, 0 }, { NULL, "DLICZ4", 7, 0 }, { NULL, "DLICZ5", 8, 0 },
    { NULL, NULL, 8, 10 }, { "Z11_13C", NULL, 0, 3 }, { NULL, "DLICZ1", 3, 0 }, { NULL, "DLICZ2", 4, 0 },
    { NULL, "DLICZ3", 5, 0 }, { NULL, "DLICZ4", 6, 0 }, { NULL, "DLICZ5", 7, 0 }, { NULL, "DZ11L2", 8, 0 },
    { "Z11_13D", "DZ11L3", 0, 4 }, { NULL, "DLICZ1", 4, 0 }, { NULL, "DLICZ2", 5, 0 }, { NULL, "DLICZ3", 6, 0 },
    { NULL, "DLICZ4", 7, 0 }, { NULL, "DLICZ5", 8, 0 }, { NULL, NULL, 8, 10 }, { NULL, "DLICZ1", 10, 0 },
    { NULL, "DLICZ2", 11, 0 }, { NULL, "DLICZ3", 12, 0 }, { NULL, "DLICZ4", 13, 0 }, { NULL, "DLICZ5", 14, 0 },
    { NULL, "DZ11L4", 15, 0 }, { NULL, NULL, 16, 17 }, { "Z11_13E", NULL, 0, 2 }, { NULL, "DZ11L5A", 2, 0 },
    { NULL, NULL, 3, 4 }, { NULL, "DZ11L5B", 4, 0 }, { NULL, "DZ11L5C", 5, 0 }, { NULL, NULL, -1, -1 },
};
static const TaskPart four_fives[] = {
    { "Z11_13G", NULL, 0, 5 }, { NULL, "DLICZ5", 5, 0 }, { NULL, NULL, 5, 10 }, { NULL, "DLICZ5", 10, 0 },
    { NULL, NULL, 10, 12 }, { NULL, "DLICZ5", 12, 0 }, { NULL, NULL, 12, 14 }, { NULL, "DLICZ5", 14, 0 },
    { NULL, NULL, 15, 0 }, { NULL, NULL, -1, -1 },
};
static const TaskPart up_to_twenty[] = {
    { "Z11_13G", NULL, 0, 5 }, { NULL, "DLICZ5", 5, 0 }, { NULL, NULL, 5, 10 }, { NULL, "DLICZ10", 10, 0 },
    { NULL, NULL, 10, 12 }, { NULL, "DLICZ15", 12, 0 }, { NULL, NULL, 12, 14 }, { NULL, "DLICZ20", 14, 0 },
    { NULL, NULL, 15, 0 }, { NULL, NULL, -1, -1 },
};

static void hide_all(Z11 *z)
{
    z->panel_shown = z->ten_shown = false;
    for (int i = 0; i < 2; i++) z->hint_shown[i] = z->fives_shown[i] = z->sum_shown[i] = false;
    tiles_reset(&z->tiles);
}

static void start_phase(Game *g, Z11 *z, int phase, int step)
{
    z->task.phase = phase;
    z->task.step = step;
    task_set_buttons(g, 0, 0, 0, 0, 0, 0);
    game_post(g, COMMAND_REDRAW);
}

static void explain(Game *g, Z11 *z)
{
    hide_all(z);
    start_phase(g, z, GUESS, START);
}

static void count_fives(Game *g, Z11 *z)
{
    hide_all(z);
    start_phase(g, z, GUESSED, START);
}

static void ask(Game *g, Z11 *z)
{
    z->task.mistakes = 0;
    z->panel_shown = true;
    tiles_reset(&z->tiles);
    start_phase(g, z, COUNT, START);
    task_set_buttons(g, 0, z->task.mode_a, 1, 0, 1, 1);
}

/* Once more: two fives on the panel (A), or put into the trays (B) (0x4392c0). */
static void once_more(Game *g, Z11 *z)
{
    hide_all(z);
    z->task.mistakes = 0;
    z->fives_shown[0] = !z->task.mode_a;
    for (int i = 0; i < TEN; i++) z->in_fives_shown[i] = z->in_ten_shown[i] = false;
    start_phase(g, z, AGAIN, CHOOSE);
}

static void done(Game *g, Z11 *z)
{
    Task *task = &z->task;
    char name[16];
    if (task->mode_a) {
        SDL_snprintf(name, sizeof name, "DEND%d", task->count);
        audio_play(&g->audio, name, VOLUME_FULL);
    }
    task_remove_figure(task);
    task->name[0] = '\0';
    start_phase(g, z, OUTCOME, START);
}

static bool load(Game *g)
{
    Z11 *z = g->screen;
    Sprite *sprites[9 + CHOICES + 2 * TEN + 2] = { &z->holes_of_fives, &z->holes_of_ten, &z->panel, &z->hint[0],
                                                   &z->hint[1], &z->fives[0], &z->fives[1], &z->ten[0], &z->ten[1] };
    int n = 9;
    if (!task_load(g, &z->task)) return false;
    for (int i = 0; i < CHOICES; i++) sprites[n++] = z->tiles.sprites[i] = &z->numbers[i];
    for (int i = 0; i < TEN; i++) sprites[n++] = &z->in_fives[i];
    for (int i = 0; i < TEN; i++) sprites[n++] = &z->in_ten[i];
    for (int i = 0; i < 2; i++) sprites[n++] = &z->sum[i];
    if (!task_load_bundle(g, "ZADANIA/Z11.GFX", sprites, n)) return false;
    z->tiles.count = CHOICES;
    z->task.count = NUMBER;
    explain(g, z);
    return true;
}

static void unload(Game *g)
{
    Z11 *z = g->screen;
    task_free(&z->task);
    sprite_free(&z->holes_of_fives);
    sprite_free(&z->holes_of_ten);
    sprite_free(&z->panel);
    for (int i = 0; i < 2; i++) {
        sprite_free(&z->hint[i]);
        sprite_free(&z->fives[i]);
        sprite_free(&z->ten[i]);
        sprite_free(&z->sum[i]);
    }
    for (int i = 0; i < CHOICES; i++) sprite_free(&z->numbers[i]);
    for (int i = 0; i < TEN; i++) {
        sprite_free(&z->in_fives[i]);
        sprite_free(&z->in_ten[i]);
    }
}

static void draw_scene(Game *g, const SpriteTarget *still)
{
    Z11 *z = g->screen;
    const SpriteTarget here = { still->pixels, still->pixels, still->w, still->h, FAULT_NONE, false };
    if (z->panel_shown) sprite_draw(&z->panel, 0, &here, 0, 0);
    for (int i = 0; i < 2; i++)
        if (z->fives_shown[i]) sprite_draw(&z->fives[i], 0, &here, 0, 0);
    for (int i = 0; z->ten_shown && i < 2; i++) sprite_draw(&z->ten[i], 0, &here, 0, 0);
    for (int i = 0; i < TEN; i++)
        if (z->fives_shown[i / FIVE] && z->in_fives_shown[i]) sprite_draw(&z->in_fives[i], 0, &here, 0, 0);
    for (int i = 0; z->ten_shown && i < TEN; i++)
        if (z->in_ten_shown[i]) sprite_draw(&z->in_ten[i], 0, &here, 0, 0);
    if (z->panel_shown) tiles_draw_resting(&z->tiles, &here);
}

static void step_explaining(Game *g, Z11 *z)
{
    Task *task = &z->task;
    switch (task->step) {
    case START: task->step++; break;
    case START + 1:
        task->step++;
        task_play_parts(g, task, explanation);
        break;
    case START + 2:
        if (!task_done(g, task)) break;
        task_play(g, task, "Z11_13H", true);
        task->step = END_OF_PARTS;
        break;
    case END_OF_PARTS:
        if (!task_done(g, task)) break;
        task->step++;
        task_tell_aside(g, task, "DZ%dL6");
        break;
    case END_OF_PARTS + 1:
        if (!task_done(g, task)) break;
        task_play(g, task, "Z11_8M", false);
        task->step = CHOOSE;
        task_set_buttons(g, 1, 1, 0, 0, 1, 1);
        task_introduce_modes(g, task);
        break;
    default: break;
    }
}

static void step_fives(Game *g, Z11 *z)
{
    Task *task = &z->task;
    switch (task->step) {
    case START:
    case START + 1: task->step++; break;
    case START + 2:
        task->step++;
        task_play_parts(g, task, task->mode_a ? four_fives : up_to_twenty);
        break;
    case START + 3:
        if (!task_done(g, task)) break;
        task->step++;
        task_tell(g, task, "DZ%dL7");
        break;
    case START + 4:
        if (task_done(g, task)) ask(g, z);
        break;
    default: break;
    }
}

/* Tiles 5, 10 and 15 get a comment of their own; so do 5 and 10 in "once more", mode A. */
static void step_comments(Game *g, Z11 *z)
{
    static const char *const comments[2][3] = { { "DZ%dL8", "DZ%dL9", "DZ%dL10" }, { "DZ%dL13", "DZ%dL14", NULL } };
    Task *task = &z->task;
    int tile = task->step - START;
    if (tile <= 0 || tile % FIVE || tile > 3 * FIVE || !task_done(g, task)) return;
    const char *comment = comments[task->phase == AGAIN][tile / FIVE - 1];
    if (!comment) return;
    task->step = START;
    task_tell_aside(g, task, comment);
}

static void step_result(Game *g, Z11 *z)
{
    Task *task = &z->task;
    char name[16];
    if (task->step > START + 4 || !task_done(g, task)) return;
    switch (task->step++) {
    case START:
        task_play(g, task, "Z11_8M", true);
        SDL_snprintf(name, sizeof name, "DLICZ%d", task->count);
        audio_play(&g->audio, name, VOLUME_FULL);
        break;
    case START + 1:
        task_play(g, task, "Z11_8D", true);
        audio_play(&g->audio, "DS3", VOLUME_FULL);
        break;
    case START + 2:
        task_play(g, task, "Z11_13J", true);
        audio_play(&g->audio, "DZ11L11", VOLUME_FULL);
        break;
    case START + 3: task_play(g, task, "Z11_8M", false); break;
    default: /* the panel goes with the next redraw, after the modes have been introduced */
        z->panel_shown = false;
        tiles_reset(&z->tiles);
        task->step = CHOOSE;
        task_set_buttons(g, 1, 1, 0, 0, 1, 1);
        task_introduce_modes(g, task);
        break;
    }
}

/* Four pictures, the last one stays. */
static void draw_sum(Game *g, Z11 *z, int i, const SpriteTarget *t)
{
    Anim *a = &z->sum_anim[i];
    if (!z->sum_shown[i]) return;
    if (a->frame == a->count - 1) a->step = 0;
    sprite_draw(&z->sum[i], a->frame, t, 0, 0);
    if (!g->redraw) anim_advance(a);
}

static void step_once_more(Game *g, Z11 *z, const SpriteTarget *t)
{
    Task *task = &z->task;
    if (task->step >= ONE_TRAY) draw_sum(g, z, 0, t);
    if (task->step < CHOOSE) {
        if (task->mode_a) step_comments(g, z);
        return;
    }
    if (task->step >= TENS || !task_done(g, task)) return;
    switch (task->step++) {
    case CHOOSE: break;
    case CHOOSE + 1: task_tell_aside(g, task, task->mode_a ? "DZ%dL12" : "DZ%dL16"); break;
    case CHOOSE + 2:
        task->step = FIVES;
        task_set_buttons(g, !task->mode_a, task->mode_a, 1, 0, 1, 1);
        if (task->mode_a) z->panel_shown = true;
        else z->hint_shown[0] = true;
        game_post(g, COMMAND_REDRAW);
        break;
    case FIRST_FULL:
    case BOTH_FULL:
        task_play(g, task, "Z11_8A", true);
        task_set_buttons(g, 0, 0, 0, 0, 0, 0);
        break;
    case FIRST_FULL + 1:
        z->fives_shown[1] = true;
        task->step = SECOND_FIVE;
        task_set_buttons(g, 1, 0, 1, 0, 1, 1);
        task_tell_aside(g, task, "DZ%dL17");
        break;
    case BOTH_FULL + 1: task_tell(g, task, "DZ%dL18"); break;
    case ONE_TRAY:
        z->fives_shown[0] = z->fives_shown[1] = z->sum_shown[0] = false;
        z->ten_shown = true;
        task_tell(g, task, "DZ%dL19");
        break;
    case ONE_TRAY + 1:
        z->hint_shown[1] = !task->mode_a;
        task_set_buttons(g, 1, 0, 1, 0, 1, 1);
        task->step = TENS;
        game_post(g, COMMAND_REDRAW);
        break;
    default: break;
    }
}

static void step_outcome(Game *g, Z11 *z)
{
    Task *task = &z->task;
    if (task->step == START) {
        if (audio_playing(&g->audio)) return;
        task->step++;
        task_play(g, task, "Z11_8D", true);
        audio_play(&g->audio, "DS3", VOLUME_FULL);
    } else if (task_done(g, task)) {
        if (task->step++ > START + 1) {
            task_finish(g, task);
        } else if (task->mode_a) {
            task_tell_aside(g, task, "DZ%dL15");
        } else {
            task_play(g, task, "Z11DLS3", true);
            audio_play(&g->audio, "DLS3", VOLUME_FULL);
        }
    }
}

static void draw(Game *g, const SpriteTarget *t)
{
    Z11 *z = g->screen;
    Task *task = &z->task;
    for (int i = 0; i < 2; i++)
        if (z->hint_shown[i]) sprite_draw(&z->hint[i], 0, t, 0, 0);
    task_draw(g, task, t);
    if (z->panel_shown) tiles_draw_moving(g, &z->tiles, t);
    else if (task->phase == PHASE_INTRODUCE && task->saved_phase == RESULT) tiles_draw(&z->tiles, NUMBER - 1, t);
    switch (task->phase) {
    case GUESS: step_explaining(g, z); break;
    case GUESSED: step_fives(g, z); break;
    case COUNT: step_comments(g, z); break;
    case RESULT: step_result(g, z); break;
    case AGAIN: step_once_more(g, z, t); break;
    case OUTCOME:
        draw_sum(g, z, 1, t);
        step_outcome(g, z);
        break;
    case PHASE_FINISHED: draw_sum(g, z, 1, t); break;
    default: break;
    }
}

static bool choose_number(Game *g, Z11 *z, MouseCode code, int x, int y)
{
    Task *task = &z->task;
    char name[16];
    int hit = tiles_hit(&z->tiles, x, y), number = hit + 1;
    if (hit < 0 || code != MOUSE_DOWN) return hit >= 0;
    tiles_start(&z->tiles, hit, number == task->count);
    if (number == task->count) {
        if (task->phase == COUNT) start_phase(g, z, RESULT, START);
        else done(g, z);
        return true;
    }
    task->step = START + number;
    if (number == FIVE || number == TEN || (number == 3 * FIVE && task->phase == COUNT)) {
        task_play(g, task, "Z11_8M", true);
        SDL_snprintf(name, sizeof name, "DLICZ%d", number);
        audio_play(&g->audio, name, VOLUME_FULL);
    } else if (++task->mistakes < 2) {
        audio_play(&g->audio, "DS2", VOLUME_FULL);
    } else {
        task->mistakes = 0;
        task_speak(g, task, "Z11DLS2", "DLS2");
    }
    return true;
}

/* Fill a tray in order: holes first to first + count - 1, of which 'filled' are full. True for the right one. */
static bool fill_hole(Game *g, Sprite *holes, int first, int count, int filled, bool *hint, MouseCode code,
                      int x, int y, bool *active)
{
    for (int i = first; i < first + count; i++) {
        if (!sprite_hit(holes, i, 0, 0, x, y)) continue;
        *active = true;
        if (code != MOUSE_DOWN) return false;
        task_set_buttons(g, KEEP, KEEP, KEEP, 1, KEEP, KEEP);
        *hint = false;
        if (i == filled) return true;
        audio_play(&g->audio, "DS2", VOLUME_FULL);
        return false;
    }
    return false;
}

static void start_sum(Z11 *z, int i)
{
    z->sum_shown[i] = true;
    anim_start(&z->sum_anim[i], z->sum[i].count, 1, false);
}

static void say_filled(Game *g, Task *task, int filled)
{
    char name[16];
    task_play(g, task, "Z11_8M", true);
    SDL_snprintf(name, sizeof name, "DLICZ%d", filled);
    audio_play(&g->audio, name, VOLUME_FULL);
}

static bool fill_fives(Game *g, Z11 *z, MouseCode code, int x, int y)
{
    Task *task = &z->task;
    int filled = task->step - FIVES;
    bool active = false;
    if (!fill_hole(g, &z->holes_of_fives, filled < FIVE ? 0 : FIVE, FIVE, filled, &z->hint_shown[0], code, x, y,
                   &active))
        return active;
    z->in_fives_shown[filled++] = true;
    task->step++;
    if (filled == FIVE) {
        task->step = FIRST_FULL;
        task_speak(g, task, "Z11_8M", "DLICZ5");
    } else if (filled == TEN) {
        start_sum(z, 0);
        task->step = BOTH_FULL;
        task_speak(g, task, "Z11_8M", "DEND10");
    } else {
        say_filled(g, task, filled);
    }
    return active;
}

static bool fill_ten(Game *g, Z11 *z, MouseCode code, int x, int y)
{
    Task *task = &z->task;
    int filled = task->step - TENS;
    bool active = false;
    if (!fill_hole(g, &z->holes_of_ten, 0, TEN, filled, &z->hint_shown[1], code, x, y, &active)) return active;
    z->in_ten_shown[filled++] = true;
    task->step++;
    if (filled == TEN) {
        start_sum(z, 1);
        done(g, z);
        task_speak(g, task, "Z11_8M", "DEND10");
    } else {
        say_filled(g, task, filled);
    }
    return active;
}

static bool mouse(Game *g, MouseCode code, int x, int y)
{
    Z11 *z = g->screen;
    Task *task = &z->task;
    bool active = false;
    if (code == MOUSE_DOUBLE) code = MOUSE_DOWN;
    task->seconds = 0;
    if (task->phase == COUNT) active = choose_number(g, z, code, x, y);
    else if (task->phase == AGAIN && task->step >= FIVES && task->step < CHOOSE)
        active = task->mode_a ? choose_number(g, z, code, x, y) : fill_fives(g, z, code, x, y);
    else if (task->phase == AGAIN && task->step >= TENS) active = fill_ten(g, z, code, x, y);
    return task_mouse(g, task, code, x, y) || active;
}

static void empty_tray(Game *g, Z11 *z)
{
    Task *task = &z->task;
    if (task->phase != AGAIN) return;
    if (task->step >= FIVES && task->step < CHOOSE) {
        int first = task->step < SECOND_FIVE ? 0 : FIVE;
        for (int i = first; i < first + FIVE; i++) z->in_fives_shown[i] = false;
        task->step = FIVES + first;
    } else if (task->step >= TENS) {
        for (int i = 0; i < TEN; i++) z->in_ten_shown[i] = false;
        task->step = TENS;
    } else {
        return;
    }
    task_set_buttons(g, KEEP, KEEP, KEEP, 0, KEEP, KEEP);
}

static int command(Game *g, int number)
{
    Z11 *z = g->screen;
    Task *task = &z->task;
    switch (number) {
    case COMMAND_MODE_A:
    case COMMAND_MODE_B:
        task->mode_a = number == COMMAND_MODE_A;
        if (task->phase >= RESULT) once_more(g, z);
        else count_fives(g, z);
        break;
    case COMMAND_REPEAT:
        if (task->phase >= GUESS && task->phase <= COUNT) task_tell_aside(g, task, "DZ%dL7");
        else if (task->phase != AGAIN) break;
        else if (task->step >= TENS) task_tell_aside(g, task, "DZ%dL19");
        else if (task->step >= FIVES && task->step < CHOOSE)
            task_tell_aside(g, task, task->mode_a ? "DZ%dL12" : "DZ%dL16");
        break;
    case COMMAND_AGAIN:
        empty_tray(g, z);
        g->redraw = true;
        break;
    case COMMAND_NEW: explain(g, z); break;
    case COMMAND_BACK: return g->settings.menu;
    default: break;
    }
    return 0;
}

static void second(Game *g)
{
    Task *task = &((Z11 *)g->screen)->task;
    if (task->phase == PHASE_FINISHED) {
        task_second(g, task);
        return;
    }
    if (task->phase != COUNT && (task->phase != AGAIN || !task->mode_a || task->step < FIVES || task->step >= CHOOSE))
        return;
    task->seconds++;
    if (task->mode_a && task->seconds >= 60) {
        task_speak(g, task, "Z11DLS2", "DLS2");
        task->seconds = 0;
    } else if (task->seconds == 30) {
        task_speak(g, task, "Z11DLS5", "DLS5");
    }
}

static void describe(Game *g, char *out, size_t size) { task_describe(&((Z11 *)g->screen)->task, out, size); }

const ScreenClass z11_screen = { sizeof(Z11), load, unload, mouse, command, second, draw_scene, draw, describe };
