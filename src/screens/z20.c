/* Task 20: places and things, sometimes more of one, sometimes of the other. docs/tasks/Z20.md. */
#include "screens/screens.h"
#include "screens/task.h"

enum { PLACES = 15, THINGS = 16, CHOICES = 18, OUTCOME = 5, MODE_PICTURES = 0x183, FIGURE_X = 20, FIGURE_Y = -8 };
enum { LEAST_PLACES = 14, LEAST_THINGS = 13 };
/* Steps of the parts; each ends with the last place or thing. */
enum { FIRST = 200, FIRST_DONE = 300, SECOND = 400, SECOND_DONE = 500, THIRD = 600 };

typedef struct {
    Anim empty, full, gift;
    bool is_full;      /* which of the two is shown */
    bool has_gift;     /* not the same: see Again in the specification */
    int thing;         /* what it got */
    bool waiting;
} Place;

typedef struct {
    SDL_Point at;
    bool shown, counted;
} Thing;

typedef struct {
    Task task;
    int things_in_round;
    Sprite panel, thing, empty, full, gifts[THINGS], numbers[CHOICES];
    bool panel_shown;
    Tiles tiles;
    Place places[PLACES];
    Thing things[THINGS];
    int dragged;
    bool dragging, over_place;
    SDL_Point pointer;
} Z20;

/* 0x473fd8 */
static const SDL_Point place_at[PLACES] = {
    { 99, 175 }, { 11, 100 }, { 99, 69 },   { 187, 206 }, { 187, 95 }, { 274, 53 },  { 273, 156 }, { 276, 259 },
    { 359, 77 }, { 358, 175 }, { 363, 276 }, { 473, 87 },  { 448, 312 }, { 547, 287 }, { 463, 207 },
};

static double some_rate(Game *g) { return (double)SPRITE_FPS / (task_scaled(g, 3) + 2); }

static Anim *shown(Place *p) { return p->is_full ? &p->full : &p->empty; }

static int pairs(const Z20 *z) { return SDL_min(z->task.count, z->things_in_round); }

static void choose_numbers(Game *g, Z20 *z)
{
    z->task.count = LEAST_PLACES + task_random(g, 2);
    z->things_in_round = LEAST_THINGS + task_random(g, 4);
}

static void show_things(Z20 *z, int count)
{
    for (int i = 0; i < count; i++) {
        z->things[i].shown = true;
        z->things[i].counted = false;
    }
}

static void empty_places(Z20 *z)
{
    for (int i = 0; i < PLACES; i++) {
        z->places[i].has_gift = z->places[i].is_full = false;
        z->places[i].waiting = true;
    }
}

static void new_round(Game *g, Z20 *z)
{
    z->panel_shown = z->dragging = false;
    z->task.phase = GUESS;
    z->task.step = START;
    z->task.seconds++;
    tiles_reset(&z->tiles);
    for (int i = 0; i < z->task.count; i++) {
        Place *p = &z->places[i];
        p->has_gift = p->waiting = p->is_full = false;
        anim_start(&p->empty, z->empty.count, some_rate(g), true);
        task_random_frame(g, &p->empty);
    }
    for (int i = 0; i < THINGS; i++) {
        SDL_Point *at = &z->things[i].at;
        at->x = 140 + task_scaled(g, 74);
        at->y = 324 + task_scaled(g, 56);
        for (int other = 0; other < i;) {
            if (at->x != z->things[other].at.x || at->y != z->things[other].at.y) {
                other++;
                continue;
            }
            at->x = 116 + task_scaled(g, 74);
            at->y = 324 + task_scaled(g, 56);
            other = 0;
        }
    }
    show_things(z, THINGS);
    task_set_buttons(g, 0, 0, 0, 0, 0, 0);
}

static void start_part(Game *g, Z20 *z)
{
    z->panel_shown = false;
    z->task.phase = z->task.mode_a ? GUESSED : COUNT;
    z->task.step = START;
    tiles_reset(&z->tiles);
    empty_places(z);
    if (!z->task.mode_a)
        for (int i = 0; i < PLACES; i++) z->places[i].empty.step = 0;
    show_things(z, THINGS);
    task_set_buttons(g, 0, 0, 0, 0, 0, 0);
}

static void start_outcome(Game *g, Z20 *z)
{
    z->task.phase = OUTCOME;
    z->task.step = START;
    z->panel_shown = true;
    task_stand_still(&z->task);
    task_set_buttons(g, 0, 0, 0, 0, 0, 0);
    game_post(g, COMMAND_REDRAW);
}

