/* The title picture. The videos before it come with M6. docs/re/shell.md, "Videos and title". */
#include "screens/screens.h"

enum { TITLE_PICTURE = 338 };

static bool load(Game *g)
{
    const Uint8 *data;
    size_t size;
    Img img;
    if (!game_resource(g, "IMAGE", TITLE_PICTURE, &data, &size) || !img_load(&img, data, size)) return false;
    bool ok = game_set_background(g, &img);
    img_free(&img);
    audio_play(&g->audio, "TYTUL", VOLUME_FULL);
    return ok;
}

static bool mouse(Game *g, MouseCode code, int x, int y)
{
    (void)x, (void)y;
    if (code == MOUSE_DOWN) game_post(g, COMMAND_NEXT);
    return false;
}

static int command(Game *g, int number)
{
    (void)g;
    return number == COMMAND_NEXT ? SCREEN_ROAD : 0;
}

static void draw(Game *g, const SpriteTarget *t)
{
    (void)t;
    if (!audio_playing(&g->audio)) game_post(g, COMMAND_NEXT);
}

const ScreenClass title_screen = { .size = 1, .load = load, .mouse = mouse, .command = command, .draw = draw };
