/* Tasks 21 and 22: two scales and the signs =, < and >. docs/tasks/Z21.md. */
#include "screens/screens.h"
#include "screens/task.h"

enum { MOST_THINGS = 20, SIGNS = 3, BLINK = 16, MOVE_STEPS = 32, MOVING = 1000 };
enum { THIRD_PICTURE = 0x17B }; /* the third button is "ready" here */
enum { SIGN_X = 587, SIGN_Y = 271, SIGN_STEP = 44, SIGN_SIZE = 56 };
enum { CHOOSE_SIGN = 250, CHOOSE_AGAIN = 350, CHOSEN = 50, LOAD_A = 450, READY_A = 500, LOAD_B = 150, READY_B = 200 };
enum { REMINDER = 30 };

typedef enum { LEFT, RIGHT, HEAP } Where;
typedef enum { EQUAL, LESS, MORE } Relation;

typedef struct {
    int things, tiles, shown_left, shown_right; /* the last two: how many the explanation puts on the scales */
    int figure_x, width, heap_columns, pile_columns;
    int pile_x[2], pile_w;
    bool loose;             /* any thing can be taken, and the others close up */
    const char *bundle, *praise_b, *sound_b;
} Rules;

static const Rules rules21 = { 20, 21, 3, 3, 0, 35, 10, 6, { 78, 362 }, 245, false, "ZADANIA/Z21.GFX",
                               "Z21DLS12", "DLS12" };
static const Rules rules22 = { 14, 25, 1, 2, 32, 50, 7, 4, { 90, 374 }, 200, true, "ZADANIA/Z22.GFX",
                               "Z22DLS15", "DLS15" };
static const int values22[14] = { 5, 3, 2, 1, 1, 1, 1, 4, 1, 1, 1, 1, 1, 1 }; /* 0x472d30 */

static const SDL_Rect heap_area = { 222, 333, 350, 69 };
static const SDL_Rect sign_area = { 294, 123, 56, 55 };
enum { PILE_Y = 79, PILE_H = 139, TOP_H = 69, HEAP_Y = 332, ROW = 35 };

typedef struct {
    SDL_Point at;
    int value;
    bool half, in_heap, hidden;
} Thing;

typedef struct {
    Task task;
    const Rules *rules;
    Sprite carried_sign, middle_sign, signs[SIGNS], thing, numbers[MOST_TILES];
    Tiles tiles;
    int lit;               /* the number that turns, -1 if none */
    bool sign_shown[SIGNS], middle_shown;
    int middle_frame, sign_blink[SIGNS];
    Thing things[MOST_THINGS];
    int pile[2][MOST_THINGS], count[2];
    bool first;            /* the third button was not introduced yet */
    int change[2];
    int to_move, moving, before_phase, before_step;
    int dragged;
    Where from;
    bool dragging, drags_sign, over;
    SDL_Point pointer;
} Z21;

static bool in_rect(SDL_Rect r, int x, int y) { return SDL_PointInRect(&(SDL_Point){ x, y }, &r); }

static int placed(const Z21 *z) { return z->count[LEFT] + z->count[RIGHT]; }

static SDL_Point heap_place(const Z21 *z, int i)
{
    const Rules *r = z->rules;
    return (SDL_Point){ heap_area.x + i % r->heap_columns * r->width, HEAP_Y + i / r->heap_columns * ROW };
}

static SDL_Point pile_place(const Z21 *z, int side, int i)
{
    const Rules *r = z->rules;
    return (SDL_Point){ r->pile_x[side] + i % r->pile_columns * r->width, PILE_Y + i / r->pile_columns * ROW };
}

static SDL_Rect pile_area(const Z21 *z, int side, int height)
{
    return (SDL_Rect){ z->rules->pile_x[side], PILE_Y + 1, z->rules->pile_w, height };
}

static int sum(const Z21 *z, int side)
{
    int n = 0;
    for (int i = 0; i < z->count[side]; i++) n += z->things[z->pile[side][i]].value;
    return n;
}

static void compare(Z21 *z)
{
    int left = sum(z, LEFT), right = sum(z, RIGHT);
    z->task.count = left == right ? EQUAL : left < right ? LESS : MORE;
}

