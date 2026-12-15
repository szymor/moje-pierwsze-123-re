/* Credits: a page for ten seconds or until a click, docs/re/shell.md. */
#include "screens/screens.h"

enum { PAGE_SECONDS = 10 };

typedef struct {
    Sprite pages;
    int page, seconds;
} Credits;

static bool load(Game *g)
{
    Credits *r = g->screen;
    size_t size, offset = 0;
    Img img = { 0 };
    Uint8 *data = vfs_read_game(g->vfs, "MENUA/AUTORZY.GFX", &size);
    bool ok = data && game_bundle_next(data, size, &offset, &img, NULL) && game_set_background(g, &img) &&
              game_bundle_next(data, size, &offset, NULL, &r->pages);
    img_free(&img);
    SDL_free(data);
    if (ok) audio_music(&g->audio, "TRZY", g->settings.music_volume);
    return ok;
}

static void unload(Game *g) { sprite_free(&((Credits *)g->screen)->pages); }

static void turn(Game *g, Credits *r)
{
    r->seconds = 0;
    if (r->page + 1 >= r->pages.count) {
        game_post(g, COMMAND_NEXT);
        return;
    }
    r->page++;
    game_dissolve(g);
}

static bool mouse(Game *g, MouseCode code, int x, int y)
{
    (void)x, (void)y;
    if (code == MOUSE_DOWN && !g->dissolve) turn(g, g->screen);
    return false;
}

static void second(Game *g)
{
    Credits *r = g->screen;
    if (++r->seconds == PAGE_SECONDS) turn(g, r);
}

static int command(Game *g, int number)
{
    if (number != COMMAND_NEXT) return 0;
    audio_music_stop(&g->audio);
    return g->previous ? g->previous : SCREEN_ROAD;
}

static void draw_scene(Game *g, const SpriteTarget *t)
{
    Credits *r = g->screen;
    if (r->page < r->pages.count) sprite_draw(&r->pages, r->page, t, 0, 0);
}

static void describe(Game *g, char *out, size_t size)
{
    SDL_snprintf(out, size, "page=%d", ((Credits *)g->screen)->page + 1);
}

const ScreenClass credits_screen = { sizeof(Credits), load, unload, mouse, command, second, draw_scene, NULL, describe };
