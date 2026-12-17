/* mp123: the player. */
#include <stdio.h>

#define SDL_MAIN_USE_CALLBACKS
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>

#include "engine/game.h"
#include "player/disc.h"
#include "player/script.h"
#include "player/viewer.h"
#include "player/window.h"

/* After a pause longer than this (a moved window, a sleeping computer) the game does not catch up. */
enum { MOST_LATE_NS = SDL_NS_PER_SECOND / 2 };

typedef struct {
    Viewer *viewer; /* one of these two */
    Game *game;
    Window window;
    Uint64 due;     /* when the next step of the game is due, SDL_GetTicksNS() */
} App;

static bool boxes; /* errors are shown in a box too; a program started by a double click has no terminal */

static SDL_AppResult fail(const char *what)
{
    char *text = NULL;
    SDL_asprintf(&text, "%s: %s", what, SDL_GetError());
    fprintf(stderr, "mp123: %s\n", text ? text : what);
    if (boxes) SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Moje pierwsze 1 2 3", text ? text : what, NULL);
    SDL_free(text);
    return SDL_APP_FAILURE;
}

static void usage(void)
{
    fputs("usage: mp123 [--data DISC] [--goto SCREEN] [--seed N] [--save FOLDER | --no-save] [--script FILE]\n"
          "       mp123 [--data DISC] --view NAME [--background PICTURE] [--shot FILE.bmp [--at SECONDS]]\n"
          "DISC is the disc image (.iso) or a folder with a copy of the disc (or set MP123_DATA).\n"
          "Without it: the image chosen last time, an image next to the program, a disc in a drive, or a dialog.\n"
          "--goto starts at a screen: 7 title, 2 road, 10 task 1. --seed fixes the random numbers.\n"
          "--save says where progress is kept. --script plays from a file, see src/player/script.h;\n"
          "it keeps no progress unless --save is given.\n"
          "Keys: Esc leaves a task, Ctrl+S speech and effects, Ctrl+M music, F11 or Alt+Enter full screen,\n"
          "F10 smooth scaling. A click beside a video or Esc skips it.\n\n"
          "NAME is a picture or an animation, for example ZADANIA/Z01.GFX#0 or SEQ/DZ1L1.SEQ;\n"
          "\"mp123tool img-dump\" and \"sprite-dump\" list them. Speech is played along.\n"
          "--background puts a picture behind the animations.\n"
          "--shot saves the 640x480 frame, --at that many seconds into the animation, and exits\n"
          "without opening a window.\n"
          "Keys: Page Up/Down previous and next, Space plays again, arrows move over large pictures,\n"
          "S smooth scaling, F11 full screen, Esc quit.\n", stderr);
}

static SDL_AppResult open_game(App *app, Vfs *vfs, const char *start, const char *seed, const char *save, bool keep,
                               const char *script)
{
    char *folder = NULL;
    if (save) SDL_asprintf(&folder, "%s/", save);
    else if (keep && !script) folder = SDL_GetPrefPath("mp123", "mp123");
    GameOptions options = {
        .save_folder = folder,
        .seed = seed ? (Uint32)SDL_strtoul(seed, NULL, 10) : (Uint32)SDL_GetPerformanceCounter(),
        .screen = start ? SDL_atoi(start) : SCREEN_TITLE,
        .sound = !script,
    };
    app->game = game_open(vfs, &options);
    SDL_free(folder);
    if (!app->game) return fail("game");
    if (script) return script_run(app->game, script) ? SDL_APP_SUCCESS : SDL_APP_FAILURE;
    if (!window_open(&app->window, "Moje pierwsze 1 2 3")) return fail("window");
    SDL_HideCursor(); /* the game draws its own */
    app->due = SDL_GetTicksNS();
    return SDL_APP_CONTINUE;
}

