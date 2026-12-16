/* Task 19: eleven places and ten things, which is one less. docs/tasks/Z19.md. */
#include "screens/screens.h"
#include "screens/task.h"

enum { PLACES = 11, THINGS = 10, CHOICES = 14, OUTCOME = 5, MODE_PICTURES = 0x177, FIGURE_Y = -40 };
enum { APPEAR = 1000, APPEAR_EVERY = 32 };
/* Steps of the parts; each ends with the last place or thing. */
enum { FIRST = 200, FIRST_DONE = 300, SECOND = 400, SECOND_DONE = 500, THIRD = 600 };
enum { MISSING = 200, FLY = 300, FLOWN = 205 /* of the outcome of mode A */ };
enum { PLACE_STEP = 58, PLACE_Y = 324, ROW_X = 260, ROW_STEP = 24, ROW_Y = 120 };
enum { EMPTY_COUNTED = 3, FULL_COUNTED = 6 /* pictures of a place */ };

typedef enum { STATE_EMPTY, STATE_FULL, STATE_PRESSED } PlaceState;

typedef struct {
    Anim empty, full;
    bool is_full;      /* which of the two is shown */
    int gift_frame;
    SDL_Point gift;    /* where the thing it got is */
    bool waiting;
    PlaceState state;
} Place;

typedef struct {
    Task task;
    Sprite panel, gap, carried, gift, empty, full, thing_pictures[THINGS], numbers[CHOICES];
    bool panel_shown, gap_shown;
    Tiles tiles;
    Place places[PLACES];
    bool thing_shown[THINGS];
    int dragged;
    bool dragging, over_place;
    SDL_Point pointer;
} Z19;

static SDL_Point place_at(int i) { return (SDL_Point){ PLACE_STEP * i, PLACE_Y }; }

static double some_rate(Game *g) { return (double)SPRITE_FPS / (task_scaled(g, 3) + 2); }

static Anim *shown(Place *p) { return p->is_full ? &p->full : &p->empty; }

static void show_things(Z19 *z, bool show)
{
    for (int i = 0; i < THINGS; i++) z->thing_shown[i] = show;
}

static void empty_places(Z19 *z)
{
    for (int i = 0; i < PLACES; i++) {
        z->places[i].state = STATE_EMPTY;
        z->places[i].is_full = false;
        z->places[i].waiting = true;
    }
}

static void all_wait(Z19 *z)
{
    for (int i = 0; i < PLACES; i++) z->places[i].waiting = true;
}

static void fill_place(Z19 *z, int i, int gift_frame)
{
    Place *p = &z->places[i];
    p->gift = place_at(i);
    p->gift_frame = gift_frame;
    p->is_full = true;
    p->waiting = false;
    p->state = STATE_FULL;
}

static void new_round(Game *g, Z19 *z)
{
    z->panel_shown = z->dragging = false;
    z->task.phase = GUESS;
    z->task.step = START;
    z->task.seconds++;
    tiles_reset(&z->tiles);
    empty_places(z);
    for (int i = 0; i < PLACES; i++) {
        Place *p = &z->places[i];
        p->waiting = false;
        anim_start(&p->empty, z->empty.count, some_rate(g), true);
        task_random_frame(g, &p->empty);
    }
    show_things(z, false);
    task_set_buttons(g, 0, 0, 0, 0, 0, 0);
}

static void start_part(Game *g, Z19 *z)
{
    z->panel_shown = false;
    z->task.phase = z->task.mode_a ? GUESSED : COUNT;
    z->task.step = START;
    tiles_reset(&z->tiles);
    empty_places(z);
    show_things(z, true);
    if (!z->task.mode_a) {
        z->gap_shown = false;
        for (int i = 0; i < PLACES; i++) z->places[i].empty.step = 0;
    }
    task_set_buttons(g, 0, 0, 0, 0, 0, 0);
}

static void start_outcome(Game *g, Z19 *z)
{
    Task *task = &z->task;
    task->phase = OUTCOME;
    task->step = task->mode_a ? MISSING : START;
    z->panel_shown = true;
    for (int i = 0; i < PLACES; i++) {
        Place *p = &z->places[i];
        if (task->mode_a && i == PLACES - 1) {
            p->state = STATE_PRESSED;
            continue;
        }
        p->state = STATE_FULL;
        p->waiting = false;
        if (!task->mode_a) {
            p->is_full = true;
            anim_stop_at(&p->full, 0);
        }
    }
    task_stand_still(task);
    task_set_buttons(g, 0, 0, 0, 0, 0, 0);
    game_post(g, COMMAND_REDRAW);
}