static void show_signs(Game *g, Z21 *z, bool show)
{
    for (int i = 0; i < SIGNS; i++) z->sign_shown[i] = show;
    g->redraw = true;
}

static void hide_middle(Game *g, Z21 *z)
{
    z->middle_shown = false;
    g->redraw = true;
}

static void all_to_heap(Z21 *z, bool half)
{
    z->count[LEFT] = z->count[RIGHT] = 0;
    z->lit = -1;
    z->dragging = false;
    for (int i = 0; i < z->rules->things; i++) {
        Thing *a = &z->things[i];
        a->at = heap_place(z, i);
        a->half = half;
        a->in_heap = true;
        a->hidden = false;
    }
}

static void new_round(Game *g, Z21 *z)
{
    z->task.phase = GUESS;
    z->task.step = START;
    z->task.seconds++;
    all_to_heap(z, true);
    show_signs(g, z, false);
    hide_middle(g, z);
    task_set_buttons(g, 0, 0, 0, 0, 0, 0);
}

static void start_part(Game *g, Z21 *z)
{
    z->task.phase = z->task.mode_a ? GUESSED : COUNT;
    z->task.step = START;
    all_to_heap(z, false);
    show_signs(g, z, false);
    z->first = true;
    g->buttons[2].sound = z->task.mode_a ? "DLP21_3" : "P21_3A";
    task_set_buttons(g, 0, 0, 0, 0, 0, 0);
}

static bool load(Game *g)
{
    static const int pictures[TASK_BUTTONS] = { 0x179, 0x17A, THIRD_PICTURE, 0x17D, 0x17E, 0x17F };
    static const char *const sounds[TASK_BUTTONS] = { "DLP21_1", "DLP21_2", "DLP21_3", "DLP21_4", "DLP21_5",
                                                      "DLP21_6" };
    Z21 *z = g->screen;
    z->rules = task_number(g) == 22 ? &rules22 : &rules21;
    Sprite *sprites[3 + SIGNS + MOST_TILES] = { &z->carried_sign, &z->middle_sign };
    for (int i = 0; i < SIGNS; i++) sprites[2 + i] = &z->signs[i];
    sprites[2 + SIGNS] = &z->thing;
    for (int i = 0; i < z->rules->tiles; i++) sprites[3 + SIGNS + i] = z->tiles.sprites[i] = &z->numbers[i];
    z->tiles.count = z->rules->tiles;
    z->task.x = z->rules->figure_x;
    z->task.mode_a = true;
    for (int i = 0; i < z->rules->things; i++) z->things[i].value = z->rules->loose ? values22[i] : 1;
    if (!task_load_buttons(g, &z->task, pictures, sounds) ||
        !task_load_bundle(g, z->rules->bundle, sprites, 3 + SIGNS + z->rules->tiles))
        return false;
    new_round(g, z);
    return true;
}

static void unload(Game *g)
{
    Z21 *z = g->screen;
    task_free(&z->task);
    sprite_free(&z->carried_sign);
    sprite_free(&z->middle_sign);
    sprite_free(&z->thing);
    for (int i = 0; i < SIGNS; i++) sprite_free(&z->signs[i]);
    for (int i = 0; i < MOST_TILES; i++) sprite_free(&z->numbers[i]);
}

static int thing_frame(const Thing *a) { return a->value - 1; }

static void draw_moving(Game *g, Z21 *z, const SpriteTarget *t)
{
    if (z->lit >= 0) tiles_play(g, &z->tiles, z->lit, t);
    task_draw(g, &z->task, t);
}

static void draw_scene(Game *g, const SpriteTarget *still)
{
    Z21 *z = g->screen;
    const SpriteTarget here = { still->pixels, still->pixels, still->w, still->h, FAULT_NONE, false };
    for (int i = 0; i < SIGNS; i++)
        if (z->sign_shown[i]) sprite_draw(&z->signs[i], 0, &here, 0, 0);
    for (int i = 0; i < z->rules->things; i++) {
        const Thing *a = &z->things[i];
        SpriteTarget mix = here;
        mix.half = a->half;
        if (!a->hidden) sprite_draw(&z->thing, thing_frame(a), &mix, a->at.x, a->at.y);
    }
    if (z->middle_shown) sprite_draw(&z->middle_sign, z->middle_frame, &here, 0, 0);
    if (z->dragging) draw_moving(g, z, still);
}