SDL_AppResult SDL_AppInit(void **state, int argc, char **argv)
{
    const char *data = SDL_getenv("MP123_DATA"), *view = NULL, *back = NULL, *shot = NULL, *at = NULL;
    const char *start = NULL, *seed = NULL, *save = NULL, *script = NULL;
    const struct { const char *name, **value; } options[] = {
        { "--data", &data },   { "--view", &view }, { "--background", &back }, { "--shot", &shot },     { "--at", &at },
        { "--goto", &start }, { "--seed", &seed }, { "--save", &save },       { "--script", &script },
    };
    bool bad = false, keep = true;
    for (int i = 1; i < argc; i++) {
        size_t k = 0;
        while (k < SDL_arraysize(options) && SDL_strcmp(argv[i], options[k].name) != 0) k++;
        if (SDL_strcmp(argv[i], "--no-save") == 0) keep = false;
        else if (k < SDL_arraysize(options) && i + 1 < argc) *options[k].value = argv[++i];
        else bad = true;
    }
    if (bad || ((back || shot || at) && !view)) {
        usage();
        return SDL_APP_FAILURE;
    }
    App *app = SDL_calloc(1, sizeof *app);
    if (!app) return SDL_APP_FAILURE;
    *state = app;
    boxes = !script && !shot;
    if (boxes && !SDL_Init(SDL_INIT_VIDEO)) return fail("video");
    Vfs *vfs = data ? vfs_open(data) : disc_find(boxes, keep);
    if (!vfs && !*SDL_GetError()) return SDL_APP_SUCCESS; /* the dialog was cancelled */
    if (!vfs) return fail(data ? data : "disc");
    if (view) return viewer_open(&app->viewer, vfs, view, back, shot, at);
    return open_game(app, vfs, start, seed, save, keep, script);
}

static SDL_AppResult game_event(App *app, SDL_Event *event)
{
    SDL_ConvertEventToRenderCoordinates(app->window.renderer, event);
    MouseCode code = MOUSE_MOVE;
    float x = event->motion.x, y = event->motion.y;
    switch (event->type) {
    case SDL_EVENT_QUIT: return SDL_APP_SUCCESS;
    case SDL_EVENT_KEY_DOWN:
        if (event->key.repeat) return SDL_APP_CONTINUE;
        if (event->key.key == SDLK_ESCAPE) game_escape(app->game);
        if (event->key.mod & SDL_KMOD_CTRL && event->key.key == SDLK_S) game_switch_effects(app->game);
        if (event->key.mod & SDL_KMOD_CTRL && event->key.key == SDLK_M) game_switch_music(app->game);
        if (event->key.mod & SDL_KMOD_ALT && event->key.key == SDLK_RETURN) window_fullscreen(&app->window);
        if (event->key.key == SDLK_F10) window_smooth(&app->window);
        if (event->key.key == SDLK_F11) window_fullscreen(&app->window);
        return SDL_APP_CONTINUE;
    case SDL_EVENT_MOUSE_MOTION: break;
    case SDL_EVENT_MOUSE_BUTTON_DOWN:
    case SDL_EVENT_MOUSE_BUTTON_UP: {
        bool left = event->button.button == SDL_BUTTON_LEFT, down = event->button.down;
        if (!left && event->button.button != SDL_BUTTON_RIGHT) return SDL_APP_CONTINUE;
        x = event->button.x;
        y = event->button.y;
        code = left ? (down ? MOUSE_DOWN : MOUSE_UP) : down ? MOUSE_RIGHT_DOWN : MOUSE_RIGHT_UP;
        break;
    }
    default: return SDL_APP_CONTINUE;
    }
    game_mouse(app->game, code, (int)SDL_floorf(x), (int)SDL_floorf(y));
    return SDL_APP_CONTINUE;
}

SDL_AppResult SDL_AppEvent(void *state, SDL_Event *event)
{
    App *app = state;
    return app->viewer ? viewer_event(app->viewer, event) : game_event(app, event);
}

SDL_AppResult SDL_AppIterate(void *state)
{
    static Uint16 frame[SCREEN_PIXELS];
    App *app = state;
    if (app->viewer) {
        viewer_step(app->viewer);
        return SDL_APP_CONTINUE;
    }
    Uint64 now = SDL_GetTicksNS();
    if (now > app->due + MOST_LATE_NS) app->due = now;
    for (; app->due <= now; app->due += SDL_NS_PER_SECOND / GAME_FPS) game_step(app->game);
    if (app->game->quit) return SDL_APP_SUCCESS;
    game_output(app->game, frame);
    window_show(&app->window, frame);
    return SDL_APP_CONTINUE;
}

void SDL_AppQuit(void *state, SDL_AppResult result)
{
    (void)result;
    App *app = state;
    if (!app) return;
    viewer_close(app->viewer);
    game_close(app->game);
    window_close(&app->window);
    SDL_free(app);
}