static bool load(Game *g)
{
    Z19 *z = g->screen;
    Sprite *sprites[6 + THINGS + CHOICES] = { &z->panel, &z->gap, &z->carried, &z->gift, &z->empty, &z->full };
    for (int i = 0; i < THINGS; i++) sprites[6 + i] = &z->thing_pictures[i];
    for (int i = 0; i < CHOICES; i++) sprites[6 + THINGS + i] = z->tiles.sprites[i] = &z->numbers[i];
    z->tiles.count = CHOICES;
    z->task.count = THINGS;
    z->task.y = FIGURE_Y;
    if (!task_load_modes(g, &z->task, MODE_PICTURES, "DLPP1K", "DLPP2K") ||
        !task_load_bundle(g, "ZADANIA/Z19.GFX", sprites, SDL_arraysize(sprites)))
        return false;
    for (int i = 0; i < PLACES; i++) {
        anim_start(&z->places[i].full, z->full.count, 0, false);
        z->places[i].gift_frame = task_random(g, 2);
    }
    new_round(g, z);
    audio_play(&g->audio, "DS4", VOLUME_FULL);
    return true;
}

static void unload(Game *g)
{
    Z19 *z = g->screen;
    Sprite *const sprites[] = { &z->panel, &z->gap, &z->carried, &z->gift, &z->empty, &z->full };
    task_free(&z->task);
    for (size_t i = 0; i < SDL_arraysize(sprites); i++) sprite_free(sprites[i]);
    for (int i = 0; i < THINGS; i++) sprite_free(&z->thing_pictures[i]);
    for (int i = 0; i < CHOICES; i++) sprite_free(&z->numbers[i]);
}

static void draw_moving(Game *g, Z19 *z, const SpriteTarget *t)
{
    if (z->panel_shown) tiles_draw_moving(g, &z->tiles, t);
    task_draw(g, &z->task, t);
    for (int i = 0; i < PLACES; i++) {
        Place *p = &z->places[i];
        SDL_Point at = place_at(i);
        sprite_draw(p->is_full ? &z->full : &z->empty, shown(p)->frame, t, at.x, at.y);
        if (!g->redraw) anim_advance(shown(p));
    }
}

static void draw_scene(Game *g, const SpriteTarget *still)
{
    Z19 *z = g->screen;
    const SpriteTarget here = { still->pixels, still->pixels, still->w, still->h, FAULT_NONE, false };
    if (z->panel_shown) sprite_draw(&z->panel, 0, &here, 0, 0);
    if (z->gap_shown) sprite_draw(&z->gap, 0, &here, 0, 0);
    for (int i = 0; i < THINGS; i++)
        if (z->thing_shown[i] && !(z->dragging && i == z->dragged))
            sprite_draw(&z->thing_pictures[i], 0, &here, 0, 0);
    for (int i = 0; i < PLACES; i++) {
        const Place *p = &z->places[i];
        if (p->state == STATE_FULL) sprite_draw(&z->gift, p->gift_frame, &here, p->gift.x, p->gift.y);
    }
    if (z->panel_shown) tiles_draw_resting(&z->tiles, &here);
    if (z->dragging) draw_moving(g, z, still);
}

static void let_play(Game *g, Task *task, int step)
{
    task->step = step;
    task_set_buttons(g, 0, 0, 1, 0, 1, 1);
}

/* The things come one after the other while the story is told. */
static void step_appearing(Game *g, Z19 *z)
{
    int step = z->task.step - APPEAR;
    if (step % APPEAR_EVERY == 0) {
        if (step / APPEAR_EVERY == THINGS) {
            z->task.step = FIRST;
            return;
        }
        z->thing_shown[step / APPEAR_EVERY] = true;
        game_post(g, COMMAND_REDRAW);
    }
    z->task.step++;
}

static void step_opening(Game *g, Z19 *z)
{
    Task *task = &z->task;
    if (task->step >= APPEAR) {
        step_appearing(g, z);
        return;
    }
    if (task->step > FIRST || (task->step > START && !task_done(g, task))) return;
    switch (task->step++) {
    case START: break;
    case START + 1:
        for (int i = 0; i < PLACES; i++) anim_set_rate(&z->places[i].empty, some_rate(g));
        task_speak(g, task, "Z19_8K", "");
        break;
    case START + 2:
        task->step = APPEAR;
        task_tell(g, task, "DZ%dL1");
        break;
    default:
        task_set_buttons(g, 1, 1, 0, 0, 1, 1);
        task_introduce_modes(g, task);
        break;
    }
}