static void step_opening(Game *g, Z21 *z)
{
    Task *task = &z->task;
    if (task->step > START + 2 || (task->step > START && !task_done(g, task))) return;
    switch (task->step++) {
    case START: break;
    /* Task 22 has no recording of its own here. */
    case START + 1: task_speak(g, task, z->rules->loose ? "DZ22L0" : "DZ21L0", "DZ21L0"); break;
    default:
        task_set_buttons(g, 1, 1, 0, 0, 1, 1);
        task_introduce_modes(g, task);
        break;
    }
}

/* Things go by themselves, 'n' of them one after the other: from the heap to a scale, or back if n < 0. */
static void move_things(Z21 *z, int n, int side)
{
    if (!n) return;
    z->to_move = SDL_abs(n);
    z->before_phase = z->task.phase;
    z->before_step = z->task.step;
    z->task.phase = MOVING;
    z->task.step = MOVING * (1 + side + (n < 0 ? 2 : 0));
}

static void end_moving(Z21 *z)
{
    z->task.phase = z->before_phase;
    z->task.step = z->before_step;
}

static int heap_thing(const Z21 *z, SDL_Point at)
{
    for (int i = 0; i < z->rules->things; i++) {
        const Thing *a = &z->things[i];
        if (a->in_heap && a->at.x == at.x && a->at.y == at.y) return i;
    }
    return -1;
}

static void put_on(Z21 *z, int thing, int side)
{
    z->things[thing].at = pile_place(z, side, z->count[side]);
    z->things[thing].in_heap = false;
    z->pile[side][z->count[side]++] = thing;
}

static void step_moving(Game *g, Z21 *z, const SpriteTarget *t)
{
    Task *task = &z->task;
    int kind = task->step / MOVING - 1, side = kind & 1, n = task->step % MOVING;
    bool back = kind >= 2;
    if (n == 0) {
        if (back) z->moving = z->count[side] ? z->pile[side][z->count[side] - 1] : -1;
        else z->moving = placed(z) < z->rules->things ? heap_thing(z, heap_place(z, placed(z))) : -1;
        if (z->moving < 0) {
            end_moving(z);
            return;
        }
        z->things[z->moving].hidden = true;
        g->redraw = true;
    }
    Thing *a = &z->things[z->moving];
    SDL_Point to = back ? heap_place(z, placed(z) - 1) : pile_place(z, side, z->count[side]);
    n++;
    task->step++;
    sprite_draw(&z->thing, thing_frame(a), t, (to.x * n + a->at.x * (MOVE_STEPS - n)) >> 5,
                (to.y * n + a->at.y * (MOVE_STEPS - n)) >> 5);
    if (n < MOVE_STEPS) return;
    game_post(g, COMMAND_REDRAW);
    a->hidden = false;
    if (back) {
        z->count[side]--;
        a->at = to;
        a->in_heap = true;
    } else {
        put_on(z, z->moving, side);
    }
    if (--z->to_move < 1) end_moving(z);
    else task->step = MOVING * (kind + 1);
}

/* What changes on the scales before the next question. Once in 32768 times it is nothing. */
static void choose_change(Game *g, Z21 *z)
{
    int *c = z->change, way = task_scaled(g, 6);
    c[LEFT] = c[RIGHT] = 0;
    if (way > 5) return;
    if (way == 2 || way == 3 || way == 5) c[LEFT] = c[RIGHT] = 1;
    if (way != 2) c[task_scaled(g, 2) == 1 ? LEFT : RIGHT] = way == 0 ? 1 : way >= 4 ? -1 : 2;
    for (int i = 0; i < 2; i++)
        if ((c[i] > 0 && z->count[i] == z->rules->things) || (c[i] < 0 && z->count[i] == 0)) c[i] = -c[i];
}

