/* Task 7: put the things on the shelf, then count them there or choose their number. docs/tasks/Z07.md. */
#include "screens/screens.h"
#include "screens/task.h"

enum { LEAST = 21, NUMBERS = 3, THINGS = LEAST + NUMBERS - 1, LOOKS = 3, CHOICES = 4, OUTCOME = 5, SWAP = 1000,
       SHELF_X = 180, SHELF_Y = 115, PITCH = 17, COLUMN_X = 220, COLUMN_PITCH = 132, COLUMN_Y = 360, LIFT = 80 };

typedef struct {
    int look;
    SDL_Point at;
    bool solid;  /* not yet counted */
    bool placed; /* on the shelf */
    bool hidden; /* in the hand, or changing places */
} Thing;

typedef struct {
    Task task;
    Sprite panel, lying, standing;
    Sprite first_tile[NUMBERS], other_tiles[CHOICES - 1], result[NUMBERS];
    Tiles tiles;
    bool panel_shown;
    int panel_frame;
    Anim result_anim;
    Thing things[THINGS];
    int order[THINGS]; /* the things on the shelf from the left */
    int placed, next_x;
    bool dragging, over_shelf;
    int dragged;
    SDL_Point pointer;
    int swapped[2];
    int swap_phase, swap_step; /* where it goes on afterwards */
} Z07;

static void new_number(Game *g, Z07 *z) { z->task.count = LEAST + task_random(g, NUMBERS); }

/* Three heaps, each a little crooked. */
static void lay_heaps(Game *g, Z07 *z, bool new_looks)
{
    int x = COLUMN_X, y = COLUMN_Y;
    for (int i = 0; i < z->task.count; i++) {
        Thing *a = &z->things[i];
        int look = new_looks ? task_random(g, LOOKS) : a->look;
        *a = (Thing){ .look = look, .at = { x + task_scaled(g, 16), y }, .solid = true };
        x += COLUMN_PITCH;
        if (i % 3 == 2) {
            x = COLUMN_X;
            y -= PITCH;
        }
    }
    z->placed = 0;
    z->next_x = SHELF_X;
}

static void new_round(Game *g, Z07 *z)
{
    z->task.phase = GUESS;
    z->task.step = START;
    z->task.seconds++;
    z->panel_shown = z->dragging = false;
    tiles_reset(&z->tiles);
    lay_heaps(g, z, true);
    task_set_buttons(g, 0, 0, 0, 0, 0, 0);
    game_post(g, COMMAND_REDRAW);
}

static void show_number(Game *g, Z07 *z, int phase)
{
    z->task.phase = phase;
    z->task.step = START;
    z->panel_shown = true;
    z->panel_frame = 1;
    anim_start(&z->result_anim, z->result[z->task.count - LEAST].count, SPRITE_FPS, true);
    z->task.anim.frame = 0;
    z->task.anim.step = 0;
    task_set_buttons(g, 0, 0, 0, 0, 0, 0);
}

static void answered(Game *g, Z07 *z)
{
    char name[16];
    show_number(g, z, OUTCOME);
    SDL_snprintf(name, sizeof name, "DEND%d", z->task.count);
    audio_play(&g->audio, name, VOLUME_FULL);
    game_post(g, COMMAND_REDRAW);
}

static void uncount(Z07 *z)
{
    for (int i = 0; i < z->task.count; i++) {
        z->things[i].solid = true;
        z->things[i].hidden = false;
    }
}

static void ask(Game *g, Z07 *z)
{
    z->task.phase = COUNT;
    z->task.step = START;
    z->panel_shown = false;
    uncount(z);
    z->tiles.sprites[0] = &z->first_tile[z->task.count - LEAST];
    if (z->task.mode_a) game_post(g, COMMAND_REDRAW);
    task_set_buttons(g, 0, 0, 0, 0, 0, 0);
}

static bool load(Game *g)
{
    Z07 *z = g->screen;
    if (!task_load(g, &z->task)) return false;
    Sprite *sprites[3 + 2 * NUMBERS + CHOICES - 1] = { &z->panel, &z->lying, &z->standing };
    int n = 3;
    for (int i = 0; i < NUMBERS; i++) sprites[n++] = &z->first_tile[i];
    for (int i = 0; i < CHOICES - 1; i++) sprites[n++] = z->tiles.sprites[i + 1] = &z->other_tiles[i];
    for (int i = 0; i < NUMBERS; i++) sprites[n++] = &z->result[i];
    if (!task_load_bundle(g, "ZADANIA/Z07.GFX", sprites, n)) return false;
    z->tiles.sprites[0] = &z->first_tile[0];
    z->tiles.count = CHOICES;
    z->task.mode_a = true;
    new_number(g, z);
    new_round(g, z);
    return true;
}