static void play_with_panel(Game *g, Z19 *z, int step)
{
    z->panel_shown = true;
    let_play(g, &z->task, step);
    game_post(g, COMMAND_REDRAW);
}

/* First button: press all places, then all things. */
static void step_counting(Game *g, Z19 *z)
{
    Task *task = &z->task;
    if ((task->step > START + 2 && task->step < FIRST_DONE) || task->step > FIRST_DONE + 2 || !task_done(g, task))
        return;
    switch (task->step++) {
    case START: task_tell_aside(g, task, "DZ%dL8"); break;
    case START + 1: task_speak(g, task, "Z19_8G", ""); break;
    case START + 2: play_with_panel(g, z, FIRST); break;
    case FIRST_DONE:
        task_set_buttons(g, 0, 0, 0, 0, 0, 0);
        task_speak(g, task, "Z19_8M", "DLICZ11");
        break;
    case FIRST_DONE + 1:
        tiles_reset(&z->tiles);
        z->panel_shown = false;
        task_tell_aside(g, task, "DZ%dL6");
        break;
    default: play_with_panel(g, z, SECOND); break;
    }
}

static void fill_last(Game *g, Z19 *z)
{
    for (int i = 0; i < PLACES; i++) {
        if (z->places[i].state == STATE_FULL) continue;
        fill_place(z, i, 0);
        anim_start(&z->places[i].full, z->full.count, SPRITE_FPS, false);
        anim_go_to(&z->places[i].full, 1);
        break;
    }
    audio_play(&g->audio, "DS18", VOLUME_FULL);
}

/* Second button: give each place a thing; one is missing, and comes. Then count the places, then the things. */
static void step_giving(Game *g, Z19 *z)
{
    Task *task = &z->task;
    if ((task->step > START + 1 && task->step < FIRST_DONE) ||
        (task->step > FIRST_DONE + 5 && task->step < SECOND_DONE) || task->step > SECOND_DONE + 2 ||
        !task_done(g, task))
        return;
    switch (task->step++) {
    case START: task_tell_aside(g, task, "DZ%dL2"); break;
    case START + 1: let_play(g, task, FIRST); break;
    case FIRST_DONE: break;
    case FIRST_DONE + 1: task_speak(g, task, "Z19_8K", ""); break;
    case FIRST_DONE + 2: task_tell_aside(g, task, "DZ%dL4"); break;
    case FIRST_DONE + 3:
        task_play(g, task, "Z19_21", true);
        z->gap_shown = true;
        break;
    case FIRST_DONE + 4:
        z->gap_shown = false;
        fill_last(g, z);
        game_post(g, COMMAND_REDRAW);
        task_tell_aside(g, task, "DZ%dL5");
        break;
    case FIRST_DONE + 5:
        all_wait(z);
        play_with_panel(g, z, SECOND);
        break;
    case SECOND_DONE: task_speak(g, task, "Z19_8M", "DLICZ11"); break;
    case SECOND_DONE + 1:
        z->panel_shown = true;
        tiles_reset(&z->tiles);
        task_tell_aside(g, task, "DZ%dL6");
        break;
    default:
        all_wait(z);
        let_play(g, task, THIRD);
        break;
    }
}

/* The things go from their row to the places, one after the other. */
static void fly(Game *g, Z19 *z)
{
    Task *task = &z->task;
    int step = task->step - FLY, i = step >> 2;
    if (step % 3) {
        fill_place(z, i, (z->places[i].gift_frame & 1) + 2);
        anim_stop_at(&z->places[i].full, 0);
        game_post(g, COMMAND_REDRAW);
        if (i == PLACES - 1) {
            task->step = FLOWN;
            return;
        }
    }
    task->step++;
}

static void praise(Game *g, Task *task)
{
    task_play(g, task, "Z19_8D", true);
    audio_play(&g->audio, "DS3", VOLUME_FULL);
}