static void praise(Game *g, Task *task)
{
    char name[16];
    SDL_snprintf(name, sizeof name, "Z%d_8D", task_number(g));
    task_play(g, task, name, true);
    audio_play(&g->audio, "DS3", VOLUME_FULL);
}

/* The figure's animation "Z21DLS14" with the recording "DLS14", which many tasks share. */
static void tell_shared(Game *g, Task *task, int number)
{
    char name[16], sound[16];
    SDL_snprintf(name, sizeof name, "Z%dDLS%d", task_number(g), number);
    SDL_snprintf(sound, sizeof sound, "DLS%d", number);
    task_play(g, task, name, true);
    audio_play(&g->audio, sound, VOLUME_FULL);
}

static void play_short(Game *g, Task *task, char which)
{
    char name[16];
    SDL_snprintf(name, sizeof name, "Z%d_8%c", task_number(g), which);
    task_play(g, task, name, true);
}

static void ask_for_sign(Game *g, Z21 *z, int step)
{
    compare(z);
    z->task.step = step;
    task_set_buttons(g, !z->task.mode_a, z->task.mode_a, 0, 0, 1, 1);
}

static void set_ready(Game *g, Z21 *z) { task_set_buttons(g, KEEP, KEEP, placed(z) > 0, KEEP, KEEP, KEEP); }

/* A sign blinks while it is explained. */
static void blink_sign(Game *g, Z21 *z, int sign)
{
    if (task_done(g, &z->task)) {
        z->sign_shown[sign] = true;
        z->task.step++;
    } else {
        z->sign_blink[sign] = (z->sign_blink[sign] + 1) % BLINK;
        if (z->sign_blink[sign] == BLINK / 2) z->sign_shown[sign] = false;
        else if (z->sign_blink[sign] == 0) z->sign_shown[sign] = true;
        else return;
    }
    g->redraw = true;
}

/* Speech is over; the figure may still move. */
static bool quiet(const Game *g) { return !g->redraw && !audio_playing(&g->audio); }

/* First button: the figure fills the scales and the player compares; then the other way round. Without end. */
static void step_comparing(Game *g, Z21 *z)
{
    Task *task = &z->task;
    int step = task->step;
    if (step == 201 || step == 203 || step == 205) {
        blink_sign(g, z, (step - 201) / 2);
        return;
    }
    if (step == CHOOSE_SIGN || step == CHOOSE_AGAIN || step == LOAD_A) return;
    if (step == 403 ? !quiet(g) : !task_done(g, task)) return;
    task->step++;
    switch (step) {
    case 100: task_tell(g, task, "DZ%dL1A"); break;
    case 101:
        task_tell(g, task, "DZ%dL1B");
        move_things(z, z->rules->shown_left, LEFT);
        break;
    case 102:
        task_tell(g, task, "DZ%dL1C");
        move_things(z, z->rules->shown_right, RIGHT);
        break;
    case 103:
        task_tell(g, task, "DZ%dL1D");
        task->step = 200;
        break;
    case 200: task_tell(g, task, "DZ%dL2A"); break;
    case 202: task_tell(g, task, "DZ%dL2B"); break;
    case 204: task_tell(g, task, "DZ%dL2C"); break;
    case 206: task_tell(g, task, "DZ%dL2D"); break;
    case 207: break;
    case 208:
        show_signs(g, z, true);
        ask_for_sign(g, z, CHOOSE_SIGN);
        break;
    case 300:
        task_set_buttons(g, 0, 0, 0, 0, 0, 0);
        praise(g, task);
        break;
    case 301:
    case 401: tell_shared(g, task, 14); break;
    case 302:
        hide_middle(g, z);
        choose_change(g, z);
        move_things(z, z->change[LEFT], LEFT);
        break;
    case 303:
        game_post(g, COMMAND_REDRAW);
        move_things(z, z->change[RIGHT], RIGHT);
        break;
    case 304: tell_shared(g, task, 13); break;
    case 305:
        show_signs(g, z, true);
        ask_for_sign(g, z, CHOOSE_AGAIN);
        break;
    case 400:
        task_set_buttons(g, 0, 0, 0, 0, 0, 0);
        show_signs(g, z, false);
        praise(g, task);
        break;
    case 402:
        hide_middle(g, z);
        if (z->first) {
            task_tell(g, task, "DZ%dL4");
            task_introduce_third(g, task);
        } else {
            task_play(g, task, z->rules->loose ? "DZ22L4" : "DZ21L4A", true);
            audio_play(&g->audio, z->rules->loose ? "DZ22L4A" : "DZ21L4A", VOLUME_FULL);
        }
        break;
    case 403:
        z->first = false;
        task->step = LOAD_A;
        if (z->rules->loose) {
            task_stand_still(task);
            game_post(g, COMMAND_REDRAW);
            task_set_buttons(g, 0, 0, 1, 0, 1, 1);
        } else {
            task_set_buttons(g, 0, 1, placed(z) > 0, 0, 1, 1);
        }
        break;
    case READY_A:
        task_set_buttons(g, 0, 0, 0, 0, 0, 0);
        play_short(g, task, 'K');
        break;
    case 501: tell_shared(g, task, 16); break;
    case 502: play_short(g, task, 'A'); break;
    case 503: tell_shared(g, task, 17); break;
    case 504:
        compare(z);
        z->middle_frame = task->count;
        z->middle_shown = true;
        praise(g, task);
        break;
    case 505:
        hide_middle(g, z);
        tell_shared(g, task, 18);
        break;
    case 506: {
        choose_change(g, z);
        game_post(g, COMMAND_REDRAW);
        int side = z->change[LEFT] ? LEFT : RIGHT;
        move_things(z, z->change[side], side);
        z->change[side] = 0;
        break;
    }
    case 507:
        game_post(g, COMMAND_REDRAW);
        move_things(z, z->change[RIGHT], RIGHT);
        break;
    case 508:
        show_signs(g, z, true);
        task_tell(g, task, "DZ%dL5");
        break;
    default:
        if (z->rules->loose) ask_for_sign(g, z, CHOOSE_AGAIN);
        else task->step = 305;
        break;
    }
}