static bool load(Game *g)
{
    Z20 *z = g->screen;
    Sprite *sprites[4 + THINGS + CHOICES] = { &z->panel, &z->thing, &z->empty, &z->full };
    for (int i = 0; i < THINGS; i++) sprites[4 + i] = &z->gifts[i];
    for (int i = 0; i < CHOICES; i++) sprites[4 + THINGS + i] = z->tiles.sprites[i] = &z->numbers[i];
    z->tiles.count = CHOICES;
    z->task.x = FIGURE_X;
    z->task.y = FIGURE_Y;
    choose_numbers(g, z);
    if (!task_load_modes(g, &z->task, MODE_PICTURES, "DLPP1P", "DLPP2P") ||
        !task_load_bundle(g, "ZADANIA/Z20.GFX", sprites, SDL_arraysize(sprites)))
        return false;
    for (int i = 0; i < PLACES; i++) {
        anim_start(&z->places[i].empty, z->empty.count, SPRITE_FPS, true);
        anim_start(&z->places[i].full, z->full.count, SPRITE_FPS, true);
        for (int k = 0; k < 3; k++) game_random(g); /* for frames that do not last */
    }
    new_round(g, z);
    audio_play(&g->audio, "DS21", VOLUME_FULL);
    return true;
}

static void unload(Game *g)
{
    Z20 *z = g->screen;
    task_free(&z->task);
    sprite_free(&z->panel);
    sprite_free(&z->thing);
    sprite_free(&z->empty);
    sprite_free(&z->full);
    for (int i = 0; i < THINGS; i++) sprite_free(&z->gifts[i]);
    for (int i = 0; i < CHOICES; i++) sprite_free(&z->numbers[i]);
}

static void draw_gift(Z20 *z, int i, const SpriteTarget *t)
{
    const Place *p = &z->places[i];
    sprite_draw(&z->gifts[p->thing], p->gift.frame, t, place_at[i].x, place_at[i].y);
}

static void draw_moving(Game *g, Z20 *z, const SpriteTarget *t)
{
    if (z->panel_shown) tiles_draw_moving(g, &z->tiles, t);
    for (int i = 0; i < z->task.count; i++) {
        Place *p = &z->places[i];
        if (!p->has_gift || !anim_playing(&p->gift)) continue;
        draw_gift(z, i, t);
        if (!g->redraw) anim_advance(&p->gift);
    }
    task_draw(g, &z->task, t);
    for (int i = 0; i < z->task.count; i++) {
        Place *p = &z->places[i];
        sprite_draw(p->is_full ? &z->full : &z->empty, shown(p)->frame, t, place_at[i].x, place_at[i].y);
        if (!g->redraw) anim_advance(shown(p));
    }
}

static void draw_scene(Game *g, const SpriteTarget *still)
{
    Z20 *z = g->screen;
    const SpriteTarget here = { still->pixels, still->pixels, still->w, still->h, FAULT_NONE, false };
    if (z->panel_shown) sprite_draw(&z->panel, 0, &here, 0, 0);
    for (int i = 0; i < z->things_in_round; i++) {
        const Thing *b = &z->things[i];
        SpriteTarget mix = here;
        mix.half = b->counted;
        if (b->shown && !(z->dragging && i == z->dragged)) sprite_draw(&z->thing, i, &mix, b->at.x, b->at.y);
    }
    for (int i = 0; i < z->task.count; i++)
        if (z->places[i].has_gift && (z->dragging || !anim_playing(&z->places[i].gift))) draw_gift(z, i, &here);
    if (z->panel_shown) tiles_draw_resting(&z->tiles, &here);
    if (z->dragging) draw_moving(g, z, still);
}

static void step_opening(Game *g, Z20 *z)
{
    Task *task = &z->task;
    if (task->step > FIRST || (task->step > START && !task_done(g, task))) return;
    switch (task->step++) {
    case START: break;
    case START + 1:
        for (int i = 0; i < task->count; i++) anim_set_rate(&z->places[i].empty, some_rate(g));
        task_speak(g, task, "Z20_8K", "");
        break;
    case START + 2:
        task->step = FIRST;
        task_tell(g, task, "DZ%dL1");
        break;
    default:
        task_set_buttons(g, 1, 1, 0, 0, 1, 1);
        task_introduce_modes(g, task);
        break;
    }
}

static void set_gift_rate(Place *p, double rate)
{
    anim_set_rate(shown(p), rate);
    if (p->has_gift) anim_set_rate(&p->gift, rate);
}

