/* The road with tasks 1 to 8, docs/re/shell.md, "Maps". */
#include "screens/screens.h"

#include "engine/anim.h"
#include "util/bytes.h"

enum { STOPS = 8, VIEW_H = 420, COMMAND_LEFT = 0x16E, COMMAND_RIGHT, COMMAND_UP, COMMAND_DOWN = 0x175,
       COMMAND_TRAIN = 0x16D, COMMAND_QUIT = 0x171, COMMAND_CREDITS = 0x174, BUTTON_LEFT = 1, BUTTON_DOWN = 4,
       BUTTON_EXIT = 8 };

typedef struct {
    Uint16 *map; /* RGB565 */
    int map_w, map_h;
    Sprite hot_spots;      /* a frame per stop */
    Sprite pictures[STOPS];
    Sprite monkey;         /* the path being walked, in map coordinates */
    Anim walk;
    bool walking;
    int from_x, from_y, to_x, to_y; /* middle of the first and the last frame */
    int x, y;              /* corner of the view */
    int stop, pointed;     /* pointed: stop whose name was said last, -1 if none */
    int target;            /* screen that COMMAND_NEXT opens */
} Road;

/* Direction of the arrows at each stop, 0 if off (0x475d30). */
static int direction(int stop, int button)
{
    if (button == BUTTON_LEFT) return stop > 0 ? -1 : 0;
    return button == BUTTON_LEFT + 1 ? 1 : 0;
}

static void set_buttons(Game *g, const Road *r)
{
    for (int i = 0; i < BUTTON_EXIT; i++) {
        bool on = !r->walking && (i < BUTTON_LEFT || i > BUTTON_DOWN || direction(r->stop, i));
        button_set(&g->buttons[i], on ? BUTTON_NORMAL : BUTTON_OFF);
    }
}

/* Start on the path that ends at stop + by; by 0 takes the path to the present stop, as seen going forward. */
static bool walk(Game *g, Road *r, int by)
{
    char path[24];
    size_t size;
    r->stop += by;
    if (by < 0) SDL_snprintf(path, sizeof path, "MENUA/M1%.2dB.SEQ", r->stop + 1);
    else SDL_snprintf(path, sizeof path, "MENUA/M1%.2d.SEQ", r->stop);
    sprite_free(&r->monkey);
    Uint8 *data = vfs_read_game(g->vfs, path, &size);
    bool ok = data && sprite_load(&r->monkey, data, size);
    SDL_free(data);
    if (!ok) return false;
    if (!r->monkey.count) return SDL_SetError("%s: no frames", path);
    const SpriteFrame *a = r->monkey.frames, *b = a + r->monkey.count - 1;
    r->from_x = a->w / 2 + a->x;
    r->from_y = a->h / 2 + a->y;
    r->to_x = b->w / 2 + b->x;
    r->to_y = b->h / 2 + b->y;
    anim_start(&r->walk, r->monkey.count, SPRITE_FPS, false);
    r->walking = true;
    r->pointed = -1;
    set_buttons(g, r);
    return true;
}

static void arrive(Game *g, Road *r)
{
    r->walking = false;
    r->pointed = r->stop;
    r->target = SCREEN_TASK * (r->stop + 1);
    set_buttons(g, r);
}

static bool load_bundle(Game *g, Road *r)
{
    size_t size, offset = 0;
    Img bar = { 0 }, map = { 0 };
    Uint8 *data = vfs_read_game(g->vfs, "MENUA/DROGA.GFX", &size);
    bool ok = data && game_bundle_next(data, size, &offset, &bar, NULL) &&
              game_bundle_next(data, size, &offset, &map, NULL) &&
              game_bundle_next(data, size, &offset, NULL, &r->hot_spots) && game_set_background(g, &bar);
    for (int i = 0; ok && i < STOPS; i++) ok = game_bundle_next(data, size, &offset, NULL, &r->pictures[i]);
    if (ok && (map.bpp != 16 || map.width < SCREEN_W || map.height < VIEW_H)) ok = SDL_SetError("map too small");
    if (ok) {
        size_t n = (size_t)map.width * (size_t)map.height;
        r->map = SDL_malloc(n * sizeof *r->map);
        r->map_w = map.width;
        r->map_h = map.height;
        ok = r->map != NULL;
        for (size_t i = 0; ok && i < n; i++) r->map[i] = rd16(map.pixels + 2 * i);
    }
    img_free(&bar);
    img_free(&map);
    SDL_free(data);
    return ok;
}

