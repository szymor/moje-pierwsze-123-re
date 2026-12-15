/* Task 1: guess how many fruits are on the tree, then count them. The rules are in docs/tasks/Z01.md. */
#include "screens/screens.h"
#include "screens/task.h"

enum { FRUITS = 14, LEAST = 11, NUMBERS = FRUITS - LEAST + 1, WHOLE_FRAMES_PER_SECOND = GAME_FPS / 2,
       FALL = 12, SLIDE = 8, GROUND = 354, SLOT = 42, FIRST_SLOT = 4, TEN = 10, FIGURE_Y = -20,
       FALLING = 200, INSTRUCT = 300 };

typedef struct {
    int x, y;
    bool counted;
    Anim anim;
} Fruit;

typedef struct {
    Task task;
    Sprite panel, whole, cut;
    Sprite first_tile[NUMBERS], other_tiles[TILES - 1], result[NUMBERS];
    bool panel_shown;
    int panel_frame;
    Tiles tiles;
    Anim result_anim;
    Fruit fruits[FRUITS];
} Z01;

static const int on_tree[FRUITS][2] = { { 360, 60 },  { 390, 40 },  { 440, 60 },  { 500, 75 },  { 540, 110 },
                                        { 490, 130 }, { 430, 125 }, { 398, 105 }, { 335, 100 }, { 290, 120 },
                                        { 530, 210 }, { 470, 177 }, { 390, 180 }, { 320, 175 } };

static void new_number(Game *g, Z01 *z)
{
    z->task.count = LEAST + task_random(g, NUMBERS);
}

static void reset_fruits(Z01 *z, int frames_per_second)
{
    for (int i = 0; i < FRUITS; i++) {
        Fruit *f = &z->fruits[i];
        f->x = on_tree[i][0];
        f->y = on_tree[i][1];
        f->counted = false;
        anim_start(&f->anim, z->whole.count, frames_per_second, true);
    }
}

static void new_round(Game *g, Z01 *z)
{
    z->task.phase = GUESS;
    z->task.step = START;
    z->panel_shown = false;
    z->panel_frame = 0;
    z->tiles.sprites[0] = &z->first_tile[z->task.count - LEAST];
    for (int i = 1; i < TILES; i++) z->tiles.sprites[i] = &z->other_tiles[i - 1];
    tiles_reset(&z->tiles);
    reset_fruits(z, 0);
    task_set_buttons(g, 0, 0, 0, 0, 0, 0);
}

static void start_counting(Game *g, Z01 *z)
{
    z->task.mistakes = 0;
    z->task.phase = COUNT;
    z->task.step = INSTRUCT;
    z->task.seconds = 0;
    z->panel_shown = false;
    reset_fruits(z, 0);
    task_set_buttons(g, !z->task.mode_a, z->task.mode_a, KEEP, KEEP, KEEP, KEEP);
}

static void all_counted(Game *g, Z01 *z)
{
    z->task.phase = RESULT;
    z->task.step = START;
    z->panel_shown = true;
    z->panel_frame = 1;
    anim_start(&z->result_anim, z->result[z->task.count - LEAST].count, SPRITE_FPS, true);
    task_set_buttons(g, 0, 0, 0, 0, 0, 0);
    g->redraw = true;
}

static bool load(Game *g)
{
    Z01 *z = g->screen;
    z->task.y = FIGURE_Y;
    if (!task_load(g, &z->task)) return false;
    Sprite *sprites[3 + 2 * NUMBERS + TILES - 1] = { &z->panel, &z->whole, &z->cut };
    int n = 3;
    for (int i = 0; i < NUMBERS; i++) sprites[n++] = &z->first_tile[i];
    for (int i = 0; i < TILES - 1; i++) sprites[n++] = &z->other_tiles[i];
    for (int i = 0; i < NUMBERS; i++) sprites[n++] = &z->result[i];
    if (!task_load_bundle(g, "ZADANIA/Z01.GFX", sprites, n)) return false;
    new_number(g, z);
    new_round(g, z);
    return true;
}

static void unload(Game *g)
{
    Z01 *z = g->screen;
    task_free(&z->task);
    sprite_free(&z->panel);
    sprite_free(&z->whole);
    sprite_free(&z->cut);
    for (int i = 0; i < NUMBERS; i++) {
        sprite_free(&z->first_tile[i]);
        sprite_free(&z->result[i]);
    }
    for (int i = 0; i < TILES - 1; i++) sprite_free(&z->other_tiles[i]);
}