static void all_wait(Z20 *z)
{
    for (int i = 0; i < PLACES; i++) z->places[i].waiting = true;
}

static void places_move_and_wait(Game *g, Z20 *z)
{
    for (int i = 0; i < PLACES; i++) set_gift_rate(&z->places[i], z->places[i].has_gift ? SPRITE_FPS : some_rate(g));
    all_wait(z);
}

static void say_count(Game *g, Task *task, int number)
{
    char sound[16];
    SDL_snprintf(sound, sizeof sound, "DEND%d", number);
    task_say(g, task, "Z20_8M", sound);
}

static void fill_place(Z20 *z, int i, int thing, double rate)
{
    Place *p = &z->places[i];
    p->thing = thing;
    p->is_full = p->has_gift = true;
    anim_start(&p->full, z->full.count, rate, true);
    anim_start(&p->gift, z->gifts[thing].count, rate, true);
    z->things[thing].shown = false;
}

/* First button: count the places; then each gets a thing, and the things are counted. */
static void step_counting(Game *g, Z20 *z)
{
    Task *task = &z->task;
    if ((task->step > START + 1 && task->step < SECOND_DONE) || task->step > SECOND_DONE + 2 || !task_done(g, task))
        return;
    switch (task->step++) {
    case START: task_tell_aside(g, task, "DZ%dL10"); break;
    case START + 1:
        z->panel_shown = true; /* to be seen from the next full redraw on */
        task->step = SECOND;
        task_set_buttons(g, 0, 1, 1, 0, 1, 1);
        break;
    case SECOND_DONE: say_count(g, task, task->count); break;
    case SECOND_DONE + 1: task_tell_aside(g, task, "DZ%dL5"); break;
    default:
        task->step = THIRD;
        for (int i = 0; i < pairs(z); i++) {
            fill_place(z, i, i, 0);
            z->places[i].waiting = true;
            z->things[i].counted = true;
        }
        z->panel_shown = true;
        tiles_reset(&z->tiles);
        game_post(g, COMMAND_REDRAW);
        task_set_buttons(g, 0, 1, 1, 0, 1, 1);
        break;
    }
}

/* Second button: give each place a thing as long as there are any of both. Then count the places, then the things. */
static void step_giving(Game *g, Z20 *z)
{
    Task *task = &z->task;
    if ((task->step > START + 1 && task->step < FIRST_DONE) ||
        (task->step > FIRST_DONE + 3 && task->step < SECOND_DONE) || task->step > SECOND_DONE + 2 ||
        !task_done(g, task))
        return;
    switch (task->step++) {
    case START: task_tell_aside(g, task, "DZ%dL2"); break;
    case START + 1:
        task->step = FIRST;
        task_set_buttons(g, 0, 0, 1, 0, 1, 1);
        break;
    case FIRST_DONE:
    case FIRST_DONE + 1: break;
    case FIRST_DONE + 2: task_tell_aside(g, task, "DZ%dL4"); break;
    case FIRST_DONE + 3:
        z->panel_shown = true;
        places_move_and_wait(g, z);
        game_post(g, COMMAND_REDRAW);
        task->step = SECOND;
        task_set_buttons(g, 0, 0, 1, 0, 1, 1);
        break;
    case SECOND_DONE: say_count(g, task, task->count); break;
    case SECOND_DONE + 1:
        z->panel_shown = true;
        tiles_reset(&z->tiles);
        task_tell_aside(g, task, "DZ%dL5");
        break;
    default:
        task->step = THIRD;
        for (int i = 0; i < PLACES; i++) set_gift_rate(&z->places[i], 0);
        all_wait(z);
        task_set_buttons(g, 0, 0, 1, 0, 1, 1);
        game_post(g, COMMAND_REDRAW); /* what stands still belongs to the scene */
        break;
    }
}

static void step_outcome(Game *g, Z20 *z)
{
    Task *task = &z->task;
    if (!task_done(g, task)) return;
    switch (task->step++) {
    case START: say_count(g, task, z->things_in_round); break;
    case START + 1: task_say(g, task, "Z20_8D", "DS3"); break;
    case START + 2: task_say(g, task, "DZ20L6", "DZ20L6"); break;
    case START + 3: {
        const char *name = z->things_in_round < task->count ? "DL20L7" :
                           z->things_in_round > task->count ? "DL20L9" : "DL20L8";
        task_say(g, task, name, name);
        break;
    }
    case START + 4: task_say(g, task, "Z20DLS10", "DLS10"); break;
    default: task_finish(g, task); break;
    }
}

