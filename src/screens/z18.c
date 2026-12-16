/* Task 18: twelve animals and thirteen things, which is one more. docs/tasks/Z18.md. */
#include "screens/screens.h"
#include "screens/task.h"

enum { ANIMALS = 12, THINGS = 13, OUTCOME = 5, MODE_PICTURES = 0x180 };
enum { APPEAR = 1000, APPEAR_EVERY = 32 };
/* Steps of the parts; each ends with the last animal or thing. */
enum { FIRST = 200, FIRST_DONE = 300, SECOND = 400, SECOND_DONE = 500, THIRD = 600 };
enum { FRAME_COUNTED = 0, FRAME_HAS = 2, FRAME_GOT = 3 /* pictures of an animal that stands still */ };

typedef struct {
    Anim anim;
    bool waiting, fixed;
} Animal;

typedef struct {
    Task task;
    Sprite panel, carried, finale, thing_pictures[THINGS], animal_pictures[ANIMALS], numbers[ANIMALS];
    Anim finale_anim;
    bool panel_shown;
    Animal animals[ANIMALS];
    bool number_shown[ANIMALS], thing_shown[THINGS];
    bool last_waits; /* the thing that is left over, in the third part */
    int dragged;
    bool dragging, over_animal;
    SDL_Point pointer;
} Z18;

static double some_rate(Game *g) { return (task_scaled(g, 4) + 1) * 0.5; }

static void hide_numbers(Z18 *z) { SDL_zeroa(z->number_shown); }

static void show_things(Z18 *z, bool shown)
{
    for (int i = 0; i < THINGS; i++) z->thing_shown[i] = shown;
}

static void animals_move(Game *g, Z18 *z, bool waiting, bool frame_first)
{
    for (int i = 0; i < ANIMALS; i++) {
        Animal *a = &z->animals[i];
        *a = (Animal){ .waiting = waiting };
        if (frame_first) {
            int frame = task_scaled(g, 2);
            anim_start(&a->anim, 2, some_rate(g), true);
            anim_go_to(&a->anim, frame);
        } else {
            anim_start(&a->anim, 2, some_rate(g), true);
            anim_go_to(&a->anim, task_scaled(g, 2));
        }
    }
}

static void new_round(Game *g, Z18 *z)
{
    z->panel_shown = z->dragging = false;
    z->task.phase = GUESS;
    z->task.step = START;
    z->task.seconds++;
    hide_numbers(z);
    animals_move(g, z, false, false);
    show_things(z, false);
    task_set_buttons(g, 0, 0, 0, 0, 0, 0);
}

static void start_part(Game *g, Z18 *z, int phase)
{
    z->panel_shown = false;
    z->task.phase = phase;
    z->task.step = START;
    hide_numbers(z);
    animals_move(g, z, true, phase == COUNT);
    show_things(z, true);
}

static void start_outcome(Game *g, Z18 *z)
{
    z->panel_shown = false;
    z->task.phase = OUTCOME;
    z->task.step = START;
    anim_start(&z->finale_anim, z->finale.count, SPRITE_FPS, true);
    for (int i = 0; i < ANIMALS; i++) {
        z->animals[i].fixed = true;
        z->animals[i].anim.frame = FRAME_HAS;
    }
    audio_play(&g->audio, "DEND13", VOLUME_FULL);
    task_stand_still(&z->task);
    task_set_buttons(g, 0, 0, 0, 0, 0, 0);
    game_post(g, COMMAND_REDRAW);
}

static bool load(Game *g)
{
    Z18 *z = g->screen;
    Sprite *sprites[3 + THINGS + 2 * ANIMALS] = { &z->panel, &z->carried, &z->finale };
    for (int i = 0; i < THINGS; i++) sprites[3 + i] = &z->thing_pictures[i];
    for (int i = 0; i < ANIMALS; i++) {
        sprites[3 + THINGS + i] = &z->animal_pictures[i];
        sprites[3 + THINGS + ANIMALS + i] = &z->numbers[i];
    }
    z->task.count = ANIMALS;
    if (!task_load_modes(g, &z->task, MODE_PICTURES, "DLPP1S", "DLPP2S") ||
        !task_load_bundle(g, "ZADANIA/Z18.GFX", sprites, SDL_arraysize(sprites)))
        return false;
    new_round(g, z);
    return true;
}

static void unload(Game *g)
{
    Z18 *z = g->screen;
    task_free(&z->task);
    sprite_free(&z->panel);
    sprite_free(&z->carried);
    sprite_free(&z->finale);
    for (int i = 0; i < THINGS; i++) sprite_free(&z->thing_pictures[i]);
    for (int i = 0; i < ANIMALS; i++) {
        sprite_free(&z->animal_pictures[i]);
        sprite_free(&z->numbers[i]);
    }
}