static void draw_fruits(Game *g, Z01 *z, const SpriteTarget *t)
{
    for (int i = 0; i < z->task.count; i++) {
        Fruit *f = &z->fruits[i];
        if (f->counted) {
            sprite_draw(&z->cut, 0, t, f->x, f->y);
        } else {
            sprite_draw(&z->whole, f->anim.frame, t, f->x, f->y);
            if (!g->redraw) anim_advance(&f->anim);
        }
    }
}

static void draw_scene(Game *g, const SpriteTarget *still)
{
    Z01 *z = g->screen;
    /* Mixed with the scene as it is so far, not with the bare background (0x455640). */
    const SpriteTarget here = { still->pixels, still->pixels, still->w, still->h, false, false }, *t = &here;
    if (z->panel_shown) {
        sprite_draw(&z->panel, z->panel_frame, t, 0, 0);
        if (!z->panel_frame) tiles_draw_resting(&z->tiles, t);
    }
    if (z->task.phase != COUNT || z->task.step >= INSTRUCT) draw_fruits(g, z, t);
}

static void step_guess(Game *g, Z01 *z, const SpriteTarget *t)
{
    Task *task = &z->task;
    if (task->step < TILES) {
        if (!tiles_play(g, &z->tiles, task->step, t)) return;
        task->phase = GUESSED;
        task->step = START;
        reset_fruits(z, 0);
        task_set_buttons(g, 0, 0, 0, 0, 0, 0);
        task_speak(g, task, "Z01_8A", "DLS28");
        return;
    }
    if (task->step == CHOOSE || !task_done(g, task)) return;
    switch (task->step) {
    case START: break;
    case START + 1: task_play(g, task, "Z01_8K", true); break;
    case START + 2:
        task_play(g, task, "DZ1L1", true);
        audio_play(&g->audio, "DZ1L1", VOLUME_FULL);
        break;
    default:
        z->panel_shown = true;
        z->panel_frame = 0;
        task_set_buttons(g, 0, 0, 1, 0, 1, 1);
        task->step = CHOOSE;
        game_post(g, COMMAND_REDRAW);
        return;
    }
    task->step++;
}

static void step_guessed(Game *g, Z01 *z)
{
    Task *task = &z->task;
    if (task->step > START + 2 || !task_done(g, task)) return;
    if (task->step++ == START) {
        z->panel_shown = false;
        task_speak(g, task, "DZ1L2", "DZ1L2");
    } else if (task->step > START + 2) {
        task_set_buttons(g, 1, 1, KEEP, KEEP, 1, 1);
        task_introduce_modes(g, task);
    }
}

/* Mode B: the fruits fall and line up under the tree (0x455bb0). Returns how many are in their places. */
static int move_fruits(Z01 *z)
{
    int landed = 0;
    if (z->task.mode_a || anim_playing(&z->task.anim)) return 0;
    for (int i = 0; i < z->task.count; i++) {
        Fruit *f = &z->fruits[i];
        int slot = FIRST_SLOT + SLOT * (i < TEN ? i : i + 1); /* a gap after the tenth */
        if (f->y < GROUND) {
            f->y = SDL_min(f->y + FALL, GROUND);
            if (f->y < GROUND) continue;
        }
        if (f->x != slot) {
            f->x = f->x > slot ? SDL_max(f->x - SLIDE, slot) : SDL_min(f->x + SLIDE, slot);
            if (f->x != slot) continue;
            anim_stop_at(&f->anim, 0);
        }
        landed++;
    }
    return landed;
}