static void draw(Game *g, const SpriteTarget *t)
{
    Z20 *z = g->screen;
    if (z->dragging) {
        if (!g->redraw) task_draw_carried(t, &z->thing, z->dragged, z->pointer, z->over_place);
        return;
    }
    draw_moving(g, z, t);
    switch (z->task.phase) {
    case GUESS: step_opening(g, z); break;
    case GUESSED: step_counting(g, z); break;
    case COUNT: step_giving(g, z); break;
    case OUTCOME: step_outcome(g, z); break;
    default: break;
    }
}

static bool hit_place(Z20 *z, int i, int x, int y)
{
    Place *p = &z->places[i];
    return sprite_hit(p->is_full ? &z->full : &z->empty, shown(p)->frame, place_at[i].x, place_at[i].y, x, y);
}

static bool hit_thing(Z20 *z, int i, int x, int y)
{
    const Thing *b = &z->things[i];
    return b->shown && sprite_hit(&z->thing, i, b->at.x, b->at.y, x, y);
}

/* One more: its tile turns, the last one without end. */
static void count_one(Game *g, Z20 *z, int number, bool last, const char *sound)
{
    task_set_buttons(g, KEEP, KEEP, KEEP, 1, KEEP, KEEP);
    tiles_go(&z->tiles, number, last);
    audio_play(&g->audio, sound, VOLUME_FULL);
    z->task.step++;
}

static bool press_place(Game *g, Z20 *z, MouseCode code, int x, int y)
{
    Task *task = &z->task;
    int hit = 0, number = task->step - SECOND;
    while (hit < task->count && !hit_place(z, hit, x, y)) hit++;
    if (hit == task->count || code != MOUSE_DOWN) return hit < task->count;
    if (!z->places[hit].waiting) {
        audio_play(&g->audio, "DS2", VOLUME_FULL);
        return true;
    }
    z->places[hit].waiting = false;
    set_gift_rate(&z->places[hit], 0);
    bool last = number == task->count - 1;
    count_one(g, z, number, last, "DS21");
    if (last) task->step = SECOND_DONE;
    g->redraw = true;
    return true;
}

/* A thing counts whether a place has it or not. */
static bool press_thing(Game *g, Z20 *z, MouseCode code, int x, int y)
{
    Task *task = &z->task;
    int place = 0, thing = 0, number = task->step - THIRD;
    while (place < task->count) {
        const Place *p = &z->places[place];
        if (p->waiting && p->has_gift &&
            sprite_hit(&z->gifts[p->thing], p->gift.frame, place_at[place].x, place_at[place].y, x, y))
            break;
        place++;
    }
    if (place == task->count)
        while (thing < z->things_in_round && (z->things[thing].counted || !hit_thing(z, thing, x, y))) thing++;
    if (thing == z->things_in_round || code != MOUSE_DOWN) return thing < z->things_in_round;
    if (place < task->count) {
        z->places[place].waiting = false;
        set_gift_rate(&z->places[place], SPRITE_FPS);
    } else {
        z->things[thing].counted = true;
    }
    bool last = number == z->things_in_round - 1;
    count_one(g, z, number, last, "DS23");
    g->redraw = true;
    if (last) start_outcome(g, z);
    return true;
}

static bool take(Game *g, Z20 *z, MouseCode code, int x, int y)
{
    for (int i = z->things_in_round - 1; i >= 0; i--) {
        if (!hit_thing(z, i, x, y)) continue;
        if (code == MOUSE_DOWN) {
            z->dragged = i;
            z->dragging = true;
            z->over_place = false;
            g->redraw = true;
            for (int k = 0; k < PLACES; k++)
                if (z->places[k].has_gift) set_gift_rate(&z->places[k], 0);
        }
        return true;
    }
    return false;
}

static void carry(Game *g, Z20 *z, MouseCode code, int x, int y)
{
    Task *task = &z->task;
    int hit = task->count - 1;
    while (hit >= 0 && !hit_place(z, hit, x, y)) hit--;
    z->over_place = hit >= 0 && !z->places[hit].has_gift;
    if (code != MOUSE_UP) return;
    z->dragging = false;
    g->redraw = true;
    for (int i = 0; i < PLACES; i++)
        if (z->places[i].has_gift) set_gift_rate(&z->places[i], SPRITE_FPS);
    if (!z->over_place) {
        audio_play(&g->audio, "DS2", VOLUME_FULL);
        return;
    }
    task_set_buttons(g, KEEP, KEEP, KEEP, 1, KEEP, KEEP);
    fill_place(z, hit, z->dragged, SPRITE_FPS);
    z->places[hit].waiting = false;
    audio_play(&g->audio, "DS22", VOLUME_FULL);
    if (++task->step == FIRST + pairs(z)) {
        task_set_buttons(g, 0, 0, 1, 0, 1, 1);
        task->step = FIRST_DONE;
    }
}

