/* Task 15: nine things; someone takes a few away; how many did they take? docs/tasks/Z15.md. */
#include "screens/screens.h"
#include "screens/task.h"

enum { THINGS = 9, MOST_TAKEN = 3, CHOICES = 10, OUTCOME = 4, OPENING = 200, ENTER = 300, TAKE = 302, WALK = 304,
       LEAVE = 306, GONE = 400, ALL_COUNTED = 100, EXPLAIN = 200,
       TAKING_FRAME = 4, STEP = 8, PLACE = 40, STRIDE = 16, GONE_X = 559 };

typedef enum { WHO_ENTERS, WHO_WALKS, WHO_TAKES, WHO_COUNT } Who;

typedef struct {
    Sprite sprite;
    Anim anim;
    bool shown, taken, counted;
    bool in_front; /* drawn on every drawing, not into the scene */
} Thing;

typedef struct {
    Task task;
    Sprite panel, stage, stage_anim_sprite, who[WHO_COUNT], numbers[CHOICES];
    Anim stage_anim, who_anim[WHO_COUNT];
    bool panel_shown, stage_shown, tiles_shown;
    Tiles tiles;
    Thing things[THINGS];
    int taken;           /* how many are taken away */
    int still_to_take, at; /* the thing someone stands at */
    int x;
    bool who_shown;
    Who current;
    int who_frame, who_x;
} Z15;

static void new_number(Game *g, Z15 *z) { z->taken = 1 + task_random(g, MOST_TAKEN); }

static void stop_tiles(Z15 *z, bool shown)
{
    tiles_reset(&z->tiles);
    z->tiles_shown = shown;
}

/* 'counted' is left as it is. After "new numbers" in phase 1 the things counted before are pale until phase 1 comes
 * again, as in the original (0x440b70). */
static void new_round(Game *g, Z15 *z)
{
    z->task.phase = GUESS;
    z->task.step = OPENING;
    z->panel_shown = z->who_shown = false;
    z->stage_shown = true;
    stop_tiles(z, false);
    anim_start(&z->stage_anim, z->stage_anim_sprite.count, 0, true);
    for (int i = 0; i < THINGS; i++) {
        Thing *a = &z->things[i];
        a->shown = a->taken = false;
        a->in_front = true;
        anim_start(&a->anim, a->sprite.count, 0, false);
    }
    for (int n = 0; n < z->taken;) { /* never the first */
        Thing *a = &z->things[1 + task_random(g, THINGS - 1)];
        n += !a->taken;
        a->taken = true;
    }
    task_set_buttons(g, 0, 0, 0, 0, 0, 0);
    game_post(g, COMMAND_REDRAW);
}

static bool load(Game *g)
{
    Z15 *z = g->screen;
    Sprite *sprites[6 + THINGS + CHOICES] = { &z->panel, &z->stage, &z->stage_anim_sprite, &z->who[WHO_ENTERS],
                                              &z->who[WHO_WALKS], &z->who[WHO_TAKES] };
    for (int i = 0; i < THINGS; i++) sprites[6 + i] = &z->things[i].sprite;
    for (int i = 0; i < CHOICES; i++) sprites[6 + THINGS + i] = z->tiles.sprites[i] = &z->numbers[i];
    z->tiles.count = CHOICES;
    z->task.count = THINGS;
    if (!task_load(g, &z->task)) return false;
    new_number(g, z);
    if (!task_load_bundle(g, "ZADANIA/Z15.GFX", sprites, 6 + THINGS + CHOICES)) return false;
    new_round(g, z);
    return true;
}

static void unload(Game *g)
{
    Z15 *z = g->screen;
    task_free(&z->task);
    sprite_free(&z->panel);
    sprite_free(&z->stage);
    sprite_free(&z->stage_anim_sprite);
    for (int i = 0; i < WHO_COUNT; i++) sprite_free(&z->who[i]);
    for (int i = 0; i < THINGS; i++) sprite_free(&z->things[i].sprite);
    for (int i = 0; i < CHOICES; i++) sprite_free(&z->numbers[i]);
}

static void draw_things(Game *g, Z15 *z, const SpriteTarget *t, bool in_front)
{
    SpriteTarget target = *t;
    for (int i = 0; i < THINGS; i++) {
        Thing *a = &z->things[i];
        if (!a->shown || a->in_front != in_front) continue;
        target.half = a->counted;
        sprite_draw(&a->sprite, a->anim.frame, &target, 0, 0);
        if (in_front && !g->redraw) anim_advance(&a->anim);
    }
}