static void unload(Game *g)
{
    Z07 *z = g->screen;
    task_free(&z->task);
    sprite_free(&z->panel);
    sprite_free(&z->lying);
    sprite_free(&z->standing);
    for (int i = 0; i < NUMBERS; i++) {
        sprite_free(&z->first_tile[i]);
        sprite_free(&z->result[i]);
    }
    for (int i = 0; i < CHOICES - 1; i++) sprite_free(&z->other_tiles[i]);
}

static void draw_things_before(Game *g, Z07 *z, const SpriteTarget *t)
{
    if (z->panel_shown && z->panel_frame) task_draw_number(g, &z->result_anim, &z->result[z->task.count - LEAST], t);
    task_draw(g, &z->task, t);
}

static void draw_scene(Game *g, const SpriteTarget *still)
{
    Z07 *z = g->screen;
    const SpriteTarget here = { still->pixels, still->pixels, still->w, still->h, FAULT_NONE, false };
    for (int i = z->placed - 1; i >= 0; i--) {
        const Thing *a = &z->things[z->order[i]];
        SpriteTarget t = here;
        t.half = !a->solid;
        if (a->placed && !a->hidden) sprite_draw(&z->standing, a->look, &t, a->at.x, a->at.y);
    }
    if (z->panel_shown) {
        sprite_draw(&z->panel, z->panel_frame, &here, 0, 0);
        for (int i = 0; !z->panel_frame && i < CHOICES; i++) tiles_draw(&z->tiles, i, &here);
    }
    for (int i = 0; i < z->task.count; i++) {
        const Thing *a = &z->things[i];
        if (!a->placed && !a->hidden && a->solid) sprite_draw(&z->lying, a->look, &here, a->at.x, a->at.y);
    }
    /* Everything stands still while something is carried, so it all belongs to the scene (0x4348c0). */
    if (z->dragging) draw_things_before(g, z, &here);
}

/* The things change places in an arc, one over the other (0x4350b0, 0x435160). */
static void start_swap(Game *g, Z07 *z, int a, int b)
{
    z->swap_phase = z->task.phase;
    z->swap_step = z->task.step;
    z->task.phase = SWAP;
    z->task.step = 0;
    z->swapped[0] = a;
    z->swapped[1] = b;
    for (int i = 0; i < 2; i++) {
        z->things[z->swapped[i]].hidden = true;
        z->things[z->swapped[i]].placed = z->things[z->swapped[i]].solid = false;
    }
    task_set_buttons(g, 0, 0, 0, 0, 0, 0);
    game_post(g, COMMAND_REDRAW);
}

static void step_swap(Game *g, Z07 *z, const SpriteTarget *t)
{
    Thing *a = &z->things[z->swapped[0]], *b = &z->things[z->swapped[1]];
    SDL_Point p = a->at, q = b->at;
    if (g->redraw) return;
    int k = (z->task.step & 63) + 1, across = (k * (b->at.x - a->at.x + 1)) >> 6, up = k * LIFT >> 6;
    if (z->task.step < 64) {
        p.y -= up;
        q.y += up;
    } else if (z->task.step < 128) {
        p = (SDL_Point){ p.x + across, p.y - LIFT };
        q = (SDL_Point){ q.x - across, q.y + LIFT };
    } else {
        if (z->task.step == 160) audio_play(&g->audio, "DS9", VOLUME_FULL);
        p = (SDL_Point){ b->at.x, a->at.y - LIFT + up };
        q = (SDL_Point){ a->at.x, b->at.y + LIFT - up };
    }
    SpriteTarget here = *t;
    here.half = true;
    sprite_draw(&z->standing, a->look, &here, p.x, p.y);
    sprite_draw(&z->standing, b->look, &here, q.x, q.y);
    if (++z->task.step < 192) return;
    a->placed = b->placed = true;
    a->hidden = b->hidden = false;
    z->task.phase = z->swap_phase;
    z->task.step = z->swap_step;
}

static void arrange(Z07 *z)
{
    z->next_x = SHELF_X;
    for (int i = 0; i < z->placed; i++) {
        Thing *a = &z->things[z->order[i]];
        a->at.x = z->next_x;
        a->solid = true;
        z->next_x += PITCH;
    }
}

static void exchange(Z07 *z, int i, int j)
{
    int kept = z->order[i];
    z->order[i] = z->order[j];
    z->order[j] = kept;
}

static void step_filling(Game *g, Z07 *z)
{
    Task *task = &z->task;
    char name[16];
    if (task->step == CHOOSE || !task_done(g, task)) return;
    switch (task->step++) {
    case START: break;
    case START + 1: task_tell(g, task, "DZ%dL1"); break;
    case START + 2:
        task_set_buttons(g, 0, 0, 1, 0, 1, 1);
        task->step = CHOOSE;
        break;
    default:
        task_play(g, task, "Z07_8M", true);
        SDL_snprintf(name, sizeof name, "DLICZ%d", z->placed);
        audio_play(&g->audio, name, VOLUME_FULL);
        task->step = CHOOSE;
        break;
    }
}