static void step_outcome(Game *g, Z19 *z)
{
    Task *task = &z->task;
    if (task->step < FLY) {
        if (!task_done(g, task)) return;
        switch (task->step++) {
        case START: task_say(g, task, "Z19_8M", "DEND11"); break;
        case START + 1: task_play(g, task, "Z19_8A", true); break;
        case START + 2: task_tell(g, task, "DZ%dL7"); break;
        case START + 3: praise(g, task); break;
        case START + 4:
            task_finish(g, task);
            task_say(g, task, "Z19DLS9", "DLS9");
            break;
        case MISSING: break;
        case MISSING + 1: task_play(g, task, "Z19_8E", true); break;
        case MISSING + 2: task_tell(g, task, "DZ%dL9"); break;
        case MISSING + 3:
            task_play(g, task, "Z19_21", true);
            z->gap_shown = true;
            break;
        case MISSING + 4: {
            Place *last = &z->places[PLACES - 1];
            z->gap_shown = false;
            last->gift = (SDL_Point){ ROW_X + ROW_STEP * THINGS, ROW_Y };
            last->state = STATE_FULL;
            audio_play(&g->audio, "DS20", VOLUME_FULL);
            task->step = FLY;
            break;
        }
        case FLOWN:
            tiles_go(&z->tiles, PLACES - 1, true);
            task_tell(g, task, "DZ%dL10");
            break;
        case FLOWN + 1: praise(g, task); break;
        default: task_finish(g, task); break;
        }
    }
    if (task->phase == OUTCOME && task->step >= FLY) fly(g, z);
}

