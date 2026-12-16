/* Task 4: things are thrown, one by one, into something; how many were they? docs/tasks/Z04.md. */
#include "screens/screens.h"
#include "screens/task.h"

enum { LEAST = 7, NUMBERS = 3, BALLS = LEAST + NUMBERS - 1, CHOICES = 14, OUTCOME = 5, WAITING = 1000,
       THROW_X = 198, THROW_Y = 230, THROW_STEP = 6, THROW_FRAME = 8, HIDDEN_AT = 524, NEXT_AT = 530, SPLASH_X = 72 };

static const SDL_Rect heap = { 410, 270, 200, 80 };

typedef struct {
    bool shown;
    bool counted;
} Ball;

typedef struct {
    Task task;
    Sprite panel, open, ball, splash;
    Sprite tile_pictures[CHOICES];
    Tiles tiles;
    bool panel_shown, open_shown;
    Anim splash_anim;
    SDL_Point places[BALLS];
    Ball balls[BALLS];
    double height, speed; /* of the ball in the air */
} Z04;

static void new_number(Game *g, Z04 *z) { z->task.count = LEAST + task_random(g, NUMBERS); }

static void new_round(Game *g, Z04 *z)
{
    z->task.phase = GUESS;
    z->task.step = START;
    z->panel_shown = z->open_shown = false;
    tiles_reset(&z->tiles);
    for (int i = 0; i < BALLS; i++) {
        z->places[i] = (SDL_Point){ 0, 0 };
        /* The original leaves thrown balls hidden here, so "new" before choosing a mode never ends the first throw. */
        z->balls[i] = (Ball){ .shown = true };
    }
    z->splash_anim.step = 0;
    task_set_buttons(g, 0, 0, 0, 0, 0, 0);
    game_post(g, COMMAND_REDRAW);
}

static void ask(Game *g, Z04 *z)
{
    z->task.phase = GUESSED;
    z->task.step = START;
    z->panel_shown = z->open_shown = false;
    for (int i = 0; i < z->task.count; i++) {
        task_scatter(g, z->places, i, heap, (int)z->ball.width, (int)z->ball.height, false);
        z->balls[i] = (Ball){ .shown = true };
    }
    tiles_reset(&z->tiles);
    task_set_buttons(g, 0, 0, 0, 0, 0, 0);
}

static void start_answer(Game *g, Z04 *z)
{
    Task *task = &z->task;
    task->phase = COUNT;
    task->step = task->mode_a ? WAITING : 0;
    task->mistakes = 0;
    task_set_buttons(g, !task->mode_a, task->mode_a, 1, 0, 1, 1);
    game_post(g, COMMAND_REDRAW);
}

static void answered(Game *g, Z04 *z)
{
    z->task.phase = OUTCOME;
    z->task.step = START;
    z->panel_shown = true;
    tiles_start(&z->tiles, z->task.count - 1, true);
    task_set_buttons(g, 0, 0, 0, 0, 0, 0);
}

static bool load(Game *g)
{
    Z04 *z = g->screen;
    if (!task_load(g, &z->task)) return false;
    Sprite *sprites[4 + CHOICES] = { &z->panel, &z->open, &z->ball, &z->splash };
    for (int i = 0; i < CHOICES; i++) sprites[4 + i] = z->tiles.sprites[i] = &z->tile_pictures[i];
    if (!task_load_bundle(g, "ZADANIA/Z04.GFX", sprites, 4 + CHOICES)) return false;
    z->tiles.count = CHOICES;
    new_number(g, z);
    new_round(g, z);
    return true;
}

static void unload(Game *g)
{
    Z04 *z = g->screen;
    task_free(&z->task);
    sprite_free(&z->panel);
    sprite_free(&z->open);
    sprite_free(&z->ball);
    sprite_free(&z->splash);
    for (int i = 0; i < CHOICES; i++) sprite_free(&z->tile_pictures[i]);
}

static void draw_scene(Game *g, const SpriteTarget *still)
{
    Z04 *z = g->screen;
    const SpriteTarget here = { still->pixels, still->pixels, still->w, still->h, FAULT_NONE, false };
    if (z->panel_shown) sprite_draw(&z->panel, 0, &here, 0, 0);
    if (z->open_shown) sprite_draw(&z->open, 0, &here, 0, 0);
    if (z->panel_shown) tiles_draw_resting(&z->tiles, &here);
}