/* All are on the shelf. Three pairs change places: is their number still the same? (0x435460) */
static void step_changing(Game *g, Z07 *z)
{
    Task *task = &z->task;
    char name[16];
    switch (task->step) {
    case CHOOSE + 1:
        task->step++;
        exchange(z, 4, 8);
        arrange(z);
        start_swap(g, z, z->order[11], z->order[16]);
        return;
    case CHOOSE + 2:
        task->step++;
        exchange(z, 11, 16);
        arrange(z);
        start_swap(g, z, z->order[2], z->order[task->count - 1]);
        return;
    case CHOOSE + 3: /* the third pair goes back to where it was */
        arrange(z);
        task->step = START + 4;
        game_post(g, COMMAND_REDRAW);
        return;
    case START + 6: return; /* a mode has to be chosen */
    default: break;
    }
    if (!task_done(g, task)) return;
    switch (task->step++) {
    case START:
        SDL_snprintf(name, sizeof name, "DEND%d", task->count);
        audio_play(&g->audio, name, VOLUME_FULL);
        break;
    case START + 1:
        task_play(g, task, "Z07_8D", true);
        audio_play(&g->audio, "DS3", VOLUME_FULL);
        break;
    case START + 2: task_tell(g, task, "DZ%dL3"); break;
    case START + 3:
        z->panel_shown = false;
        task->step = CHOOSE;
        game_post(g, COMMAND_REDRAW);
        break;
    case START + 4:
        task_tell(g, task, "DZ%dL4");
        game_post(g, COMMAND_REDRAW);
        break;
    case START + 5:
        task_set_buttons(g, 1, 1, 0, 0, 1, 1);
        task_introduce_modes(g, task);
        break;
    case CHOOSE: start_swap(g, z, z->order[4], z->order[8]); break;
    default: break;
    }
}

static void step_asked(Game *g, Z07 *z)
{
    Task *task = &z->task;
    if (task->step < START || !task_done(g, task)) return;
    if (task->step++ == START) {
        task_tell(g, task, task->mode_a ? "DZ%dL7" : "DZ%dL5");
        return;
    }
    z->panel_shown = task->mode_a;
    z->panel_frame = 0;
    tiles_reset(&z->tiles);
    task_play(g, task, "Z07_8M", false);
    game_post(g, COMMAND_REDRAW);
    task->step = task->mistakes = task->seconds = 0;
    task_set_buttons(g, !task->mode_a, task->mode_a, 1, 0, 1, 1);
}

static void step_outcome(Game *g, Z07 *z)
{
    Task *task = &z->task;
    if (!task_done(g, task)) return;
    switch (task->step++) {
    case START:
        task_play(g, task, "Z07_8D", true);
        audio_play(&g->audio, "DS3", VOLUME_FULL);
        break;
    case START + 1: task_tell(g, task, "DZ%dL6"); break;
    default: task_finish(g, task); break;
    }
}

static void draw(Game *g, const SpriteTarget *t)
{
    Z07 *z = g->screen;
    if (z->dragging) {
        if (g->redraw) return;
        SpriteTarget here = *t;
        here.half = !z->over_shelf;
        int w = (int)z->lying.width, h = (int)z->lying.height;
        int x = z->pointer.x - w / 2, y = z->pointer.y - h / 2;
        x = SDL_clamp(x, 0, t->w - w);
        y = SDL_clamp(y, 0, t->h - h);
        sprite_draw(&z->lying, z->things[z->dragged].look, &here, x, y);
        return;
    }
    draw_things_before(g, z, t);
    switch (z->task.phase) {
    case GUESS: step_filling(g, z); break;
    case GUESSED: step_changing(g, z); break;
    case COUNT: step_asked(g, z); break;
    case OUTCOME: step_outcome(g, z); break;
    case SWAP: step_swap(g, z, t); break;
    default: break;
    }
}

static bool take_thing(Game *g, Z07 *z, MouseCode code, int x, int y)
{
    for (int i = z->task.count - 1; i >= 0; i--) {
        Thing *a = &z->things[i];
        if (a->placed || !sprite_hit(&z->lying, a->look, a->at.x, a->at.y, x, y)) continue;
        if (code == MOUSE_DOWN) {
            a->hidden = true;
            z->dragged = i;
            z->dragging = true;
            z->over_shelf = false;
            z->task.anim.frame = 0;
            z->task.anim.step = 0;
            g->redraw = true;
        }
        return true;
    }
    return false;
}