static void step_count(Game *g, Z01 *z, const SpriteTarget *t)
{
    Task *task = &z->task;
    if (task->step < INSTRUCT) {
        draw_fruits(g, z, t);
        int landed = move_fruits(z); /* the last fruit may still be on its way when counting starts */
        if (task->step == FALLING && landed == task->count - 1) {
            task->seconds = 0;
            task->step = START;
            game_post(g, COMMAND_REDRAW);
        } else if (task->step == FALLING && landed && task_done(g, task)) {
            audio_play(&g->audio, "DS1", VOLUME_FULL);
        }
    }
    switch (task->step) {
    case START: task->step++; break;
    case START + 1:
        if (!task_done(g, task)) break;
        task_set_buttons(g, KEEP, KEEP, 1, 0, 1, 1);
        task->step = 0;
        game_post(g, COMMAND_REDRAW);
        break;
    case INSTRUCT:
        if (!task_done(g, task)) break;
        task_play(g, task, "DZ1L3", true);
        audio_play(&g->audio, "DZ1L3", VOLUME_FULL);
        task->step++;
        break;
    case INSTRUCT + 1:
        if (!task_done(g, task)) break;
        if (task->mode_a) {
            task->step = START;
            break;
        }
        reset_fruits(z, WHOLE_FRAMES_PER_SECOND);
        task->step = FALLING;
        game_post(g, COMMAND_REDRAW);
        break;
    default: break;
    }
}

static void draw(Game *g, const SpriteTarget *t)
{
    Z01 *z = g->screen;
    Sprite *number = &z->result[z->task.count - LEAST];
    task_draw(g, &z->task, t);
    switch (z->task.phase) {
    case GUESS: step_guess(g, z, t); break;
    case GUESSED: step_guessed(g, z); break;
    case COUNT: step_count(g, z, t); break;
    case RESULT:
        task_draw_number(g, &z->result_anim, number, t);
        task_step_result(g, &z->task);
        break;
    case PHASE_FINISHED: /* the original leaves the last one on the screen */
        sprite_draw(number, z->result_anim.frame, t, 0, 0);
        break;
    default: break;
    }
}

static bool count_fruit(Game *g, Z01 *z, MouseCode code, int x, int y)
{
    Task *task = &z->task;
    char name[16];
    Fruit *f = NULL;
    for (int i = 0; i < task->count && !f; i++) {
        Fruit *c = &z->fruits[i];
        if (sprite_hit(&z->whole, c->anim.frame, c->x, c->y, x, y)) f = c;
    }
    if (!f || code != MOUSE_DOWN) return f != NULL;
    if (!f->counted) {
        f->counted = true;
        if (++task->step == task->count) {
            all_counted(g, z);
            return true;
        }
        SDL_snprintf(name, sizeof name, "DLICZ%d", task->step);
        task_play(g, task, "Z01_8M", true);
        audio_play(&g->audio, name, VOLUME_FULL);
        task_set_buttons(g, KEEP, KEEP, KEEP, 1, KEEP, KEEP);
    } else {
        task_mistake(g, task);
    }
    return true;
}

static bool mouse(Game *g, MouseCode code, int x, int y)
{
    Z01 *z = g->screen;
    bool active = false;
    if (code == MOUSE_DOUBLE) code = MOUSE_DOWN;
    z->task.seconds = 0;
    if (z->task.phase == GUESS && z->task.step == CHOOSE) active = tiles_mouse(g, &z->task, &z->tiles, code, x, y);
    else if (z->task.phase == COUNT && z->task.step < START) active = count_fruit(g, z, code, x, y);
    return task_mouse(g, &z->task, code, x, y) || active;
}

static int command(Game *g, int number)
{
    Z01 *z = g->screen;
    Task *task = &z->task;
    switch (number) {
    case COMMAND_MODE_A:
    case COMMAND_MODE_B:
        if (task->phase == RESULT) new_number(g, z);
        task->mode_a = number == COMMAND_MODE_A;
        start_counting(g, z);
        break;
    case COMMAND_REPEAT:
        if (task->phase == GUESS) task_speak(g, task, "DZ1L1", "DZ1L1");
        else if (task->phase == GUESSED || task->phase == COUNT) task_speak(g, task, "DZ1L3", "DZ1L3");
        break;
    case COMMAND_AGAIN:
        if (task->phase == COUNT) {
            for (int i = 0; i < FRUITS; i++) z->fruits[i].counted = false;
            task_set_buttons(g, KEEP, KEEP, KEEP, 0, KEEP, KEEP);
            task->step = 0;
        } else {
            start_counting(g, z);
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
    Task *task = &((Z01 *)g->screen)->task;
    task_second(g, task);
    task_remind(g, task);
}

static void describe(Game *g, char *out, size_t size) { task_describe(&((Z01 *)g->screen)->task, out, size); }

const ScreenClass z01_screen = { sizeof(Z01), load, unload, mouse, command, second, draw_scene, draw, describe };
