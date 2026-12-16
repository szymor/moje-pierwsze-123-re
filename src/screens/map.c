/* The four maps and the suitcase, docs/re/shell.md, "Maps" and "Suitcase". */
#include "screens/screens.h"

#include "engine/anim.h"
#include "util/bytes.h"

enum { MOST_STOPS = 9, VIEW_H = 420, COMMAND_JUMP = 0x72, COMMAND_TRAIN = 0x16D, COMMAND_LEFT = 0x16E, COMMAND_RIGHT,
       COMMAND_UP, COMMAND_DOWN = 0x175, COMMAND_QUIT = 0x171, COMMAND_OPEN, COMMAND_PACK, COMMAND_CREDITS,
       COMMAND_PANEL = 0x185, BUTTON_LEFT = 1, BUTTON_DOWN = 4, BUTTON_PACK = 6, BUTTON_EXIT = 8, BUTTON_PANEL };

/* The open suitcase covers the top of the map. */
enum { CASE_H = 111, CASE_X = 4, CASE_Y = 4, CASE_STEP = 128, CASE_W = 120, CASE_BOTTOM = 109 };

typedef struct {
    int screen, stops, first_task;
    const char *bundle;
    const char *path;           /* file name, for a number and "" or "B" */
    int first_path;
    const char *arrows[MOST_STOPS]; /* left, right, up, down at each stop: forward, back or off */
    bool foreground;            /* clouds before the map: one for walking, one for each stop */
    bool picture_on_top;        /* the stop's picture covers the monkey */
    int moving_picture;         /* stop whose picture moves, at 3 frames a second, -1 if none */
} MapClass;

static const MapClass maps[] = {
    { SCREEN_ROAD, 8, 1, "MENUA/DROGA.GFX", "MENUA/M1%.2d%s.SEQ", 0, /* 0x475d30 */
      { ".+..", "-+..", "-+..", "-+..", "-+..", "-+..", "-+..", "-+.." }, false, false, -1 },
    { SCREEN_TREE, 9, 9, "MENUA/DRZEWO.GFX", "MENUA/M%.2d%s.SEQ", 1, /* 0x473588 */
      { ".-+.", "..+-", ".+.-", "-.+.", "..+-", ".+.-", "-.+.", "+..-", "+-.." }, false, false, -1 },
    { SCREEN_UPPER_TREE, 3, 18, "MENUA/DRZEWO2.GFX", "MENUA/M%.2d%s.SEQ", 11, /* 0x473160 */
      { ".-+.", "..+-", "..+-" }, false, true, 2 },
    { SCREEN_CLOUDS, 4, 21, "MENUA/CHMURY.GFX", "MENUA/MN%.2d%s.SEQ", 1, /* 0x473510 */
      { "-+..", "-+..", "-+..", "-..." }, true, false, -1 },
};

typedef struct {
    const MapClass *class;
    Uint16 *map;           /* RGB565 */
    int map_w, map_h;
    int view_w, view_h;    /* what the view moves over: the map or its foreground */
    Sprite hot_spots;      /* a frame per stop */
    Sprite pictures[MOST_STOPS];
    Sprite on_the_way;     /* foreground while walking */
    Anim moving;
    Sprite monkey;         /* the path being walked, in map coordinates */
    Anim walk;
    bool walking;
    int from_x, from_y, to_x, to_y; /* middle of the first and the last frame */
    int x, y;              /* corner of the view */
    int stop, pointed;     /* pointed: stop whose name was said last, -1 if none */
    int target;            /* screen that COMMAND_NEXT opens */
    bool case_open;
    Sprite cases[SUITCASE_PLACES];
    int case_pointed;      /* -1 before the first use */
    int case_lit;          /* -1 if none */
} Map;

static int direction(const Map *r, int button)
{
    if (r->stop < 0 || r->stop >= r->class->stops) return 0;
    char c = r->class->arrows[r->stop][button - BUTTON_LEFT];
    return c == '+' ? 1 : c == '-' ? -1 : 0;
}

static void set_buttons(Game *g, const Map *r)
{
    for (int i = 0; i < BUTTON_EXIT; i++) {
        bool on = !r->walking && (i < BUTTON_LEFT || i > BUTTON_DOWN || direction(r, i));
        button_set(&g->buttons[i], on ? BUTTON_NORMAL : BUTTON_OFF);
    }
}

static bool load_file(Game *g, const char *path, Sprite *out)
{
    size_t size;
    sprite_free(out);
    Uint8 *data = vfs_read_game(g->vfs, path, &size);
    bool ok = data && sprite_load(out, data, size);
    SDL_free(data);
    if (ok && !out->count) return SDL_SetError("%s: no frames", path);
    return ok;
}

