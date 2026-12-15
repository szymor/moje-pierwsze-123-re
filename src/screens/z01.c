/* Task 1: guess how many fruits are on the tree, then count them. The rules are in docs/tasks/Z01.md. */
#include "screens/screens.h"
#include "screens/task.h"

enum { FRUITS = 14, TILES = 6, LEAST = 11, NUMBERS = FRUITS - LEAST + 1, WHOLE_FRAMES_PER_SECOND = GAME_FPS / 2,
       FALL = 12, SLIDE = 8, GROUND = 354, SLOT = 42, FIRST_SLOT = 4, TEN = 10, MISTAKES = 3,
       FIRST_REMINDER = 30, SECOND_REMINDER = 60, FIGURE_Y = -20 };

enum { GUESS, GUESSED, COUNT, RESULT }; /* phases */
enum { START = 100, CHOOSE = 200, FALLING = 200, INSTRUCT = 300 };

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
    Anim tiles[TILES], result_anim;
    Fruit fruits[FRUITS];
    int mistakes;
} Z01;

static const int on_tree[FRUITS][2] = { { 360, 60 },  { 390, 40 },  { 440, 60 },  { 500, 75 },  { 540, 110 },
                                        { 490, 130 }, { 430, 125 }, { 398, 105 }, { 335, 100 }, { 290, 120 },
                                        { 530, 210 }, { 470, 177 }, { 390, 180 }, { 320, 175 } };

static Sprite *tile_sprite(Z01 *z, int tile)
{
    return tile ? &z->other_tiles[tile - 1] : &z->first_tile[z->task.count - LEAST];
}

static void new_number(Game *g, Z01 *z)
{
    int number = game_random(g) * NUMBERS / 32767 + LEAST;
    z->task.count = SDL_min(number, FRUITS);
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
    for (int i = 0; i < TILES; i++) anim_start(&z->tiles[i], tile_sprite(z, i)->count, 0, false);
    reset_fruits(z, 0);
    task_set_buttons(g, 0, 0, 0, 0, 0, 0);
}

static void start_counting(Game *g, Z01 *z)
{
    z->mistakes = 0;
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
    size_t size, offset = 0;
    Img img = { 0 };
    Uint8 *data = vfs_read_game(g->vfs, "ZADANIA/Z01.GFX", &size);
    bool ok = data && game_bundle_next(data, size, &offset, &img, NULL) && game_set_background(g, &img) &&
              game_bundle_next(data, size, &offset, NULL, &z->panel) &&
              game_bundle_next(data, size, &offset, NULL, &z->whole) &&
              game_bundle_next(data, size, &offset, NULL, &z->cut);
    for (int i = 0; ok && i < NUMBERS; i++) ok = game_bundle_next(data, size, &offset, NULL, &z->first_tile[i]);
    for (int i = 0; ok && i < TILES - 1; i++) ok = game_bundle_next(data, size, &offset, NULL, &z->other_tiles[i]);
    for (int i = 0; ok && i < NUMBERS; i++) ok = game_bundle_next(data, size, &offset, NULL, &z->result[i]);
    img_free(&img);
    SDL_free(data);
    if (!ok) return false;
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
    const SpriteTarget here = { still->pixels, still->pixels, still->w, still->h }, *t = &here;
    if (z->panel_shown) {
        sprite_draw(&z->panel, z->panel_frame, t, 0, 0);
        for (int i = 0; i < TILES && !z->panel_frame; i++)
            if (!anim_playing(&z->tiles[i])) sprite_draw(tile_sprite(z, i), z->tiles[i].frame, t, 0, 0);
    }
    if (z->task.phase != COUNT || z->task.step >= INSTRUCT) draw_fruits(g, z, t);
}

static void step_guess(Game *g, Z01 *z, const SpriteTarget *t)
{
    Task *task = &z->task;
    if (task->step < TILES) {
        Anim *tile = &z->tiles[task->step];
        sprite_draw(tile_sprite(z, task->step), tile->frame, t, 0, 0);
        if (!g->redraw) anim_advance(tile);
        if (anim_playing(tile)) return;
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

static void draw_result(Z01 *z, const SpriteTarget *t)
{
    sprite_draw(&z->result[z->task.count - LEAST], z->result_anim.frame, t, 0, 0);
}

static void step_result(Game *g, Z01 *z, const SpriteTarget *t)
{
    Task *task = &z->task;
    char name[16];
    draw_result(z, t);
    if (!g->redraw) anim_advance(&z->result_anim);
    if (!task_done(g, task)) return;
    switch (task->step++) {
    case START:
        SDL_snprintf(name, sizeof name, "DEND%d", task->count);
        task_play(g, task, "Z01_8M", true);
        audio_play(&g->audio, name, VOLUME_FULL);
        break;
    case START + 1:
        task_play(g, task, "Z01_8D", true);
        audio_play(&g->audio, "DS3", VOLUME_FULL);
        break;
    case START + 2:
        task_play(g, task, task->mode_a ? "Z1DLS4" : "Z1DLS3", true);
        audio_play(&g->audio, task->mode_a ? "DLS4" : "DLS3", VOLUME_FULL);
        break;
    default: task_finish(g, task); break;
    }
}

static void draw(Game *g, const SpriteTarget *t)
{
    Z01 *z = g->screen;
    task_draw(g, &z->task, t);
    switch (z->task.phase) {
    case GUESS: step_guess(g, z, t); break;
    case GUESSED: step_guessed(g, z); break;
    case COUNT: step_count(g, z, t); break;
    case RESULT: step_result(g, z, t); break;
    case PHASE_FINISHED: draw_result(z, t); break; /* the original leaves the last one on the screen */
    default: break;
    }
}

static bool choose_tile(Game *g, Z01 *z, MouseCode code, int x, int y)
{
    int hit = -1;
    for (int i = 0; i < TILES; i++)
        if (sprite_hit(tile_sprite(z, i), z->tiles[i].frame, 0, 0, x, y)) hit = i;
    if (hit >= 0 && code == MOUSE_DOWN) {
        anim_start(&z->tiles[hit], tile_sprite(z, hit)->count, SPRITE_FPS, false);
        z->task.step = hit;
        audio_play(&g->audio, "KLIK", VOLUME_FULL);
    }
    return hit >= 0;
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
    } else if (++z->mistakes >= MISTAKES && task->mode_a) {
        z->mistakes = 0;
        task_speak(g, task, "Z2DLS2", "DLS2");
    } else {
        audio_play(&g->audio, "DS2", VOLUME_FULL);
    }
    return true;
}

static bool mouse(Game *g, MouseCode code, int x, int y)
{
    Z01 *z = g->screen;
    bool active = false;
    if (code == MOUSE_DOUBLE) code = MOUSE_DOWN;
    z->task.seconds = 0;
    if (z->task.phase == GUESS && z->task.step == CHOOSE) active = choose_tile(g, z, code, x, y);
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
    if (task->phase != COUNT) return;
    if (task->mode_a && task->seconds >= SECOND_REMINDER) {
        task_speak(g, task, "Z2DLS2", "DLS2");
        task->seconds = 0;
    } else if (task->seconds == FIRST_REMINDER) {
        task_speak(g, task, "Z1DLS1", "DLS1");
        if (!task->mode_a) task->seconds = 0;
    }
}

static void describe(Game *g, char *out, size_t size) { task_describe(&((Z01 *)g->screen)->task, out, size); }

const ScreenClass z01_screen = { sizeof(Z01), load, unload, mouse, command, second, draw_scene, draw, describe };
