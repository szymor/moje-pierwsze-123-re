/* The game: one step per frame, no waiting and no clock of its own, so the same input always gives the
 * same frames. docs/re/shell.md. */
#ifndef MP123_ENGINE_GAME_H
#define MP123_ENGINE_GAME_H

#include "engine/audio.h"
#include "engine/button.h"
#include "engine/screen_size.h"
#include "engine/video.h"
#include "formats/img.h"
#include "formats/pe.h"
#include "formats/res.h"
#include "formats/sprite.h"
#include "vfs/vfs.h"

/* The original moves some things by a fixed amount per drawn frame and draws as fast as it can.
 * The port draws 60 times a second (plan, R12). */
enum { GAME_FPS = 60, VOLUME_FULL = 100 };

enum { SCREEN_QUIT = -1, SCREEN_TRAIN = 1, SCREEN_ROAD, SCREEN_TREE, SCREEN_UPPER_TREE, SCREEN_CLOUDS, SCREEN_CREDITS,
       SCREEN_TITLE, SCREEN_TASK = 10 /* times the task's number */ };

enum { COMMAND_REDRAW = 0x6D, COMMAND_NEXT = 0x6E, COMMAND_SKIP = -1 /* the port's: Esc during the videos */ };

typedef enum { PROGRESS_NEVER, PROGRESS_OPENED, PROGRESS_FINISHED } Progress;

enum { TASKS = 24, MAX_BUTTONS = 10, SUITCASE_PLACES = 5 };

/* MP123.CFG, in the order of the file (docs/formats/res.md). */
typedef struct {
    Sint32 drive, effects, music, unused, music_volume, button_volume, intro;
    Sint32 menu, task, map_x, map_y; /* where to go back to */
} Settings;

/* WALIZKA.SET: places to jump to. */
typedef struct {
    Sint32 screen, task, x, y;
} Bookmark;

typedef struct Game Game;

typedef struct {
    size_t size; /* of the screen's own data, game->screen, zeroed before load */
    bool (*load)(Game *g);
    void (*unload)(Game *g);
    /* True if the pointer is over something active. Buttons are the screen's business: game_buttons(). */
    bool (*mouse)(Game *g, MouseCode code, int x, int y);
    /* Returns the next screen, or 0 to stay. */
    int (*command)(Game *g, int command);
    void (*second)(Game *g);
    /* The still scene, only called for a full redraw. */
    void (*draw_scene)(Game *g, const SpriteTarget *t);
    /* What goes over the buttons, every frame. */
    void (*draw)(Game *g, const SpriteTarget *t);
    void (*describe)(Game *g, char *out, size_t size);
} ScreenClass;

struct Game {
    Vfs *vfs;
    Uint8 *exe;
    PeResource *resources;
    int resource_count;
    Audio audio;
    Cursor cursor_active, cursor_idle;
    Settings settings;
    Sint32 progress[TASKS];
    Bookmark suitcase[SUITCASE_PLACES];
    char *save_folder; /* with a separator at the end; NULL keeps nothing */
    Uint32 random;

    int previous, current;
    const ScreenClass *class;
    void *screen;
    Button buttons[MAX_BUTTONS];
    int button_count;
    int next;          /* screen to open when the music has faded, 0 if none */
    bool quit;

    int queue[16], queued;
    bool redraw;       /* this frame is drawn anew; animations stand still and nothing counts as done */
    int seconds;       /* steps towards the next second */
    Uint64 steps;

    int dissolve;      /* 0, or 1 + the dissolve's t */
    int mask_number;
    Img mask;

    Video *video;      /* lies over the picture, as the original's was a window of its own */
    int video_x, video_y, video_steps;

    int mouse_x, mouse_y;
    bool mouse_active;

    Uint16 background[SCREEN_PIXELS], scene[SCREEN_PIXELS], frame[SCREEN_PIXELS], target[SCREEN_PIXELS];
};

typedef struct {
    const char *save_folder; /* NULL: start fresh and keep nothing */
    Uint32 seed;
    int screen;              /* first screen; a task sets the way back too */
    bool sound;
} GameOptions;

/* NULL on failure, with the reason in SDL_GetError(). The game takes over the disc. */
Game *game_open(Vfs *vfs, const GameOptions *options);
void game_close(Game *g); /* writes the settings and the progress */
void game_step(Game *g);
void game_mouse(Game *g, MouseCode code, int x, int y);
void game_escape(Game *g);
void game_switch_effects(Game *g);
void game_switch_music(Game *g);
/* The frame with the pointer, RGB565. */
void game_output(const Game *g, Uint16 *out);
void game_describe(Game *g, char *out, size_t size);

/* For the screens. */
void game_post(Game *g, int command);
int game_random(Game *g); /* 0..32767, the original's rand() */
bool game_buttons(Game *g, MouseCode code, int x, int y);
Button *game_add_button(Game *g, int command, const char *sound);
void game_say_button(Game *g, const Button *b);
bool game_resource(Game *g, const char *type, int id, const Uint8 **data, size_t *size);
/* The next part of a bundle. Exactly one of the two is wanted. */
bool game_bundle_next(const Uint8 *data, size_t size, size_t *offset, Img *img, Sprite *sprite);
bool game_set_background(Game *g, const Img *img);
bool game_is_map(int screen);
int game_packed(const Game *g); /* valid bookmarks in the suitcase */
void game_dissolve(Game *g);    /* from what is shown now to the scene as it is now */
bool game_video(Game *g, const char *name, int x, int y); /* WSTEP/name.AVI with its sound */
bool game_video_ended(const Game *g);
bool game_on_video(const Game *g, int x, int y);
void game_end_video(Game *g);
void game_say_task(Game *g, int task); /* what is said on arriving at a task */

#endif