/* Start on the path that ends at stop + by; by 0 takes the path to the present stop, as seen going forward. */
static bool walk(Game *g, Map *r, int by)
{
    char path[32];
    r->stop += by;
    SDL_snprintf(path, sizeof path, r->class->path, r->class->first_path + r->stop + (by < 0), by < 0 ? "B" : "");
    if (!load_file(g, path, &r->monkey)) return false;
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

static void arrive(Game *g, Map *r)
{
    r->walking = false;
    r->pointed = r->stop;
    r->target = SCREEN_TASK * (r->class->first_task + r->stop);
    set_buttons(g, r);
}

static bool load_bundle(Game *g, Map *r)
{
    size_t size, offset = 0;
    Img bar = { 0 }, map = { 0 };
    Uint8 *data = vfs_read_game(g->vfs, r->class->bundle, &size);
    bool ok = data && game_bundle_next(data, size, &offset, &bar, NULL) &&
              game_bundle_next(data, size, &offset, &map, NULL) &&
              game_bundle_next(data, size, &offset, NULL, &r->hot_spots) && game_set_background(g, &bar);
    if (ok && r->class->foreground) ok = game_bundle_next(data, size, &offset, NULL, &r->on_the_way);
    for (int i = 0; ok && i < r->class->stops; i++) ok = game_bundle_next(data, size, &offset, NULL, &r->pictures[i]);
    if (ok && (map.bpp != 16 || map.width < SCREEN_W || map.height < VIEW_H)) ok = SDL_SetError("map too small");
    if (ok) {
        r->view_w = map.width;
        r->view_h = map.height;
        if (r->class->foreground) {
            /* The clouds far away move half as fast as the view (0x41f440). */
            r->view_w = (int)r->on_the_way.width;
            r->view_h = VIEW_H;
            if (r->view_w < SCREEN_W || map.width < (r->view_w - SCREEN_W) / 2 + SCREEN_W)
                ok = SDL_SetError("map too small");
        }
    }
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

static bool load_map(Game *g, const MapClass *class)
{
    static const char *const sounds[] = { "DLPG1", "DLPG2", "DLPG3", "DLPG4", "DLPG5", "DLPG6", "DLPG7", "DLPG8",
                                          "DLPG9", NULL };
    static const int commands[] = { COMMAND_TRAIN, COMMAND_LEFT, COMMAND_RIGHT, COMMAND_UP, COMMAND_DOWN, COMMAND_OPEN,
                                    COMMAND_PACK, COMMAND_CREDITS, COMMAND_QUIT, COMMAND_PANEL };
    Map *r = g->screen;
    r->class = class;
    r->case_pointed = r->case_lit = -1;
    for (int i = 0; i < (int)SDL_arraysize(commands); i++)
        if (!game_add_button(g, commands[i], sounds[i])) return false;
    button_set(&g->buttons[BUTTON_PANEL], BUTTON_OFF);
    g->buttons[BUTTON_PANEL].hidden = true;
    if (!load_bundle(g, r)) return false;
    if (class->moving_picture >= 0) anim_start(&r->moving, r->pictures[class->moving_picture].count, 3, true);
    if (g->settings.menu == class->screen) {
        /* Back to the stop where the task was opened; the monkey is already there. */
        r->stop = SDL_clamp(g->settings.task - class->first_task, 0, class->stops - 1);
        if (!walk(g, r, 0)) return false;
        anim_stop_at(&r->walk, r->walk.count - 1);
        arrive(g, r);
    } else {
        bool from_next = class->screen < SCREEN_CLOUDS && g->settings.menu == class->screen + 1;
        r->stop = from_next ? class->stops : 0;
        if (!walk(g, r, from_next ? -1 : 0)) return false;
        g->settings.map_x = g->settings.map_y = 0;
        g->settings.menu = class->screen;
    }
    /* From map to map the music goes on. After a jump from the suitcase it has been stopped and stays so. */
    if (!game_is_map(g->previous)) audio_music(&g->audio, "JEDEN", g->settings.music_volume);
    return true;
}

static bool load_road(Game *g) { return load_map(g, &maps[0]); }
static bool load_tree(Game *g) { return load_map(g, &maps[1]); }
static bool load_upper_tree(Game *g) { return load_map(g, &maps[2]); }
static bool load_clouds(Game *g) { return load_map(g, &maps[3]); }

static void unload(Game *g)
{
    Map *r = g->screen;
    SDL_free(r->map);
    sprite_free(&r->hot_spots);
    sprite_free(&r->monkey);
    sprite_free(&r->on_the_way);
    for (int i = 0; i < MOST_STOPS; i++) sprite_free(&r->pictures[i]);
    for (int i = 0; i < SUITCASE_PLACES; i++) sprite_free(&r->cases[i]);
}

static void open_case(Game *g, Map *r)
{
    for (int i = 0; i < SUITCASE_PLACES; i++) {
        char path[32] = "WALIZKA/LZNA.SEQ";
        if (i < game_packed(g)) SDL_snprintf(path, sizeof path, "WALIZKA/LZ%d.SEQ", (int)g->suitcase[i].task);
        if (!load_file(g, path, &r->cases[i])) SDL_Log("%s: %s", path, SDL_GetError());
    }
    r->case_open = true;
    if (g->buttons[BUTTON_PANEL].state == BUTTON_OFF) button_set(&g->buttons[BUTTON_PANEL], BUTTON_NORMAL);
    g->redraw = true;
}

static void pack(Game *g, const Map *r)
{
    int n = game_packed(g);
    if (n == SUITCASE_PLACES) {
        n--;
        SDL_memmove(g->suitcase, g->suitcase + 1, (size_t)n * sizeof *g->suitcase);
    }
    g->suitcase[n] = (Bookmark){ r->class->screen, r->target / SCREEN_TASK, r->x, r->y };
    if (r->case_open) game_post(g, COMMAND_OPEN);
}

/* True if the pointer is on a bookmark (0x444960). */
static bool case_mouse(Game *g, Map *r, MouseCode code, int x, int y)
{
    if (code == MOUSE_DOWN && y >= CASE_H) {
        button_set(&g->buttons[BUTTON_PACK], BUTTON_NORMAL);
        r->case_open = false; /* its panel still answers to the pointer, as in the original */
        r->case_pointed = 0;
        g->redraw = true;
        return false;
    }
    r->case_lit = -1;
    for (int i = 0; i < game_packed(g); i++) {
        int left = CASE_X + CASE_STEP * i;
        if (x < left || x >= left + CASE_W || y <= CASE_Y || y >= CASE_BOTTOM) continue;
        if (code == MOUSE_UP) {
            button_set(&g->buttons[BUTTON_PACK], BUTTON_NORMAL);
            game_post(g, COMMAND_JUMP);
        } else if (r->case_pointed != i) {
            char name[16];
            int task = g->suitcase[i].task;
            SDL_snprintf(name, sizeof name, "DLZ%d", task == TASKS ? task + 1 : task);
            audio_play(&g->audio, name, VOLUME_FULL);
        }
        r->case_pointed = r->case_lit = i;
        return true;
    }
    r->case_pointed = 0; /* so the first one is silent when pointed at again; the original's doing */
    return false;
}

static void draw_case(Game *g, Map *r, const SpriteTarget *t)
{
    SpriteTarget top = { t->pixels, t->background, SCREEN_W, CASE_H, FAULT_NONE, false };
    SDL_memcpy(t->pixels, t->background, (size_t)SCREEN_W * CASE_H * sizeof *t->pixels);
    sprite_draw(&g->buttons[BUTTON_PANEL].sprite, 0, &top, 0, 0);
    top.background = top.pixels; /* the cases mix with the panel */
    for (int i = 0; i < SUITCASE_PLACES; i++)
        if (r->cases[i].count)
            sprite_draw(&r->cases[i], r->case_lit == i ? r->cases[i].count - 1 : 0, &top, CASE_X + CASE_STEP * i, CASE_Y);
}

/* The view follows the way in a straight line (0x45fbb0). */
static void move_view(Map *r)
{
    Sint64 all = (Sint64)r->walk.count << 8, done = r->walk.position >> 8, left = all - done;
    int x = (int)((r->from_x * left + r->to_x * done) / all) - SCREEN_W / 2;
    int y = (int)((r->from_y * left + r->to_y * done) / all) - VIEW_H / 2;
    r->x = SDL_clamp(x, 0, r->view_w - SCREEN_W);
    r->y = SDL_clamp(y, 0, r->view_h - VIEW_H);
}

static void draw(Game *g, const SpriteTarget *t)
{
    Map *r = g->screen;
    bool leaving = false;
    int foreground = r->walking ? -1 : r->stop; /* changes one frame after arriving */
    for (int i = BUTTON_LEFT; !r->walking && i <= BUTTON_DOWN; i++) {
        if (g->buttons[i].state != BUTTON_PRESSED || !direction(r, i)) continue;
        foreground = -1;
        if (!walk(g, r, direction(r, i))) {
            SDL_Log("path: %s", SDL_GetError());
            g->quit = true;
            return;
        }
    }
    move_view(r);
    /* The copy starts at an even column and row, the sprites do not round (0x40f3f0). */
    int map_x = r->class->foreground ? r->x / 2 : r->x & ~1;
    for (int y = 0; y < VIEW_H; y++)
        SDL_memcpy(t->pixels + y * t->w, r->map + (size_t)((r->y & ~1) + y) * (size_t)r->map_w + map_x,
                   SCREEN_W * sizeof *t->pixels);
    /* These mix with the map below them, so the map part of the frame is its own background. */
    SpriteTarget view = { t->pixels, t->pixels, SCREEN_W, VIEW_H, r->class->foreground, false };
    if (r->class->foreground)
        sprite_draw(foreground < 0 ? &r->on_the_way : &r->pictures[foreground], 0, &view, -r->x, -r->y);
    view.fault = FAULT_NONE;
    int frame = r->walk.frame;

    if (r->walking && frame == r->walk.count - 1 && anim_playing(&r->walk)) {
        anim_stop_at(&r->walk, frame);
        leaving = r->stop < 0 || r->stop == r->class->stops;
        if (leaving) {
            r->target = r->class->screen + (r->stop < 0 ? -1 : 1);
            game_post(g, COMMAND_NEXT);
        } else {
            arrive(g, r);
            game_say_task(g, r->class->first_task + r->stop);
        }
    }
    bool monkey = !leaving || r->class->picture_on_top; /* else it is left out of the last frame */
    if (monkey && r->class->picture_on_top) sprite_draw(&r->monkey, frame, &view, -r->x, -r->y);
    if (!r->walking && !r->class->foreground)
        sprite_draw(&r->pictures[r->stop], r->stop == r->class->moving_picture ? r->moving.frame : 0, &view, -r->x, -r->y);
    if (monkey && !r->class->picture_on_top) sprite_draw(&r->monkey, frame, &view, -r->x, -r->y);
    if (r->case_open) draw_case(g, r, t);
    if (!g->redraw) {
        anim_advance(&r->walk);
        anim_advance(&r->moving);
    }
}

static bool mouse(Game *g, MouseCode code, int x, int y)
{
    Map *r = g->screen;
    if (r->walking) return game_buttons(g, code, x, y);
    if (r->case_open && case_mouse(g, r, code, x, y)) return true;
    bool hit = sprite_hit(&r->hot_spots, r->stop, -r->x, -r->y, x, y);
    if (hit && code == MOUSE_DOWN) {
        game_post(g, COMMAND_NEXT);
    } else if (hit && r->pointed != r->stop) {
        char name[16];
        int task = r->class->first_task + r->stop;
        SDL_snprintf(name, sizeof name, "DLZ%d", task == TASKS ? task + 1 : task);
        audio_play(&g->audio, name, VOLUME_FULL);
    }
    r->pointed = hit ? r->stop : -1;
    return hit || game_buttons(g, code, x, y);
}

static int command(Game *g, int number)
{
    Map *r = g->screen;
    int next = 0;
    switch (number) {
    case COMMAND_NEXT: next = r->target; break;
    case COMMAND_CREDITS: next = SCREEN_CREDITS; break;
    case COMMAND_TRAIN: return SCREEN_TRAIN;
    case COMMAND_QUIT: return SCREEN_QUIT;
    case COMMAND_OPEN: open_case(g, r); return 0;
    case COMMAND_PACK: pack(g, r); return 0;
    case COMMAND_JUMP:
        if (r->case_pointed < 0 || r->case_pointed >= game_packed(g)) return 0;
        const Bookmark *b = &g->suitcase[r->case_pointed];
        g->settings.menu = b->screen;
        g->settings.task = b->task;
        g->settings.map_x = b->x;
        g->settings.map_y = b->y;
        audio_music_stop(&g->audio);
        return b->screen;
    default: return 0;
    }
    if (r->target >= SCREEN_TASK) g->settings.task = r->target / SCREEN_TASK;
    g->settings.menu = r->class->screen;
    g->settings.map_x = r->x;
    g->settings.map_y = r->y;
    return next;
}

static void describe(Game *g, char *out, size_t size)
{
    const Map *r = g->screen;
    SDL_snprintf(out, size, "stop=%d walking=%d view=%d,%d case=%d", r->stop + 1, r->walking, r->x, r->y, r->case_open);
}

#define MAP_SCREEN(load) { sizeof(Map), load, unload, mouse, command, NULL, NULL, draw, describe }
const ScreenClass road_screen = MAP_SCREEN(load_road), tree_screen = MAP_SCREEN(load_tree),
                  upper_tree_screen = MAP_SCREEN(load_upper_tree), clouds_screen = MAP_SCREEN(load_clouds);