static void draw_scene(Game *g, const SpriteTarget *still)
{
    Z15 *z = g->screen;
    const SpriteTarget here = { still->pixels, still->pixels, still->w, still->h, false, false };
    if (z->stage_shown) sprite_draw(&z->stage, 0, &here, 0, 0);
    if (z->panel_shown) sprite_draw(&z->panel, 0, &here, 0, 0);
    draw_things(g, z, still, false);
    if (z->tiles_shown && z->panel_shown) tiles_draw_resting(&z->tiles, &here);
    if (z->stage_shown && z->task.phase == GUESS && z->task.step > ENTER)
        sprite_draw(&z->stage_anim_sprite, z->stage_anim.frame, &here, 0, 0);
}

static void count_aloud(Game *g, Z15 *z, int n)
{
    char name[16];
    task_play(g, &z->task, "Z15_8M", true);
    SDL_snprintf(name, sizeof name, "DLICZ%d", n);
    audio_play(&g->audio, name, VOLUME_FULL);
}

static void start_who(Z15 *z, Who who, double rate, bool loop)
{
    anim_start(&z->who_anim[who], z->who[who].count, rate, loop);
}

/* What is shown stays until something else is. */
static void show_who(Z15 *z, Who who, int x)
{
    z->who_shown = true;
    z->current = who;
    z->who_frame = z->who_anim[who].frame;
    z->who_x = x;
}

static bool is_taken(const Z15 *z, int i) { return i >= THINGS || z->things[i].taken; }

/* Phase 0 from step 300 on: someone comes, walks from thing to thing, takes some, and leaves (0x441530). */
static void step_taking(Game *g, Z15 *z)
{
    Task *task = &z->task;
    switch (task->step) {
    case ENTER:
        if (!task_done(g, task)) break;
        start_who(z, WHO_ENTERS, SPRITE_FPS, false);
        z->still_to_take = z->taken;
        z->at = 1;
        audio_play(&g->audio, "BASETK", VOLUME_FULL);
        task->step++;
        break;
    case ENTER + 1:
        if (anim_playing(&z->who_anim[WHO_ENTERS])) {
            show_who(z, WHO_ENTERS, 0);
            if (!g->redraw) anim_advance(&z->who_anim[WHO_ENTERS]);
            break;
        }
        audio_stop(&g->audio);
        z->x = 0;
        task->step = is_taken(z, z->at) ? TAKE : WALK;
        break;
    case TAKE:
        if (!task_done(g, task)) break;
        start_who(z, WHO_TAKES, 6, false);
        task->step = --z->still_to_take < 0 ? LEAVE : TAKE + 1;
        break;
    case TAKE + 1: {
        Anim *a = &z->who_anim[WHO_TAKES];
        if (!anim_playing(a)) {
            task->step = WALK;
            break;
        }
        if (a->frame == TAKING_FRAME && z->at < THINGS && z->things[z->at].shown) {
            audio_play(&g->audio, "BASET", VOLUME_FULL);
            z->things[z->at].shown = false;
            game_post(g, COMMAND_REDRAW);
        }
        show_who(z, WHO_TAKES, z->x);
        if (!g->redraw) anim_advance(a);
        break;
    }
    case WALK:
        if (!task_done(g, task)) break;
        start_who(z, WHO_WALKS, 6, false);
        audio_play(&g->audio, "BASETK", VOLUME_FULL);
        task->step++;
        break;
    case WALK + 1: {
        Anim *a = &z->who_anim[WHO_WALKS];
        if (anim_playing(a)) {
            show_who(z, WHO_WALKS, z->x + a->frame * STEP);
            if (!g->redraw) anim_advance(a);
            break;
        }
        audio_stop(&g->audio);
        z->x += PLACE;
        show_who(z, WHO_WALKS, z->x);
        task->step = is_taken(z, ++z->at) ? TAKE : WALK;
        break;
    }
    case LEAVE:
        if (!task_done(g, task)) break;
        start_who(z, WHO_WALKS, 6, true);
        audio_play(&g->audio, "BASETK", VOLUME_FULL);
        task->step++;
        break;
    case LEAVE + 1: {
        Anim *a = &z->who_anim[WHO_WALKS];
        int before = a->frame;
        show_who(z, WHO_WALKS, z->x);
        if (!g->redraw) anim_advance(a);
        if (a->frame != before) z->x += STRIDE;
        if (z->x <= GONE_X) break;
        z->who_shown = false;
        task->step = GONE;
        break;
    }
    default: break;
    }
}