/* Second button: the player fills the scales and compares, again and again. */
static void step_filling(Game *g, Z21 *z)
{
    Task *task = &z->task;
    int step = task->step;
    if (step == LOAD_B || step == CHOOSE_SIGN) return;
    if (step == 303 && !z->rules->loose ? !quiet(g) : !task_done(g, task)) return;
    task->step++;
    switch (step) {
    case 100:
        show_signs(g, z, false);
        hide_middle(g, z);
        task_set_buttons(g, 0, 0, 0, 0, 0, 0);
        play_short(g, task, 'A');
        break;
    case 101: task_tell(g, task, "DZ%dL7"); break;
    case 102:
        task->step = LOAD_B;
        task_set_buttons(g, 1, 0, placed(z) > 0, 0, 1, 1);
        break;
    case READY_B:
        task_set_buttons(g, 0, 0, 0, 0, 0, 0);
        play_short(g, task, 'A');
        break;
    case 201:
        task_play(g, task, z->rules->praise_b, true);
        audio_play(&g->audio, z->rules->sound_b, VOLUME_FULL);
        show_signs(g, z, true);
        break;
    case 202: ask_for_sign(g, z, CHOOSE_SIGN); break;
    case 300:
        show_signs(g, z, false);
        task_set_buttons(g, 0, 0, 0, 0, 0, 0);
        praise(g, task);
        break;
    case 301: tell_shared(g, task, 14); break;
    case 302:
        hide_middle(g, z);
        if (z->rules->loose) {
            task_tell(g, task, "DZ%dL4");
        } else {
            task_play(g, task, "DZ21L6", true);
            audio_play(&g->audio, z->first ? "DZ21L6" : "DLS21", VOLUME_FULL);
        }
        break;
    default:
        task->step = 102;
        if (z->rules->loose) break;
        task_stand_still(task);
        z->first = false;
        game_post(g, COMMAND_REDRAW);
        break;
    }
}