static void draw_moving(Game *g, Z18 *z, const SpriteTarget *t)
{
    task_draw(g, &z->task, t);
    for (int i = 0; i < ANIMALS; i++) {
        Animal *a = &z->animals[i];
        if (a->fixed) continue;
        sprite_draw(&z->animal_pictures[i], a->anim.frame, t, 0, 0);
        if (!g->redraw) anim_advance(&a->anim);
    }
}

static void draw_scene(Game *g, const SpriteTarget *still)
{
    Z18 *z = g->screen;
    const SpriteTarget here = { still->pixels, still->pixels, still->w, still->h, FAULT_NONE, false };
    if (z->panel_shown) sprite_draw(&z->panel, 0, &here, 0, 0);
    for (int i = 0; i < THINGS; i++)
        if (z->thing_shown[i] && !(z->dragging && i == z->dragged))
            sprite_draw(&z->thing_pictures[i], 0, &here, 0, 0);
    for (int i = 0; i < ANIMALS; i++)
        if (z->animals[i].fixed) sprite_draw(&z->animal_pictures[i], z->animals[i].anim.frame, &here, 0, 0);
    for (int i = 0; i < ANIMALS; i++)
        if (z->number_shown[i]) sprite_draw(&z->numbers[i], 0, &here, 0, 0);
    if (z->dragging) draw_moving(g, z, still);
}

/* The things come one after the other while the story is told. */
static void step_appearing(Game *g, Z18 *z)
{
    Task *task = &z->task;
    int step = task->step - APPEAR;
    if (step % APPEAR_EVERY == 0) {
        if (step / APPEAR_EVERY == THINGS) {
            task->step = FIRST;
            return;
        }
        z->thing_shown[step / APPEAR_EVERY] = true;
        game_post(g, COMMAND_REDRAW);
    }
    task->step++;
}

static void step_opening(Game *g, Z18 *z)
{
    Task *task = &z->task;
    if (task->step >= APPEAR) {
        step_appearing(g, z);
        return;
    }
    if (task->step > FIRST + 2 || (task->step > START && !task_done(g, task))) return;
    switch (task->step++) {
    case START: audio_play(&g->audio, "DS15", VOLUME_FULL); break;
    case START + 1:
        for (int i = 0; i < ANIMALS; i++) anim_set_rate(&z->animals[i].anim, some_rate(g));
        break;
    case START + 2:
        task->step = APPEAR;
        task_tell(g, task, "DZ%dL1");
        break;
    case FIRST: break;
    case FIRST + 1:
        task_set_buttons(g, KEEP, KEEP, 1, KEEP, KEEP, 1);
        task_tell_aside(g, task, "DZ%dL2");
        break;
    default:
        task_set_buttons(g, 1, 1, 0, 0, 1, 1);
        task_introduce_modes(g, task);
        break;
    }
}

static void show_panel(Game *g, Z18 *z)
{
    z->panel_shown = true;
    game_post(g, COMMAND_REDRAW);
}

static void let_play(Game *g, Task *task, int step)
{
    task->step = step;
    task_set_buttons(g, 0, 0, 1, 0, 1, 1);
}

/* First button: press all animals, then all things. */
static void step_counting(Game *g, Z18 *z)
{
    Task *task = &z->task;
    if ((task->step > START + 2 && task->step < FIRST_DONE) || task->step > FIRST_DONE + 2 || !task_done(g, task))
        return;
    switch (task->step++) {
    case START: task_tell_aside(g, task, "DZ%dL5"); break;
    case START + 1: show_panel(g, z); break;
    case START + 2: let_play(g, task, FIRST); break;
    case FIRST_DONE: task_speak(g, task, "Z18_8M", "DLICZ12"); break;
    case FIRST_DONE + 1:
        hide_numbers(z);
        task_tell_aside(g, task, "DZ%dL6");
        break;
    default: let_play(g, task, SECOND); break;
    }
}

/* Second button: give a thing to each animal, count the animals, count the things. */
static void step_giving(Game *g, Z18 *z)
{
    Task *task = &z->task;
    if (task->step == FIRST_DONE) {
        task->step++;
        task_speak(g, task, "Z18_8M", "DLICZ12");
        return;
    }
    if ((task->step > START + 2 && task->step < FIRST_DONE) ||
        (task->step > FIRST_DONE + 3 && task->step < SECOND_DONE) || task->step > SECOND_DONE + 2 ||
        !task_done(g, task))
        return;
    switch (task->step++) {
    case START: task_tell_aside(g, task, "DZ%dL3"); break;
    case START + 1: show_panel(g, z); break;
    case START + 2: let_play(g, task, FIRST); break;
    case FIRST_DONE + 1: task_speak(g, task, "Z18_8A", ""); break;
    case FIRST_DONE + 2:
        hide_numbers(z);
        task_tell_aside(g, task, "DZ%dL5");
        break;
    case FIRST_DONE + 3:
        show_panel(g, z);
        for (int i = 0; i < ANIMALS; i++) z->animals[i].waiting = true;
        let_play(g, task, SECOND);
        break;
    case SECOND_DONE: task_speak(g, task, "Z18_8M", "DLICZ12"); break;
    case SECOND_DONE + 1:
        hide_numbers(z);
        task_tell_aside(g, task, "DZ%dL6");
        break;
    default:
        show_panel(g, z);
        for (int i = 0; i < ANIMALS; i++) z->animals[i].waiting = true;
        z->last_waits = true;
        let_play(g, task, THIRD);
        break;
    }
}

