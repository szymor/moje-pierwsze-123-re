/* The train with a window for every task, docs/re/shell.md, "Train". */
#include "screens/screens.h"

enum { TRAIN_Y = 175, TRAIN_H = 193, BUTTON_TRAIN_LEFT = 1, BUTTON_TRAIN_RIGHT, COMMAND_MAP = 0x161,
       COMMAND_CREDITS = 0x164, COMMAND_QUIT };

typedef struct {
    Sprite foreground, train, windows[TASKS];
    int position, most;  /* pixels of the train left of the screen */
    double speed;        /* pixels per frame */
    int window;          /* pointed at now, -1 if none */
    int task;            /* pointed at last, 0 if none */
    int map;             /* where the player came from, 0 if not from a map */
} Train;

static bool load(Game *g)
{
    static const char *const sounds[] = { "DLPM1", "DLPM2", "DLPM3", "DLPG8", "DLPG9" };
    Train *r = g->screen;
    size_t size, offset = 0;
    Img img = { 0 };
    for (int i = 0; i < (int)SDL_arraysize(sounds); i++)
        if (!game_add_button(g, COMMAND_MAP + i, sounds[i])) return false;
    Uint8 *data = vfs_read_game(g->vfs, "MENUA/WAGONY.GFX", &size);
    bool ok = data && game_bundle_next(data, size, &offset, &img, NULL) && game_set_background(g, &img) &&
              game_bundle_next(data, size, &offset, NULL, &r->foreground) &&
              game_bundle_next(data, size, &offset, NULL, &r->train);
    for (int i = 0; ok && i < TASKS; i++) ok = game_bundle_next(data, size, &offset, NULL, &r->windows[i]);
    img_free(&img);
    SDL_free(data);
    if (!ok) return false;
    r->most = SDL_max((int)r->train.width - (SCREEN_W - 1), 0);
    r->window = -1;
    if (g->settings.menu == SCREEN_TRAIN) {
        r->position = SDL_clamp(g->settings.map_x, 0, r->most);
        r->task = SDL_clamp(g->settings.task, 0, TASKS);
    } else {
        r->map = g->settings.menu;
        g->settings.map_x = 0;
    }
    g->settings.menu = SCREEN_TRAIN;
    audio_music(&g->audio, "DWA", g->settings.music_volume);
    return true;
}

static void unload(Game *g)
{
    Train *r = g->screen;
    sprite_free(&r->foreground);
    sprite_free(&r->train);
    for (int i = 0; i < TASKS; i++) sprite_free(&r->windows[i]);
}

static void move_train(Game *g, Train *r)
{
    if (g->buttons[BUTTON_TRAIN_RIGHT].state == BUTTON_PRESSED) r->speed = SDL_max(r->speed - 0.2, -8);
    else if (g->buttons[BUTTON_TRAIN_LEFT].state == BUTTON_PRESSED) r->speed = SDL_min(r->speed + 0.2, 8);
    else if (r->speed > 0) r->speed = SDL_max(r->speed - 0.5, 0);
    else if (r->speed < 0) r->speed = SDL_min(r->speed + 0.5, 0);
    r->position = SDL_clamp((int)(r->position + r->speed), 0, r->most);
}

static void draw(Game *g, const SpriteTarget *t)
{
    Train *r = g->screen;
    move_train(g, r);
    SpriteTarget over = { t->pixels, t->pixels, t->w, t->h, FAULT_NONE, false };
    sprite_draw(&r->train, 0, t, -r->position, TRAIN_Y);
    if (r->window >= 0) sprite_draw(&r->windows[r->window], 0, &over, -r->position, TRAIN_Y);
    sprite_draw(&r->foreground, 0, &over, 0, 0);
}

static bool mouse(Game *g, MouseCode code, int x, int y)
{
    Train *r = g->screen;
    int last = r->window;
    r->window = -1;
    for (int i = 0; i < TASKS; i++) {
        if (!sprite_hit(&r->windows[i], 0, -r->position, TRAIN_Y, x, y)) continue;
        r->window = i;
        r->task = i + 1;
        if (code == MOUSE_DOWN) game_post(g, COMMAND_NEXT);
        break;
    }
    if (r->window >= 0 && r->window != last) {
        char name[16];
        SDL_snprintf(name, sizeof name, "DLZ%d", r->task == TASKS ? r->task + 1 : r->task);
        audio_play(&g->audio, name, VOLUME_FULL);
    }
    if (r->window != last) game_post(g, COMMAND_REDRAW);
    return r->window >= 0 || game_buttons(g, code, x, y);
}

static int map_of(int task)
{
    return task < 9 ? SCREEN_ROAD : task < 18 ? SCREEN_TREE : task < 21 ? SCREEN_UPPER_TREE : SCREEN_CLOUDS;
}

static int command(Game *g, int number)
{
    Train *r = g->screen;
    switch (number) {
    case COMMAND_NEXT:
    case COMMAND_CREDITS:
        if (r->task) g->settings.task = r->task;
        g->settings.map_x = r->position;
        return number == COMMAND_NEXT ? SCREEN_TASK * r->task : SCREEN_CREDITS;
    case COMMAND_MAP:
        /* With no window pointed at, the original reads a value it never set (plan, R13). */
        if (r->task) g->settings.task = r->task;
        return g->settings.menu = r->task ? map_of(r->task) : game_is_map(r->map) ? r->map : SCREEN_ROAD;
    case COMMAND_QUIT: return SCREEN_QUIT;
    default: return 0;
    }
}

static void describe(Game *g, char *out, size_t size)
{
    const Train *r = g->screen;
    SDL_snprintf(out, size, "position=%d window=%d", r->position, r->window + 1);
}

const ScreenClass train_screen = { sizeof(Train), load, unload, mouse, command, NULL, NULL, draw, describe };