static void draw_ball(Z04 *z, int i, const SpriteTarget *t)
{
    if (z->balls[i].shown) sprite_draw(&z->ball, z->balls[i].counted, t, z->places[i].x, z->places[i].y);
}

/* The figure throws the balls, the step counts them (0x415730). */
static void throw_balls(Game *g, Z04 *z, const SpriteTarget *t)
{
    Task *task = &z->task;
    if (task->step == 0 || z->places[task->step - 1].x > NEXT_AT) {
        if (!anim_playing(&task->anim)) {
            if (task->step < task->count) task_replay(g, task);
            else task->step = CHOOSE;
        } else if (task->anim.frame == THROW_FRAME) {
            if (++task->step > task->count) {
                task->step = CHOOSE;
                return;
            }
            z->places[task->step - 1] = (SDL_Point){ THROW_X, THROW_Y };
            z->height = THROW_Y;
            z->speed = -5;
        }
        return;
    }
    SDL_Point *p = &z->places[task->step - 1];
    Ball *ball = &z->balls[task->step - 1];
    if (!ball->shown) return;
    if (p->x > HIDDEN_AT) {
        ball->shown = false;
        audio_play(&g->audio, "DS7", VOLUME_FULL);
        anim_start(&z->splash_anim, z->splash.count, SPRITE_FPS, false);
    }
    draw_ball(z, task->step - 1, t);
    p->x += THROW_STEP;
    z->height += z->speed;
    z->speed += 0.1875;
    p->y = (int)z->height;
}

static void step_throwing(Game *g, Z04 *z, const SpriteTarget *t)
{
    Task *task = &z->task;
    if (anim_playing(&z->splash_anim)) {
        sprite_draw(&z->splash, z->splash_anim.frame, t, SPLASH_X, 0);
        if (!g->redraw) anim_advance(&z->splash_anim);
    }
    if (task->step <= task->count) {
        throw_balls(g, z, t);
        return;
    }
    if (task->step > CHOOSE || !task_done(g, task)) return;
    switch (task->step) {
    case START: task->step++; break;
    case START + 1:
        task_tell(g, task, "DZ%dL1");
        task->step++;
        break;
    case START + 2:
        task_play(g, task, "Z04_9", false);
        task_set_buttons(g, 0, 0, 0, 0, 0, 0);
        task->step = 0;
        break;
    default:
        if (anim_playing(&z->splash_anim)) break;
        task->step++;
        task_set_buttons(g, 1, 1, 0, 0, 1, 1);
        task_introduce_modes(g, task);
        break;
    }
}

static void step_asked(Game *g, Z04 *z, const SpriteTarget *t)
{
    Task *task = &z->task;
    if (task->step == 0) {
        for (int i = 0; task->mode_a && i < CHOICES; i++) tiles_draw(&z->tiles, i, t);
        for (int i = 0; !task->mode_a && i < task->count; i++) draw_ball(z, i, t);
    }
    if (!task_done(g, task)) return;
    if (task->step == START) {
        task_tell(g, task, task->mode_a ? "DZ%dL4" : "DZ%dL3");
        task->step++;
    } else if (task->step == START + 1) {
        if (task->mode_a) {
            z->panel_shown = true;
        } else {
            z->open_shown = true;
            audio_play(&g->audio, "DS8", VOLUME_FULL);
        }
        task->step = 0;
        game_post(g, COMMAND_REDRAW);
    } else {
        task->seconds = 0;
        start_answer(g, z);
    }
}

/* In mode B the result draws the balls again over themselves, so that their soft edges get darker (0x415eb0). */
static void draw_result(Z04 *z, const SpriteTarget *t)
{
    const SpriteTarget here = { t->pixels, t->pixels, t->w, t->h, FAULT_NONE, false };
    for (int i = 0; !z->task.mode_a && i < z->task.count; i++) draw_ball(z, i, &here);
}