static void step_outcome(Game *g, Z18 *z, const SpriteTarget *t)
{
    Task *task = &z->task;
    sprite_draw(&z->finale, z->finale_anim.frame, t, 0, 0);
    if (!g->redraw) anim_advance(&z->finale_anim);
    if (task->phase != OUTCOME || !task_done(g, task)) return;
    switch (task->step++) {
    case START:
        task_play(g, task, "Z18_8D", true);
        audio_play(&g->audio, "DS3", VOLUME_FULL);
        break;
    case START + 1: task_play(g, task, "Z18_8A", true); break;
    case START + 2: task_tell(g, task, "DZ%dL7"); break;
    case START + 3: break;
    default:
        task_finish(g, task);
        task_play(g, task, "Z18DLS9", true);
        audio_play(&g->audio, "DLS9", VOLUME_FULL);
        break;
    }
}

static void draw(Game *g, const SpriteTarget *t)
{
    Z18 *z = g->screen;
    if (z->dragging) {
        if (!g->redraw) task_draw_carried(t, &z->carried, 0, z->pointer, z->over_animal);
        return;
    }
    draw_moving(g, z, t);
    switch (z->task.phase) {
    case GUESS: step_opening(g, z); break;
    case GUESSED: step_counting(g, z); break;
    case COUNT: step_giving(g, z); break;
    case OUTCOME:
    case PHASE_FINISHED: step_outcome(g, z, t); break;
    default: break;
    }
}

static bool hit_animal(Z18 *z, int i, int x, int y)
{
    return sprite_hit(&z->animal_pictures[i], z->animals[i].anim.frame, 0, 0, x, y);
}

static int next_thing(Z18 *z, int x, int y)
{
    for (int i = 0; i < THINGS; i++)
        if (z->thing_shown[i] && sprite_hit(&z->thing_pictures[i], 0, 0, 0, x, y)) return i;
    return -1;
}

/* One more: its number appears, and the panel goes. */
static void count_one(Game *g, Z18 *z, int number, const char *sound)
{
    z->panel_shown = false;
    task_set_buttons(g, KEEP, KEEP, KEEP, 1, KEEP, KEEP);
    if (number < ANIMALS) z->number_shown[number] = true;
    audio_play(&g->audio, sound, VOLUME_FULL);
    g->redraw = true;
    z->task.step++;
}

/* The animals are to be pressed in order, from left to right. */
static bool press_animal(Game *g, Z18 *z, MouseCode code, int x, int y, int first)
{
    Task *task = &z->task;
    int next = task->step - first, hit = next;
    while (hit < ANIMALS && !(z->animals[hit].waiting && hit_animal(z, hit, x, y))) hit++;
    if (first == THIRD && hit == ANIMALS && !(z->last_waits && next_thing(z, x, y) >= 0)) hit++;
    if (hit >= (first == THIRD ? THINGS : ANIMALS)) return false;
    if (code != MOUSE_DOWN) return true;
    if (hit != next) {
        audio_play(&g->audio, "DS2", VOLUME_FULL);
        return true;
    }
    if (hit < ANIMALS) {
        z->animals[hit].waiting = false;
        if (task->phase == GUESSED) {
            anim_stop_at(&z->animals[hit].anim, FRAME_COUNTED);
            z->animals[hit].fixed = true;
        }
    }
    count_one(g, z, hit, first == THIRD ? "DS16" : "DS14");
    if (first == FIRST && hit == ANIMALS - 1) task->step = FIRST_DONE;
    else if (first == SECOND && hit == ANIMALS - 1) task->step = SECOND_DONE;
    else if (hit == THINGS - 1) start_outcome(g, z);
    return true;
}