static void draw(Game *g, const SpriteTarget *t)
{
    Z21 *z = g->screen;
    if (z->dragging) {
        if (g->redraw) return;
        if (z->drags_sign) task_draw_carried(t, &z->carried_sign, z->dragged, z->pointer, z->over);
        else task_draw_carried(t, &z->thing, thing_frame(&z->things[z->dragged]), z->pointer, z->over);
        return;
    }
    draw_moving(g, z, t);
    switch (z->task.phase) {
    case GUESS: step_opening(g, z); break;
    case GUESSED: step_comparing(g, z); break;
    case COUNT: step_filling(g, z); break;
    case MOVING: step_moving(g, z, t); break;
    default: break;
    }
}

/* The number of things on a scale turns while the mouse is over it. */
static void light_number(Game *g, Z21 *z, int x, int y)
{
    int lit = -1;
    for (int side = LEFT; side <= RIGHT; side++)
        if (in_rect(pile_area(z, side, TOP_H), x, y)) lit = SDL_min(sum(z, side), z->tiles.count - 1);
    if (lit == z->lit) return;
    if (lit >= 0) tiles_start(&z->tiles, lit, true);
    z->lit = lit;
    g->redraw = true;
}

static void start_dragging(Game *g, Z21 *z, int what, bool sign)
{
    z->dragged = what;
    z->dragging = true;
    z->drags_sign = sign;
    z->over = false;
    z->middle_shown = false;
    task_stand_still(&z->task);
    g->redraw = true;
}

static bool take_sign(Game *g, Z21 *z, MouseCode code, int x, int y)
{
    for (int i = SIGNS - 1; i >= 0; i--) {
        int top = SIGN_Y + SIGN_STEP * i;
        if (x < SIGN_X || x >= SIGN_X + SIGN_SIZE || y <= top || y >= top + SIGN_SIZE) continue;
        if (code == MOUSE_DOWN) {
            z->sign_shown[i] = false;
            start_dragging(g, z, i, true);
        }
        return true;
    }
    return false;
}

static void carry_sign(Game *g, Z21 *z, MouseCode code, int x, int y)
{
    Task *task = &z->task;
    char name[16];
    z->over = in_rect(sign_area, x, y);
    if (code != MOUSE_UP) return;
    z->dragging = false;
    z->sign_shown[z->dragged] = true;
    g->redraw = true;
    if (z->over && z->dragged == task->count) {
        z->middle_shown = true;
        z->middle_frame = z->dragged;
        task->step += CHOSEN;
        return;
    }
    audio_play(&g->audio, "DS2", VOLUME_FULL);
    if (!z->over) return;
    SDL_snprintf(name, sizeof name, "Z%dDLS11", task_number(g));
    task_speak(g, task, name, "DLS11");
}

/* In task 21 it is always the next one of the heap or the last one of a scale, wherever the mouse is. */
static int thing_at(Z21 *z, int x, int y, Where *from)
{
    int hit = 0;
    if (z->rules->loose) {
        while (hit < z->rules->things &&
               !sprite_hit(&z->thing, thing_frame(&z->things[hit]), z->things[hit].at.x, z->things[hit].at.y, x, y))
            hit++;
        if (hit == z->rules->things) return -1;
    }
    if (in_rect(heap_area, x, y) && placed(z) < z->rules->things) {
        *from = HEAP;
        return z->rules->loose ? hit : heap_thing(z, heap_place(z, placed(z)));
    }
    for (int side = LEFT; side <= RIGHT; side++)
        if (z->count[side] && in_rect(pile_area(z, side, PILE_H), x, y)) {
            *from = (Where)side;
            return z->rules->loose ? hit : z->pile[side][z->count[side] - 1];
        }
    return -1;
}

static bool take_thing(Game *g, Z21 *z, MouseCode code, int x, int y)
{
    Where from;
    int thing = thing_at(z, x, y, &from);
    if (thing >= 0 && code == MOUSE_DOWN) {
        z->from = from;
        z->things[thing].hidden = true;
        start_dragging(g, z, thing, false);
    }
    return thing >= 0;
}