static void carry_thing(Game *g, Z07 *z, MouseCode code, int x, int y)
{
    Thing *a = &z->things[z->dragged];
    z->over_shelf = x >= 182 && x <= 613 && y >= 133 && y <= 261;
    if (code != MOUSE_UP) return;
    a->hidden = false;
    z->dragging = false;
    g->redraw = true;
    if (!z->over_shelf) {
        audio_play(&g->audio, "DS2", VOLUME_FULL);
        return;
    }
    a->placed = true;
    a->at = (SDL_Point){ z->next_x, SHELF_Y };
    z->next_x += PITCH;
    z->order[z->placed++] = z->dragged;
    audio_play(&g->audio, "DS9", VOLUME_FULL);
    task_set_buttons(g, KEEP, KEEP, KEEP, 1, KEEP, KEEP);
    if (z->placed == z->task.count) show_number(g, z, GUESSED);
    else z->task.step = CHOOSE + 1;
}

static bool choose_number(Game *g, Z07 *z, MouseCode code, int x, int y)
{
    int hit = tiles_hit(&z->tiles, x, y);
    if (hit < 0 || code != MOUSE_DOWN) return hit >= 0;
    if (hit == 0) {
        answered(g, z);
    } else if (++z->task.mistakes == 1) {
        audio_play(&g->audio, "DS2", VOLUME_FULL);
    } else {
        task_speak(g, &z->task, "Z7DLS2", "DLS2");
        z->task.mistakes = 0;
    }
    return true;
}

static bool count_thing(Game *g, Z07 *z, MouseCode code, int x, int y)
{
    Task *task = &z->task;
    char name[16];
    int left = SHELF_X - PITCH + (int)z->standing.width;
    if (y <= 138 || y >= 200 || x < left || x >= left + PITCH * task->count) return false;
    if (code != MOUSE_DOWN) return true;
    Thing *a = &z->things[z->order[(x - left) / PITCH]];
    if (!a->solid) {
        audio_play(&g->audio, "DS2", VOLUME_FULL);
        return true;
    }
    task_set_buttons(g, KEEP, KEEP, KEEP, 1, KEEP, KEEP);
    a->solid = false;
    if (++task->step == task->count) {
        answered(g, z);
        return true;
    }
    SDL_snprintf(name, sizeof name, "DLICZ%d", task->step);
    audio_play(&g->audio, name, VOLUME_FULL);
    task_replay(g, task);
    return true;
}

static bool mouse(Game *g, MouseCode code, int x, int y)
{
    Z07 *z = g->screen;
    Task *task = &z->task;
    bool active = false;
    if (code == MOUSE_DOUBLE) code = MOUSE_DOWN;
    task->seconds = 0;
    z->pointer = (SDL_Point){ x, y };
    if (z->dragging) {
        carry_thing(g, z, code, x, y);
        return false;
    }
    if (task->phase == GUESS && (task->step == CHOOSE || task->step == CHOOSE + 1))
        active = take_thing(g, z, code, x, y);
    else if (task->phase == COUNT && task->step < task->count)
        active = task->mode_a ? choose_number(g, z, code, x, y) : count_thing(g, z, code, x, y);
    if (z->dragging) return active;
    return task_mouse(g, task, code, x, y) || active;
}

static int command(Game *g, int number)
{
    Z07 *z = g->screen;
    Task *task = &z->task;
    switch (number) {
    case COMMAND_MODE_A:
    case COMMAND_MODE_B:
        task->mode_a = number == COMMAND_MODE_A;
        ask(g, z);
        break;
    case COMMAND_REPEAT:
        if (task->phase == GUESS || task->phase == GUESSED) task_tell_aside(g, task, "DZ%dL1");
        else if (task->phase == COUNT) task_tell_aside(g, task, task->mode_a ? "DZ%dL7" : "DZ%dL5");
        break;
    case COMMAND_AGAIN:
        if (task->phase == GUESS) {
            lay_heaps(g, z, false);
            task->step = CHOOSE;
            task_set_buttons(g, KEEP, KEEP, KEEP, 0, KEEP, KEEP);
        } else if (task->phase == COUNT) {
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

/* Only filling the shelf has a reminder: in the original the seconds do not run while counting (0x436120). */
static void second(Game *g)
{
    Task *task = &((Z07 *)g->screen)->task;
    if (task->phase == PHASE_FINISHED) {
        task_second(g, task);
    } else if (task->phase == GUESS && (task->step == CHOOSE || task->step == CHOOSE + 1) && ++task->seconds == 30) {
        task_speak(g, task, "Z7DLS2", "DZ7L2");
        task->seconds = 0;
    }
}

static void describe(Game *g, char *out, size_t size) { task_describe(&((Z07 *)g->screen)->task, out, size); }

const ScreenClass z07_screen = { sizeof(Z07), load, unload, mouse, command, second, draw_scene, draw, describe };