static bool press_thing(Game *g, Z18 *z, MouseCode code, int x, int y)
{
    Task *task = &z->task;
    int hit = next_thing(z, x, y), number = task->step - SECOND;
    if (hit < 0 || code != MOUSE_DOWN) return hit >= 0;
    if (number < ANIMALS) {
        Animal *a = &z->animals[number];
        a->anim.step = 0;
        a->anim.frame = FRAME_GOT;
        a->waiting = false;
        a->fixed = true;
    }
    count_one(g, z, number, "DS12");
    if (number == THINGS - 1) start_outcome(g, z); /* the last thing stays */
    else z->thing_shown[hit] = false;
    return true;
}

static bool take(Game *g, Z18 *z, MouseCode code, int x, int y)
{
    for (int i = THINGS - 1; i >= 0; i--) {
        if (!z->thing_shown[i] || !sprite_hit(&z->thing_pictures[i], 0, 0, 0, x, y)) continue;
        if (code == MOUSE_DOWN) {
            z->dragged = i;
            z->dragging = true;
            z->over_animal = false;
            task_stand_still(&z->task);
            g->redraw = true;
        }
        return true;
    }
    return false;
}

static void carry(Game *g, Z18 *z, MouseCode code, int x, int y)
{
    Task *task = &z->task;
    int next = task->step - FIRST, hit = ANIMALS - 1;
    while (hit >= 0 && (z->animals[hit].fixed || !hit_animal(z, hit, x, y))) hit--;
    z->over_animal = hit == next;
    if (code != MOUSE_UP) return;
    z->dragging = false;
    g->redraw = true;
    if (!z->over_animal) {
        audio_play(&g->audio, "DS2", VOLUME_FULL);
        return;
    }
    Animal *a = &z->animals[hit];
    z->panel_shown = false;
    task_set_buttons(g, KEEP, KEEP, KEEP, 1, KEEP, KEEP);
    z->thing_shown[z->dragged] = false;
    a->anim.step = 0;
    a->anim.frame = FRAME_HAS;
    a->waiting = false;
    a->fixed = true;
    audio_play(&g->audio, "DS16", VOLUME_FULL);
    if (++task->step == FIRST + ANIMALS) let_play(g, task, FIRST_DONE);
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
    Z18 *z = g->screen;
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
    if (part && task->phase == GUESSED && part == SECOND) active = press_thing(g, z, code, x, y);
    else if (part && task->phase == COUNT && part == FIRST) active = take(g, z, code, x, y);
    else if (part) active = press_animal(g, z, code, x, y, part);
    if (z->dragging) return active;
    return task_mouse(g, task, code, x, y) || active;
}

static void again(Game *g, Z18 *z)
{
    Task *task = &z->task;
    int part = part_of(task);
    g->redraw = true;
    if (!part) {
        new_round(g, z);
        return;
    }
    if (task->phase == GUESSED || part == FIRST) {
        start_part(g, z, task->phase);
        if (part == SECOND)
            for (int i = 0; i < ANIMALS; i++) z->animals[i].anim.step = 0;
    } else {
        hide_numbers(z);
        for (int i = 0; i < ANIMALS; i++) z->animals[i].waiting = true;
    }
    task->step = part;
    task_set_buttons(g, KEEP, KEEP, KEEP, 0, KEEP, KEEP);
}

static void repeat(Game *g, Z18 *z)
{
    Task *task = &z->task;
    int part = part_of(task);
    if (task->phase == GUESS) task_tell_aside(g, task, "DZ%dL1");
    else if (part == FIRST) task_tell_aside(g, task, task->phase == GUESSED ? "DZ%dL5" : "DZ%dL3");
    else if (part == SECOND) task_tell_aside(g, task, task->phase == GUESSED ? "DZ%dL6" : "DZ%dL5");
    else if (part == THIRD) task_tell_aside(g, task, "DZ%dL6");
}

static int command(Game *g, int number)
{
    Z18 *z = g->screen;
    switch (number) {
    case COMMAND_MODE_A:
    case COMMAND_MODE_B:
        z->task.mode_a = number == COMMAND_MODE_A;
        task_set_buttons(g, z->task.mode_a, !z->task.mode_a, KEEP, KEEP, KEEP, KEEP);
        start_part(g, z, z->task.mode_a ? GUESSED : COUNT);
        break;
    case COMMAND_REPEAT: repeat(g, z); break;
    case COMMAND_AGAIN: again(g, z); break;
    case COMMAND_NEW:
        new_round(g, z);
        game_post(g, COMMAND_REDRAW);
        break;
    case COMMAND_BACK: return g->settings.menu;
    default: break;
    }
    return 0;
}

static void second(Game *g)
{
    Task *task = &((Z18 *)g->screen)->task;
    if (task->phase == PHASE_FINISHED) task_second(g, task);
}

static void describe(Game *g, char *out, size_t size) { task_describe(&((Z18 *)g->screen)->task, out, size); }

const ScreenClass z18_screen = { sizeof(Z18), load, unload, mouse, command, second, draw_scene, draw, describe };