static void start_counting(Game *g, Z15 *z)
{
    z->task.phase = GUESSED;
    z->task.step = 0;
    z->panel_shown = false;
    z->stage_shown = true;
    task_play(g, &z->task, "Z15_8M", false);
    for (int i = 0; i < THINGS; i++) {
        Thing *a = &z->things[i];
        a->in_front = true;
        a->shown = !a->taken;
        a->counted = false;
        anim_start(&a->anim, a->sprite.count, 0, false);
    }
    task_set_buttons(g, 0, 0, 1, 0, 1, 1);
    game_post(g, COMMAND_REDRAW);
}

static void step_showing(Game *g, Z15 *z)
{
    Task *task = &z->task;
    if (task->step > OPENING + 2 && task->step < GONE) {
        step_taking(g, z);
        return;
    }
    if (!task_done(g, task)) return;
    if (task->step < THINGS) {
        int i = task->step;
        if (anim_playing(&z->stage_anim)) return;
        if (i > 0) z->things[i - 1].in_front = false;
        z->things[i].shown = z->things[i].in_front = true;
        anim_start(&z->things[i].anim, z->things[i].sprite.count, SPRITE_FPS, false);
        count_aloud(g, z, ++task->step);
        anim_start(&z->stage_anim, z->stage_anim_sprite.count, SPRITE_FPS / 3.0, false);
        if (task->step < THINGS) return;
        anim_start(&z->stage_anim, z->stage_anim_sprite.count, 0, true);
        task->step = ENTER;
        game_post(g, COMMAND_REDRAW);
        return;
    }
    switch (task->step++) {
    case OPENING: break;
    case OPENING + 1: task_tell(g, task, "DZ%dL1"); break;
    case OPENING + 2:
        anim_start(&z->stage_anim, z->stage_anim_sprite.count, SPRITE_FPS / 3.0, false);
        task->step = 0;
        break;
    case GONE: task_tell(g, task, "DZ%dL2"); break;
    default: start_counting(g, z); break;
    }
}

static void step_counted(Game *g, Z15 *z)
{
    Task *task = &z->task;
    if (task->step < ALL_COUNTED || task->step > ALL_COUNTED + 1 || !task_done(g, task)) return;
    if (task->step++ == ALL_COUNTED) {
        task_set_buttons(g, 0, 0, 0, 0, 0, 0);
        task_tell_aside(g, task, "DZ%dL3");
        return;
    }
    stop_tiles(z, false);
    task_set_buttons(g, 1, 1, KEEP, 0, 1, 1);
    task_introduce_modes(g, task);
}

static void start_asking(Game *g, Z15 *z)
{
    Task *task = &z->task;
    task->mistakes = 0;
    task->phase = RESULT;
    task->step = task->mode_a ? START : EXPLAIN;
    z->panel_shown = z->stage_shown = false;
    stop_tiles(z, true);
    for (int i = 0; i < THINGS; i++) {
        Thing *a = &z->things[i];
        if (a->taken) continue;
        a->counted = false;
        a->in_front = true;
        anim_go_to(&a->anim, 0);
    }
    task_set_buttons(g, 0, 0, 0, 0, 0, 0);
    game_post(g, COMMAND_REDRAW);
}