static void draw(Game *g, const SpriteTarget *t)
{
    Z19 *z = g->screen;
    if (z->dragging) {
        if (!g->redraw) task_draw_carried(t, &z->carried, 0, z->pointer, z->over_place);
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

static bool hit_place(Z19 *z, int i, int x, int y)
{
    Place *p = &z->places[i];
    SDL_Point at = place_at(i);
    return sprite_hit(p->is_full ? &z->full : &z->empty, shown(p)->frame, at.x, at.y, x, y);
}

static int waiting_place(Z19 *z, int x, int y)
{
    for (int i = 0; i < PLACES; i++)
        if (z->places[i].waiting && hit_place(z, i, x, y)) return i;
    return -1;
}

static int waiting_gift(Z19 *z, int x, int y)
{
    for (int i = 0; i < PLACES; i++) {
        const Place *p = &z->places[i];
        if (p->waiting && sprite_hit(&z->gift, p->gift_frame, p->gift.x, p->gift.y, x, y)) return i;
    }
    return -1;
}

static int thing_hit(Z19 *z, int x, int y)
{
    for (int i = 0; i < THINGS; i++)
        if (z->thing_shown[i] && sprite_hit(&z->thing_pictures[i], 0, 0, 0, x, y)) return i;
    return -1;
}

/* One more: its tile turns, the last one without end. */
static void count_one(Game *g, Z19 *z, int number, bool last, const char *sound)
{
    task_set_buttons(g, KEEP, KEEP, KEEP, 1, KEEP, KEEP);
    tiles_go(&z->tiles, number, last);
    audio_play(&g->audio, sound, VOLUME_FULL);
    g->redraw = true;
    z->task.step++;
}

static bool press(Game *g, Z19 *z, MouseCode code, int x, int y, int part)
{
    Task *task = &z->task;
    int number = task->step - part;
    bool things = task->mode_a && part == SECOND, gifts = part == THIRD;
    int hit = things ? thing_hit(z, x, y) : gifts ? waiting_gift(z, x, y) : waiting_place(z, x, y);
    if (hit < 0 || code != MOUSE_DOWN) return hit >= 0;
    if (things) {
        count_one(g, z, number, false, "DS20");
        z->thing_shown[hit] = false;
        fill_place(z, number, 0);
        z->places[number].gift = (SDL_Point){ ROW_X + ROW_STEP * number, ROW_Y };
        anim_stop_at(&z->places[number].full, z->full.count - 1);
        if (number == THINGS - 1) start_outcome(g, z);
        return true;
    }
    Place *p = &z->places[hit];
    bool last = number == PLACES - 1;
    p->waiting = false;
    count_one(g, z, number, last && part != SECOND, gifts ? "DS20" : "DS18");
    if (gifts) {
        p->gift_frame = (p->gift_frame & 1) + 2;
        anim_go_to(&p->full, 0);
        if (last) start_outcome(g, z);
    } else if (task->mode_a) {
        anim_stop_at(&p->empty, EMPTY_COUNTED);
        p->state = STATE_PRESSED;
        if (last) task->step = FIRST_DONE;
    } else {
        anim_go_to(&p->full, FULL_COUNTED);
        if (last) task->step = SECOND_DONE;
    }
    return true;
}

static bool take(Game *g, Z19 *z, MouseCode code, int x, int y)
{
    for (int i = THINGS - 1; i >= 0; i--) {
        if (!z->thing_shown[i] || !sprite_hit(&z->thing_pictures[i], 0, 0, 0, x, y)) continue;
        if (code == MOUSE_DOWN) {
            z->dragged = i;
            z->dragging = true;
            z->over_place = false;
            g->redraw = true;
        }
        return true;
    }
    return false;
}

static void carry(Game *g, Z19 *z, MouseCode code, int x, int y)
{
    Task *task = &z->task;
    int hit = PLACES - 1;
    while (hit >= 0 && (z->places[hit].state != STATE_EMPTY || !hit_place(z, hit, x, y))) hit--;
    z->over_place = hit >= 0;
    if (code != MOUSE_UP) return;
    z->dragging = false;
    g->redraw = true;
    if (hit < 0) {
        audio_play(&g->audio, "DS2", VOLUME_FULL);
        return;
    }
    task_set_buttons(g, KEEP, KEEP, KEEP, 1, KEEP, KEEP);
    z->thing_shown[z->dragged] = false;
    anim_start(&z->places[hit].full, z->full.count, SPRITE_FPS, false);
    anim_go_to(&z->places[hit].full, 1);
    fill_place(z, hit, task_random(g, 2));
    audio_play(&g->audio, "DS18", VOLUME_FULL);
    if (++task->step == FIRST + THINGS) let_play(g, task, FIRST_DONE);
}

static int part_of(const Task *task)
{
    if (task->phase != GUESSED && task->phase != COUNT) return 0;
    if (task->step >= FIRST && task->step < FIRST_DONE) return FIRST;
    if (task->step >= SECOND && task->step < SECOND_DONE) return SECOND;
    return task->phase == COUNT && task->step >= THIRD ? THIRD : 0;
}

static bool mouse(Game *g, MouseCode code, int x, int y)
{
    Z19 *z = g->screen;
    Task *task = &z->task;
    bool active = false;
    if (code == MOUSE_DOUBLE) code = MOUSE_DOWN;
    task->seconds = 0;
    z->pointer = (SDL_Point){ x, y };
    if (z->dragging) {
        carry(g, z, code, x, y);
        return false;
    }
    int part = part_of(task);
    if (part == FIRST && task->phase == COUNT) active = take(g, z, code, x, y);
    else if (part) active = press(g, z, code, x, y, part);
    if (z->dragging) return active;
    return task_mouse(g, task, code, x, y) || active;
}

static void again(Game *g, Z19 *z)
{
    Task *task = &z->task;
    int part = part_of(task);
    g->redraw = true;
    if (!part) return;
    if (part == FIRST || task->phase == GUESSED) {
        empty_places(z);
        for (int i = 0; i < PLACES; i++) {
            Anim *a = &z->places[i].empty;
            if (task->phase == COUNT) a->step = 0;
            else if (part == FIRST) anim_set_rate(a, some_rate(g));
            else anim_stop_at(a, EMPTY_COUNTED);
        }
        if (task->phase == COUNT || part == SECOND) show_things(z, true);
    } else {
        all_wait(z);
        for (int i = 0; i < PLACES; i++) {
            Place *p = &z->places[i];
            anim_go_to(shown(p), part == SECOND ? 0 : FULL_COUNTED);
            if (part == THIRD) p->gift_frame &= 1;
        }
    }
    task->step = part;
    task_set_buttons(g, KEEP, KEEP, KEEP, 0, KEEP, KEEP);
}

static int command(Game *g, int number)
{
    Z19 *z = g->screen;
    Task *task = &z->task;
    switch (number) {
    case COMMAND_MODE_A:
    case COMMAND_MODE_B:
        task->mode_a = number == COMMAND_MODE_A;
        start_part(g, z);
        break;
    case COMMAND_REPEAT:
        if (task->phase == GUESS) task_tell_aside(g, task, "DZ%dL1");
        else if (task->phase != GUESSED && task->phase != COUNT) break;
        else if (!task->mode_a) task_tell_aside(g, task, "DZ%dL3");
        else task_tell_aside(g, task, task->step <= FIRST ? "DZ%dL7" : "DZ%dL5");
        break;
    case COMMAND_AGAIN: again(g, z); break;
    case COMMAND_NEW: new_round(g, z); break;
    case COMMAND_BACK: return g->settings.menu;
    default: break;
    }
    return 0;
}

static void second(Game *g)
{
    Task *task = &((Z19 *)g->screen)->task;
    if (task->phase == PHASE_FINISHED) task_second(g, task);
}

static void describe(Game *g, char *out, size_t size) { task_describe(&((Z19 *)g->screen)->task, out, size); }

const ScreenClass z19_screen = { sizeof(Z19), load, unload, mouse, command, second, draw_scene, draw, describe };