static void draw(Game *g, const SpriteTarget *t)
{
    Z04 *z = g->screen;
    Task *task = &z->task;
    task_draw(g, task, t);
    for (int i = 0; z->open_shown && i < task->count; i++) draw_ball(z, i, t);
    switch (task->phase) {
    case GUESS: step_throwing(g, z, t); break;
    case GUESSED: step_asked(g, z, t); break;
    case COUNT:
        if (task->mode_a && task->step < CHOICES) tiles_play(g, &z->tiles, task->step, t);
        break;
    case OUTCOME:
        tiles_play(g, &z->tiles, task->count - 1, t);
        draw_result(z, t);
        task_step_result(g, task);
        break;
    case PHASE_FINISHED:
        tiles_draw(&z->tiles, task->count - 1, t);
        draw_result(z, t);
        break;
    default: break;
    }
}

static bool choose_number(Game *g, Z04 *z, MouseCode code, int x, int y)
{
    Task *task = &z->task;
    int hit = tiles_hit(&z->tiles, x, y);
    if (hit < 0 || code != MOUSE_DOWN) return hit >= 0;
    tiles_start(&z->tiles, hit, false);
    task->step = hit;
    if (hit == task->count - 1) {
        answered(g, z);
    } else if (++task->mistakes == 1) {
        audio_play(&g->audio, "DS2", VOLUME_FULL);
    } else {
        z->tiles.anims[hit].step = 0;
        task->mistakes = 0;
        task_speak(g, task, "Z4DLS2", "DLS2");
    }
    return true;
}

static bool count_ball(Game *g, Z04 *z, MouseCode code, int x, int y)
{
    Task *task = &z->task;
    int hit = -1;
    for (int i = 0; i < task->count && hit < 0; i++)
        if (sprite_hit(&z->ball, z->balls[i].counted, z->places[i].x, z->places[i].y, x, y)) hit = i;
    if (hit < 0 || code != MOUSE_DOWN) return hit >= 0;
    if (z->balls[hit].counted) {
        audio_play(&g->audio, "DS2", VOLUME_FULL);
        return true;
    }
    z->balls[hit].counted = true;
    g->redraw = true;
    if (++task->step < task->count) {
        task_counted(g, task);
    } else {
        task_play(g, task, "Z04_8M", false);
        answered(g, z);
    }
    return true;
}

static bool mouse(Game *g, MouseCode code, int x, int y)
{
    Z04 *z = g->screen;
    bool active = false;
    if (code == MOUSE_DOUBLE) code = MOUSE_DOWN;
    z->task.seconds = 0;
    if (z->task.phase == COUNT) active = z->task.mode_a ? choose_number(g, z, code, x, y) : count_ball(g, z, code, x, y);
    return task_mouse(g, &z->task, code, x, y) || active;
}

static int command(Game *g, int number)
{
    Z04 *z = g->screen;
    Task *task = &z->task;
    switch (number) {
    case COMMAND_MODE_A:
    case COMMAND_MODE_B:
        task->mode_a = number == COMMAND_MODE_A;
        ask(g, z);
        break;
    case COMMAND_REPEAT:
        if (task->phase == GUESS || task->phase == GUESSED) task_speak(g, task, "DZ4L2", "DZ4L2");
        else if (task->phase == COUNT) task_speak(g, task, "DZ4L2", task->mode_a ? "DZ4L4" : "DZ4L3");
        break;
    case COMMAND_AGAIN:
        if (task->phase == COUNT && !task->mode_a) {
            for (int i = 0; i < task->count; i++) z->balls[i].counted = false;
            task_set_buttons(g, KEEP, KEEP, KEEP, 0, KEEP, KEEP);
            task->step = task->mistakes = 0;
        } else {
            ask(g, z);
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

static void second(Game *g)
{
    Task *task = &((Z04 *)g->screen)->task;
    task_second(g, task);
    if (task->phase != COUNT || task->seconds != 30) return;
    /* Neither animation is on the disc, so the figure keeps its pose while this is said. */
    if (task->mode_a) task_speak(g, task, "8n", "DLS5");
    else task_speak(g, task, "Z4DSL1", "DLS1");
    task->seconds = 0;
}

static void describe(Game *g, char *out, size_t size) { task_describe(&((Z04 *)g->screen)->task, out, size); }

const ScreenClass z04_screen = { sizeof(Z04), load, unload, mouse, command, second, draw_scene, draw, describe };
