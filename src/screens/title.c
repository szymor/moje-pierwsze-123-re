/* The videos, then the title picture. docs/re/shell.md, "Videos and title". */
#include "screens/screens.h"

enum { PICTURE_PLAIN = 390, PICTURE_FRAME = 391, PICTURE_TITLE = 338, TICK = GAME_FPS / 4 };

typedef enum { PART_LOGO, PART_SONG, PART_INTRO, PART_TITLE } Part;

typedef struct {
    Part part;
    int steps; /* towards the next tick of the timer, 250 ms */
} Title;

static const struct {
    int picture, x, y;
    const char *video;
} PARTS[] = {
    [PART_LOGO] = { PICTURE_PLAIN, 120, 90, "LOGO" },
    [PART_SONG] = { PICTURE_FRAME, 120, 90, "PIOSENKA" },
    [PART_INTRO] = { PICTURE_PLAIN, 0, 0, "WSTEP" },
    [PART_TITLE] = { PICTURE_TITLE, 0, 0, NULL },
};

/* The long intro comes on the first run only. A video that does not open is left out. */
static bool show(Game *g, Part part)
{
    Title *s = g->screen;
    const Uint8 *data;
    size_t size;
    Img img;
    game_end_video(g);
    for (;; part++) {
        if (part == PART_INTRO && !g->settings.intro) continue;
        if (part == PART_TITLE || game_video(g, PARTS[part].video, PARTS[part].x, PARTS[part].y)) break;
    }
    s->part = part;
    if (!game_resource(g, "IMAGE", PARTS[part].picture, &data, &size) || !img_load(&img, data, size)) return false;
    bool ok = game_set_background(g, &img);
    img_free(&img);
    if (part == PART_TITLE) {
        game_dissolve(g);
        audio_play(&g->audio, "TYTUL", VOLUME_FULL);
    }
    game_post(g, COMMAND_REDRAW);
    return ok;
}

static bool load(Game *g) { return show(g, PART_LOGO); }

static void unload(Game *g) { g->settings.intro = 0; }

/* Skipping the long intro skips the title too (0x42f550). */
static void skip(Game *g)
{
    const Title *s = g->screen;
    if (s->part >= PART_INTRO || !show(g, s->part + 1)) game_post(g, COMMAND_NEXT);
}

/* The original's videos are windows that keep clicks to themselves, so only one beside them skips. */
static bool mouse(Game *g, MouseCode code, int x, int y)
{
    if (code == MOUSE_DOWN && !game_on_video(g, x, y)) skip(g);
    return false;
}

static int command(Game *g, int number)
{
    if (number == COMMAND_SKIP) skip(g);
    return number == COMMAND_NEXT ? SCREEN_ROAD : 0;
}

static void draw(Game *g, const SpriteTarget *t)
{
    Title *s = g->screen;
    (void)t;
    if (++s->steps < TICK) return;
    s->steps = 0;
    if (s->part == PART_TITLE ? audio_playing(&g->audio) : !game_video_ended(g)) return;
    if (s->part == PART_TITLE || !show(g, s->part + 1)) game_post(g, COMMAND_NEXT);
}

static void describe(Game *g, char *out, size_t size)
{
    const Title *s = g->screen;
    SDL_snprintf(out, size, "part=%d", (int)s->part);
}

const ScreenClass title_screen = {
    .size = sizeof(Title), .load = load, .unload = unload, .mouse = mouse, .command = command,
    .draw = draw, .describe = describe,
};