static int part_of(const Task *task)
{
    if (task->phase != GUESSED && task->phase != COUNT) return 0;
    if (task->phase == COUNT && task->step >= FIRST && task->step < FIRST_DONE) return FIRST;
    if (task->step >= SECOND && task->step < SECOND_DONE) return SECOND;
    return task->step >= THIRD ? THIRD : 0;
}

static bool mouse(Game *g, MouseCode code, int x, int y)
{
    Z20 *z = g->screen;
    Task *task = &z->task;
    bool active = false;
    if (code == MOUSE_DOUBLE) code = MOUSE_DOWN;
    task->seconds = 0;
    z->pointer = (SDL_Point){ x, y };
    if (z->dragging) {
        carry(g, z, code, x, y);
        return false;
    }
    switch (part_of(task)) {
    case FIRST: active = take(g, z, code, x, y); break;
    case SECOND: active = press_place(g, z, code, x, y); break;
    case THIRD: active = press_thing(g, z, code, x, y); break;
    default: break;
    }
    if (z->dragging) return active;
    return task_mouse(g, task, code, x, y) || active;
}

static void again(Game *g, Z20 *z)
{
    Task *task = &z->task;
    int part = part_of(task);
    g->redraw = true;
    switch (part) {
    case FIRST:
        empty_places(z);
        for (int i = 0; i < PLACES; i++) z->places[i].empty.step = 0;
        show_things(z, THINGS);
        break;
    case SECOND: places_move_and_wait(g, z); break;
    case THIRD:
        all_wait(z);
        if (task->phase == GUESSED) {
            for (int i = 0; i < PLACES; i++) z->places[i].has_gift = false;
            show_things(z, z->things_in_round);
        } else {
            for (int i = 0; i < PLACES; i++)
                if (z->places[i].has_gift) set_gift_rate(&z->places[i], 0);
            for (int i = 0; i < THINGS; i++) z->things[i].counted = false;
        }
        break;
    default: return;
    }
    task->step = part;
    task_set_buttons(g, KEEP, KEEP, KEEP, 0, KEEP, KEEP);
}

static void repeat(Game *g, Z20 *z)
{
    Task *task = &z->task;
    if (task->phase == GUESS) task_tell_aside(g, task, "DZ%dL1");
    switch (part_of(task)) {
    case FIRST: task_tell_aside(g, task, "DZ%dL2"); break;
    case SECOND: task_tell_aside(g, task, task->phase == GUESSED ? "DZ%dL10" : "DZ%dL4"); break;
    case THIRD: task_tell_aside(g, task, "DZ%dL5"); break;
    default: break;
    }
}

static int command(Game *g, int number)
{
    Z20 *z = g->screen;
    switch (number) {
    case COMMAND_MODE_A:
    case COMMAND_MODE_B:
        z->task.mode_a = number == COMMAND_MODE_A;
        start_part(g, z);
        break;
    case COMMAND_REPEAT: repeat(g, z); break;
    case COMMAND_AGAIN: again(g, z); break;
    case COMMAND_NEW:
        choose_numbers(g, z);
        new_round(g, z);
        break;
    case COMMAND_BACK: return g->settings.menu;
    default: break;
    }
    return 0;
}

static void second(Game *g)
{
    Task *task = &((Z20 *)g->screen)->task;
    if (task->phase == PHASE_FINISHED) {
        task_second(g, task);
        return;
    }
    bool giving = task->step > FIRST && task->step < FIRST_DONE;
    if (task->phase != COUNT || !(giving || (task->step > SECOND && task->step < SECOND_DONE))) return;
    if (++task->seconds < 30) return;
    task_play(g, task, "Z20_8N", true);
    if (giving) task_tell_aside(g, task, "DZ%dL3");
    else task_speak(g, task, "Z20DLS1", "Z20DLS1");
    task->seconds = 0;
}

static void describe(Game *g, char *out, size_t size)
{
    Z20 *z = g->screen;
    task_describe(&z->task, out, size);
    size_t used = SDL_strlen(out);
    SDL_snprintf(out + used, size - used, " things=%d", z->things_in_round);
}

const ScreenClass z20_screen = { sizeof(Z20), load, unload, mouse, command, second, draw_scene, draw, describe };