static bool load(Game *g)
{
    static const char *const sounds[] = { "DLPG1", "DLPG2", "DLPG3", "DLPG4", "DLPG5", "DLPG6", "DLPG7", "DLPG8",
                                          "DLPG9" };
    static const int commands[] = { COMMAND_TRAIN, COMMAND_LEFT, COMMAND_RIGHT, COMMAND_UP, COMMAND_DOWN, 0x172,
                                    0x173, COMMAND_CREDITS, COMMAND_QUIT };
    Road *r = g->screen;
    for (int i = 0; i < (int)SDL_arraysize(commands); i++)
        if (!game_add_button(g, commands[i], sounds[i])) return false;
    if (!load_bundle(g, r)) return false;
    if (g->settings.menu == SCREEN_ROAD) {
        /* Back to the stop where the task was opened; the monkey is already there. */
        r->stop = SDL_clamp(g->settings.task - 1, 0, STOPS - 1);
        if (!walk(g, r, 0)) return false;
        anim_stop_at(&r->walk, r->walk.count - 1);
        arrive(g, r);
    } else {
        bool from_tree = g->settings.menu == SCREEN_TREE;
        r->stop = from_tree ? STOPS : 0;
        if (!walk(g, r, from_tree ? -1 : 0)) return false;
        g->settings.map_x = g->settings.map_y = 0;
        g->settings.menu = SCREEN_ROAD;
    }
    audio_music(&g->audio, "JEDEN", g->settings.music_volume);
    return true;
}

static void unload(Game *g)
{
    Road *r = g->screen;
    SDL_free(r->map);
    sprite_free(&r->hot_spots);
    sprite_free(&r->monkey);
    for (int i = 0; i < STOPS; i++) sprite_free(&r->pictures[i]);
}

/* The view follows the way in a straight line (0x45fbb0). */
static void move_view(Road *r)
{
    Sint64 all = (Sint64)r->walk.count << 8, done = r->walk.position >> 8, left = all - done;
    int x = (int)((r->from_x * left + r->to_x * done) / all) - SCREEN_W / 2;
    int y = (int)((r->from_y * left + r->to_y * done) / all) - VIEW_H / 2;
    r->x = SDL_clamp(x, 0, r->map_w - SCREEN_W);
    r->y = SDL_clamp(y, 0, r->map_h - VIEW_H);
}

static void draw(Game *g, const SpriteTarget *t)
{
    Road *r = g->screen;
    for (int i = BUTTON_LEFT; !r->walking && i <= BUTTON_DOWN; i++) {
        if (g->buttons[i].state != BUTTON_PRESSED || !direction(r->stop, i)) continue;
        if (r->stop + direction(r->stop, i) <= STOPS && !walk(g, r, direction(r->stop, i))) {
            SDL_Log("path: %s", SDL_GetError());
            g->quit = true;
            return;
        }
    }
    move_view(r);
    /* The copy starts at an even column and row, the sprites do not round (0x40f3f0). */
    for (int y = 0; y < VIEW_H; y++)
        SDL_memcpy(t->pixels + y * t->w, r->map + (size_t)((r->y & ~1) + y) * (size_t)r->map_w + (r->x & ~1),
                   SCREEN_W * sizeof *t->pixels);

    if (r->walking && r->walk.frame == r->walk.count - 1 && anim_playing(&r->walk)) {
        anim_stop_at(&r->walk, r->walk.frame);
        if (r->stop == STOPS) {
            r->target = SCREEN_TREE;
            game_post(g, COMMAND_NEXT);
        } else {
            arrive(g, r);
            game_say_task(g, r->stop + 1);
        }
    }
    /* These mix with the map below them, so the map part of the frame is its own background. */
    SpriteTarget view = { t->pixels, t->pixels, SCREEN_W, VIEW_H };
    if (!r->walking) sprite_draw(&r->pictures[r->stop], 0, &view, -r->x, -r->y);
    sprite_draw(&r->monkey, r->walk.frame, &view, -r->x, -r->y);
    if (!g->redraw) anim_advance(&r->walk);
}

static bool mouse(Game *g, MouseCode code, int x, int y)
{
    Road *r = g->screen;
    if (r->walking) return game_buttons(g, code, x, y);
    bool hit = y < VIEW_H && sprite_hit(&r->hot_spots, r->stop, -r->x, -r->y, x, y);
    if (hit && (code == MOUSE_DOWN)) {
        game_post(g, COMMAND_NEXT);
    } else if (hit && r->pointed != r->stop) {
        char name[16];
        SDL_snprintf(name, sizeof name, "DLZ%d", r->stop + 1);
        audio_play(&g->audio, name, VOLUME_FULL);
    }
    r->pointed = hit ? r->stop : -1;
    return game_buttons(g, code, x, y) || hit;
}

static int command(Game *g, int number)
{
    Road *r = g->screen;
    int next = 0;
    switch (number) {
    case COMMAND_NEXT: next = r->target; break;
    case COMMAND_CREDITS: next = SCREEN_CREDITS; break;
    case COMMAND_TRAIN: return SCREEN_TRAIN;
    case COMMAND_QUIT: return SCREEN_QUIT;
    default: return 0;
    }
    if (r->target >= SCREEN_TASK) g->settings.task = r->target / SCREEN_TASK;
    g->settings.menu = SCREEN_ROAD;
    g->settings.map_x = r->x;
    g->settings.map_y = r->y;
    return next;
}

static void describe(Game *g, char *out, size_t size)
{
    const Road *r = g->screen;
    SDL_snprintf(out, size, "stop=%d walking=%d view=%d,%d", r->stop + 1, r->walking, r->x, r->y);
}

const ScreenClass road_screen = { sizeof(Road), load, unload, mouse, command, NULL, NULL, draw, describe };