/* On the fingers: those that are left, then those that were taken. */
static const TaskPart left[MOST_TAKEN][11] = {
    { { "Z15_13B", NULL, 0, 4 }, { NULL, "DLICZ1", 4, 0 }, { NULL, "DLICZ2", 5, 0 }, { NULL, "DLICZ3", 6, 0 },
      { NULL, "DLICZ4", 7, 0 }, { NULL, "DLICZ5", 8, 0 }, { "Z15_13C", NULL, 0, 3 }, { NULL, "DLICZ6", 3, 0 },
      { NULL, "DLICZ7", 4, 0 }, { NULL, "DLICZ8", 5, 0 }, { NULL, NULL, -1, -1 } },
    { { "Z15_13B", NULL, 0, 4 }, { NULL, "DLICZ1", 4, 0 }, { NULL, "DLICZ2", 5, 0 }, { NULL, "DLICZ3", 6, 0 },
      { NULL, "DLICZ4", 7, 0 }, { NULL, "DLICZ5", 8, 0 }, { "Z15_13C", NULL, 0, 3 }, { NULL, "DLICZ6", 3, 0 },
      { NULL, "DLICZ7", 4, 0 }, { NULL, NULL, -1, -1 } },
    { { "Z15_13B", NULL, 0, 4 }, { NULL, "DLICZ1", 4, 0 }, { NULL, "DLICZ2", 5, 0 }, { NULL, "DLICZ3", 6, 0 },
      { NULL, "DLICZ4", 7, 0 }, { NULL, "DLICZ5", 8, 0 }, { "Z15_13C", NULL, 0, 3 }, { NULL, "DLICZ6", 3, 0 },
      { NULL, NULL, -1, -1 } },
};
static const TaskPart gone[MOST_TAKEN][5] = {
    { { "Z15_13B", NULL, 0, 4 }, { NULL, "CISZA", 4, 0 }, { NULL, NULL, -1, -1 } },
    { { "Z15_13B", NULL, 0, 4 }, { NULL, "CISZA", 4, 0 }, { NULL, "CISZA", 5, 0 }, { NULL, NULL, -1, -1 } },
    { { "Z15_13B", NULL, 0, 4 }, { NULL, "CISZA", 4, 0 }, { NULL, "CISZA", 5, 0 }, { NULL, "CISZA", 6, 0 },
      { NULL, NULL, -1, -1 } },
};

static void step_asking(Game *g, Z15 *z)
{
    Task *task = &z->task;
    if (task->step < START || !task_done(g, task)) return;
    switch (task->step++) {
    case START: break;
    case START + 1: task_tell_aside(g, task, "DZ%dL4"); break;
    case START + 2:
        task_set_buttons(g, 0, task->mode_a, 1, 0, 1, 1);
        z->panel_shown = true;
        task->step = 0;
        game_post(g, COMMAND_REDRAW);
        break;
    case EXPLAIN: task_play_parts(g, task, left[z->taken - 1]); break;
    case EXPLAIN + 1: audio_play(&g->audio, "DZ15L5", VOLUME_FULL); break;
    case EXPLAIN + 2: task_play_parts(g, task, gone[z->taken - 1]); break;
    case EXPLAIN + 3: audio_play(&g->audio, "DZ15L6", VOLUME_FULL); break;
    default:
        task_play(g, task, "Z15_8M", false);
        task->step = START;
        break;
    }
}

static void step_outcome(Game *g, Z15 *z)
{
    Task *task = &z->task;
    if (!task_done(g, task)) return;
    switch (task->step++) {
    case START:
        task_play(g, task, "Z15_8D", true);
        audio_play(&g->audio, "DS3", VOLUME_FULL);
        break;
    case START + 1: break;
    default:
        task_finish(g, task);
        task_speak(g, task, "Z15DLS4", "DLS4");
        break;
    }
}

static void draw(Game *g, const SpriteTarget *t)
{
    Z15 *z = g->screen;
    /* Who walks past mixes with what is already in the frame, the figure too. */
    const SpriteTarget over = { t->pixels, t->pixels, t->w, t->h, t->shifted_runs, t->half };
    task_draw(g, &z->task, t);
    draw_things(g, z, t, true);
    if (z->stage_shown) {
        sprite_draw(&z->stage_anim_sprite, z->stage_anim.frame, t, 0, 0);
        if (!g->redraw) anim_advance(&z->stage_anim);
    }
    if (z->panel_shown) tiles_draw_moving(g, &z->tiles, t);
    switch (z->task.phase) {
    case GUESS:
        step_showing(g, z);
        if (z->who_shown) sprite_draw(&z->who[z->current], z->who_frame, &over, z->who_x, 0);
        break;
    case GUESSED: step_counted(g, z); break;
    case RESULT: step_asking(g, z); break;
    case OUTCOME: step_outcome(g, z); break;
    default: break;
    }
}