/* Take it away from where it was; the others close the gap. */
static void remove_thing(Z21 *z, int thing)
{
    if (z->from == HEAP) {
        int slot = placed(z) + 1;
        if (!z->rules->loose) return;
        for (int i = 0; i < z->rules->things; i++)
            if (i != thing && z->things[i].in_heap) z->things[i].at = heap_place(z, slot++);
        return;
    }
    int *pile = z->pile[z->from], n = 0;
    for (int i = 0; i < z->count[z->from]; i++) {
        if (pile[i] == thing) continue;
        z->things[pile[i]].at = pile_place(z, (int)z->from, n);
        pile[n++] = pile[i];
    }
    z->count[z->from] = n;
}

static void carry_thing(Game *g, Z21 *z, MouseCode code, int x, int y)
{
    int to = -1;
    if (z->from != HEAP && in_rect(heap_area, x, y)) to = HEAP;
    for (int side = LEFT; side <= RIGHT; side++)
        if ((int)z->from != side && z->count[side] < z->rules->things && in_rect(pile_area(z, side, PILE_H), x, y))
            to = side;
    z->over = to >= 0;
    if (code != MOUSE_UP) return;
    Thing *a = &z->things[z->dragged];
    z->dragging = a->hidden = false;
    g->redraw = true;
    if (to < 0) return;
    remove_thing(z, z->dragged);
    if (to == HEAP) {
        a->at = heap_place(z, placed(z));
        a->in_heap = true;
    } else {
        put_on(z, z->dragged, to);
    }
    set_ready(g, z);
    audio_play(&g->audio, "DS12", VOLUME_FULL);
}

static bool asks_for_sign(const Task *task)
{
    return (task->phase == GUESSED && (task->step == CHOOSE_SIGN || task->step == CHOOSE_AGAIN)) ||
           (task->phase == COUNT && task->step == CHOOSE_SIGN);
}

static bool loads(const Task *task)
{
    return (task->phase == GUESSED && task->step == LOAD_A) || (task->phase == COUNT && task->step == LOAD_B);
}

static bool mouse(Game *g, MouseCode code, int x, int y)
{
    Z21 *z = g->screen;
    Task *task = &z->task;
    bool active = false;
    if (code == MOUSE_DOUBLE) code = MOUSE_DOWN;
    task->seconds = 0;
    z->pointer = (SDL_Point){ x, y };
    if (z->dragging) {
        if (z->drags_sign) carry_sign(g, z, code, x, y);
        else carry_thing(g, z, code, x, y);
        return false;
    }
    if ((task->phase == GUESSED || task->phase == COUNT) && !anim_playing(&task->anim)) light_number(g, z, x, y);
    if (asks_for_sign(task)) active = take_sign(g, z, code, x, y);
    else if (loads(task)) active = take_thing(g, z, code, x, y);
    if (z->dragging) return active;
    return task_mouse(g, task, code, x, y) || active;
}

static int command(Game *g, int number)
{
    Z21 *z = g->screen;
    Task *task = &z->task;
    switch (number) {
    case COMMAND_MODE_A:
    case COMMAND_MODE_B:
        task->mode_a = number == COMMAND_MODE_A;
        start_part(g, z);
        break;
    case COMMAND_REPEAT:
        if (loads(task)) task->step = task->mode_a ? READY_A : READY_B;
        break;
    case COMMAND_NEW: new_round(g, z); break;
    case COMMAND_BACK: return g->settings.menu;
    default: break;
    }
    return 0;
}

static void second(Game *g)
{
    Task *task = &((Z21 *)g->screen)->task;
    if (!asks_for_sign(task) || ++task->seconds < REMINDER) return;
    task_play(g, task, "Z22_8N", true); /* in task 21, too */
    task_tell_aside(g, task, "DZ%dL3");
    task->seconds = 0;
}

static void describe(Game *g, char *out, size_t size)
{
    Z21 *z = g->screen;
    task_describe(&z->task, out, size);
    size_t used = SDL_strlen(out);
    SDL_snprintf(out + used, size - used, " left=%d right=%d", sum(z, LEFT), sum(z, RIGHT));
}

const ScreenClass z21_screen = { sizeof(Z21), load, unload, mouse, command, second, draw_scene, draw, describe };