static bool count_thing(Game *g, Z15 *z, MouseCode code, int x, int y)
{
    Task *task = &z->task;
    for (int i = 0; i < THINGS; i++) {
        Thing *a = &z->things[i];
        if (a->taken || !sprite_hit(&a->sprite, a->anim.frame, 0, 0, x, y)) continue;
        if (code != MOUSE_DOWN) return true;
        if (a->counted) {
            audio_play(&g->audio, "DS2", VOLUME_FULL);
            return true;
        }
        task_set_buttons(g, KEEP, KEEP, KEEP, 1, KEEP, KEEP);
        a->counted = a->in_front = true;
        anim_start(&a->anim, a->sprite.count, SPRITE_FPS, false);
        count_aloud(g, z, ++task->step);
        if (task->step == THINGS - z->taken) task->step = ALL_COUNTED;
        return true;
    }
    return false;
}

static bool choose_number(Game *g, Z15 *z, MouseCode code, int x, int y)
{
    Task *task = &z->task;
    char name[16];
    int hit = -1;
    for (int i = 0; i < CHOICES; i++)
        if (sprite_hit(&z->numbers[i], z->tiles.anims[i].frame, 0, 0, x, y)) hit = i;
    if (hit < 0 || code != MOUSE_DOWN) return hit >= 0;
    tiles_start(&z->tiles, hit, hit == z->taken - 1);
    if (hit == z->taken - 1) {
        task->phase = OUTCOME;
        task->step = START;
        z->panel_shown = true;
        z->stage_shown = false;
        SDL_snprintf(name, sizeof name, "DEND%d", z->taken);
        audio_play(&g->audio, name, VOLUME_FULL);
        task_set_buttons(g, 0, 0, 0, 0, 0, 0);
        game_post(g, COMMAND_REDRAW);
    } else if (++task->mistakes < 2) {
        audio_play(&g->audio, "DS2", VOLUME_FULL);
    } else {
        task->mistakes = 0;
        if (task->mode_a) task_speak(g, task, "Z15DLS2", "DLS2");
        else task_speak(g, task, "Z15DLS8", "DLS8");
    }
    return true;
}

/* A right click does not stop the speech here (0x4427b0 calls 0x424430). */
static bool mouse(Game *g, MouseCode code, int x, int y)
{
    Z15 *z = g->screen;
    Task *task = &z->task;
    bool active = false;
    if (code == MOUSE_DOUBLE) code = MOUSE_DOWN;
    task->seconds = 0;
    if (task->phase == GUESSED && task->step < ALL_COUNTED) active = count_thing(g, z, code, x, y);
    else if (task->phase == RESULT && task->step < START) active = choose_number(g, z, code, x, y);
    return game_buttons(g, code, x, y) || active;
}

static int command(Game *g, int number)
{
    Z15 *z = g->screen;
    Task *task = &z->task;
    switch (number) {
    case COMMAND_MODE_A:
    case COMMAND_MODE_B:
        task->mode_a = number == COMMAND_MODE_A;
        start_asking(g, z);
        break;
    case COMMAND_REPEAT:
        if (task->phase == GUESSED) task_tell_aside(g, task, "DZ%dL2");
        else if (task->phase == RESULT || task->phase == OUTCOME) task_tell_aside(g, task, "DZ%dL4");
        break;
    case COMMAND_AGAIN:
        g->redraw = true;
        if (task->phase != GUESSED || task->step >= THINGS) {
            new_round(g, z);
            break;
        }
        for (int i = 0; i < THINGS; i++) {
            z->things[i].counted = false;
            z->things[i].in_front = true;
            anim_go_to(&z->things[i].anim, 0);
        }
        task->step = 0;
        task_set_buttons(g, KEEP, KEEP, KEEP, 0, KEEP, KEEP);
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
    Task *task = &((Z15 *)g->screen)->task;
    if (task->phase == PHASE_FINISHED) {
        task_second(g, task);
        return;
    }
    if (task->phase != RESULT || task->step >= START) return;
    task->seconds++;
    if (task->seconds >= 60) {
        task_play(g, task, task->mode_a ? "Z15_8E" : "Z15_8L", true);
        if (task->mode_a) task_speak(g, task, "Z15DLS2", "DLS2");
        else task_speak(g, task, "Z15DLS8", "DLS8");
        task->seconds = 0;
    } else if (task->seconds == 30) {
        task_play(g, task, "Z15_8N", true);
        task_speak(g, task, "Z15DLS5", "DLS5");
    }
}

static void describe(Game *g, char *out, size_t size) { task_describe(&((Z15 *)g->screen)->task, out, size); }

const ScreenClass z15_screen = { sizeof(Z15), load, unload, mouse, command, second, draw_scene, draw, describe };
