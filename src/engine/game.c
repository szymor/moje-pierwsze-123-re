#include "engine/game.h"

#include "screens/screens.h"
#include "util/bytes.h"

enum { RESOURCE_CURSOR = 1, RESOURCE_CURSOR_GROUP = 12, POINTER_ACTIVE = 122, POINTER_IDLE = 126, MASKS = 13,
       DISSOLVE_END = 0x107 };

static const ScreenClass *class_of(int screen)
{
    switch (screen) {
    case SCREEN_TITLE: return &title_screen;
    case SCREEN_TRAIN: return &train_screen;
    case SCREEN_ROAD: return &road_screen;
    case SCREEN_TREE: return &tree_screen;
    case SCREEN_UPPER_TREE: return &upper_tree_screen;
    case SCREEN_CLOUDS: return &clouds_screen;
    case SCREEN_CREDITS: return &credits_screen;
    case SCREEN_TASK: return &z01_screen;
    case 2 * SCREEN_TASK: return &z02_screen;
    case 3 * SCREEN_TASK: return &z03_screen;
    case 4 * SCREEN_TASK: return &z04_screen;
    case 5 * SCREEN_TASK: return &z05_screen;
    case 6 * SCREEN_TASK: return &z06_screen;
    case 7 * SCREEN_TASK: return &z07_screen;
    case 8 * SCREEN_TASK: return &z08_screen;
    case 9 * SCREEN_TASK: return &z09_screen;
    case 10 * SCREEN_TASK: return &z10_screen;
    case 11 * SCREEN_TASK: return &z11_screen;
    case 12 * SCREEN_TASK: return &z12_screen;
    case 13 * SCREEN_TASK: return &z13_screen;
    case 14 * SCREEN_TASK: return &z14_screen;
    case 15 * SCREEN_TASK: return &z15_screen;
    case 16 * SCREEN_TASK: return &z16_screen;
    case 17 * SCREEN_TASK: return &z17_screen;
    case 18 * SCREEN_TASK: return &z18_screen;
    case 19 * SCREEN_TASK: return &z19_screen;
    case 20 * SCREEN_TASK: return &z20_screen;
    case 21 * SCREEN_TASK:
    case 22 * SCREEN_TASK: return &z21_screen;
    case 23 * SCREEN_TASK: return &z23_screen;
    case 24 * SCREEN_TASK: return &z24_screen;
    default: return NULL;
    }
}

int game_random(Game *g)
{
    g->random = g->random * 214013 + 2531011;
    return (int)(g->random >> 16 & 0x7FFF);
}

void game_post(Game *g, int command)
{
    if (g->queued < (int)SDL_arraysize(g->queue)) g->queue[g->queued++] = command;
}

bool game_resource(Game *g, const char *type, int id, const Uint8 **data, size_t *size)
{
    for (int i = 0; i < g->resource_count; i++) {
        const PeResource *r = &g->resources[i];
        if (r->id != id || SDL_strcmp(r->type, type) != 0) continue;
        *data = r->data;
        *size = r->size;
        return true;
    }
    return SDL_SetError("no resource %s %d", type, id);
}

bool game_bundle_next(const Uint8 *data, size_t size, size_t *offset, Img *img, Sprite *sprite)
{
    Chunk chunk;
    if (!chunk_next(data, size, offset, &chunk)) return SDL_SetError("bundle too short");
    if ((chunk.kind == CHUNK_IMG) != (img != NULL)) return SDL_SetError("unexpected part in a bundle");
    return img ? img_load(img, chunk.data, chunk.size) : sprite_load(sprite, chunk.data, chunk.size);
}

bool game_set_background(Game *g, const Img *img)
{
    if (img->bpp != 16 || img->width != SCREEN_W || img->height != SCREEN_H)
        return SDL_SetError("background of the wrong size");
    for (size_t i = 0; i < SCREEN_PIXELS; i++) g->background[i] = rd16(img->pixels + 2 * i);
    return true;
}

/* Buttons */

Button *game_add_button(Game *g, int command, const char *sound)
{
    const Uint8 *data;
    size_t size;
    if (g->button_count == MAX_BUTTONS) return NULL;
    Button *b = &g->buttons[g->button_count];
    if (!game_resource(g, "ANISPRITE", command, &data, &size) || !sprite_load(&b->sprite, data, size)) return NULL;
    b->command = command;
    b->sound = sound;
    button_set(b, BUTTON_NORMAL);
    g->button_count++;
    return b;
}

void game_say_button(Game *g, const Button *b)
{
    audio_play(&g->audio, b->sound ? b->sound : "KLIK", b->sound ? g->settings.button_volume : VOLUME_FULL);
}

bool game_buttons(Game *g, MouseCode code, int x, int y)
{
    bool active = false;
    if (code == MOUSE_DOUBLE) code = MOUSE_DOWN;
    for (int i = 0; i < g->button_count; i++) {
        Button *b = &g->buttons[i];
        bool entered = b->state == BUTTON_NORMAL;
        ButtonEvent event = button_mouse(b, code, x, y);
        if (event == BUTTON_MISSED) continue;
        active = true;
        if (entered) game_say_button(g, b);
        else if (event == BUTTON_CLICKED) audio_play(&g->audio, "KLIK2", VOLUME_FULL);
        if (event == BUTTON_CLICKED) game_post(g, b->command);
    }
    return active;
}

void game_say_task(Game *g, int task)
{
    char name[16];
    Sint32 progress = g->progress[task - 1];
    if (progress == PROGRESS_NEVER) {
        SDL_snprintf(name, sizeof name, "DLZ%d", task == TASKS ? task + 1 : task);
        audio_play(&g->audio, name, VOLUME_FULL);
    } else {
        audio_play(&g->audio, progress == PROGRESS_OPENED && task <= 20 ? "KIKIG3_P" : "KIKIG2_P", VOLUME_FULL);
    }
}

/* Drawing */

static void compose(Game *g, Uint16 *out)
{
    size_t bytes = sizeof g->scene;
    if (g->redraw) {
        SpriteTarget still = { g->scene, g->background, SCREEN_W, SCREEN_H, FAULT_NONE, false };
        SDL_memcpy(g->scene, g->background, bytes);
        if (g->class->draw_scene) g->class->draw_scene(g, &still);
    }
    SpriteTarget t = { out, g->scene, SCREEN_W, SCREEN_H, FAULT_NONE, false };
    SDL_memcpy(out, g->scene, bytes);
    for (int i = 0; i < g->button_count; i++) button_draw(&g->buttons[i], &t);
    if (g->class->draw) g->class->draw(g, &t);
}

/* From the old frame through white to the new one, docs/re/display.md. */
void game_dissolve(Game *g)
{
    char path[24];
    size_t size;
    img_free(&g->mask);
    SDL_snprintf(path, sizeof path, "IMG/%d.IMG", g->mask_number + 1);
    g->mask_number = (g->mask_number + 1) % MASKS;
    Uint8 *data = vfs_read_game(g->vfs, path, &size);
    bool ok = data && img_load(&g->mask, data, size) && g->mask.bpp == 8 && g->mask.width == SCREEN_W &&
              g->mask.height == SCREEN_H;
    SDL_free(data);
    g->redraw = true;
    compose(g, g->target);
    if (ok) {
        g->dissolve = 1;
        return;
    }
    SDL_Log("%s: %s", path, SDL_GetError());
    SDL_memcpy(g->frame, g->target, sizeof g->frame);
}

static void step_dissolve(Game *g)
{
    int t = g->dissolve - 1;
    for (size_t i = 0; i < SCREEN_PIXELS; i++) {
        int v = g->mask.pixels[i];
        if (v == t) g->frame[i] = 0xFFFF;
        if (v == t - 8) g->frame[i] = g->target[i];
    }
    g->dissolve = t + 4 > DISSOLVE_END ? 0 : t + 5;
    if (!g->dissolve) game_post(g, COMMAND_REDRAW);
}

/* Videos */

bool game_video(Game *g, const char *name, int x, int y)
{
    char path[32];
    game_end_video(g);
    SDL_snprintf(path, sizeof path, "WSTEP/%s.AVI", name);
    g->video = video_open(g->vfs, path);
    if (!g->video) {
        SDL_Log("%s: %s", path, SDL_GetError());
        return false;
    }
    const Avi *avi = video_avi(g->video);
    g->video_x = x;
    g->video_y = y;
    g->video_steps = 0;
    audio_play_samples(&g->audio, name, &avi->sound, avi->samples, avi->bytes);
    return true;
}

static int video_position(const Game *g)
{
    const Avi *avi = video_avi(g->video);
    return (int)SDL_min((Uint64)g->video_steps * avi->rate / ((Uint64)avi->scale * GAME_FPS), (Uint64)avi->frames);
}

bool game_video_ended(const Game *g) { return !g->video || video_position(g) >= video_avi(g->video)->frames; }

bool game_on_video(const Game *g, int x, int y)
{
    if (!g->video) return false;
    x -= g->video_x;
    y -= g->video_y;
    return x >= 0 && y >= 0 && x < video_avi(g->video)->width && y < video_avi(g->video)->height;
}

void game_end_video(Game *g)
{
    if (!g->video) return;
    video_close(g->video);
    g->video = NULL;
    audio_stop(&g->audio);
    SDL_memcpy(g->frame, g->scene, sizeof g->frame);
}

/* The sound is the clock. If the game was held up, the picture catches up with it. */
static void step_video(Game *g)
{
    enum { MOST_BEHIND = GAME_FPS / 10 };
    int heard = audio_heard(&g->audio);
    if (heard > g->video_steps + MOST_BEHIND) g->video_steps = heard;
    video_seek(g->video, video_position(g));
    video_draw(g->video, g->frame, SCREEN_W, SCREEN_H, g->video_x, g->video_y);
    g->video_steps++;
}

/* Changing screens */

static void leave_screen(Game *g)
{
    game_end_video(g);
    if (g->class && g->class->unload) g->class->unload(g);
    for (int i = 0; i < g->button_count; i++) sprite_free(&g->buttons[i].sprite);
    SDL_zeroa(g->buttons);
    g->button_count = g->queued = 0;
    SDL_free(g->screen);
    g->screen = NULL;
    g->class = NULL;
    audio_stop(&g->audio);
}

static bool enter_screen(Game *g, int screen)
{
    leave_screen(g);
    g->previous = g->current;
    if (screen == SCREEN_QUIT) {
        g->quit = true;
        return true;
    }
    if (!class_of(screen)) {
        /* Not written yet: behave as if the child had come straight back from there. */
        SDL_Log("screen %d comes with a later milestone", screen);
        g->previous = screen;
        screen = SDL_clamp(g->settings.menu, SCREEN_TRAIN, SCREEN_CLOUDS);
    }
    g->current = screen;
    const ScreenClass *class = class_of(screen);
    g->class = class;
    g->screen = SDL_calloc(1, class->size);
    g->seconds = 0;
    g->mouse_active = false;
    if (!g->screen || !class->load(g)) return false;
    if (screen == SCREEN_TITLE) g->redraw = true; /* the only one that opens at once */
    else game_dissolve(g);
    return true;
}

static void open_next(Game *g)
{
    int screen = g->next;
    g->next = 0;
    if (enter_screen(g, screen)) return;
    SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "screen %d: %s", screen, SDL_GetError());
    g->quit = true;
}

int game_packed(const Game *g)
{
    int n = 0;
    while (n < SUITCASE_PLACES && game_is_map(g->suitcase[n].screen) && g->suitcase[n].task >= 1 &&
           g->suitcase[n].task <= TASKS)
        n++;
    return n;
}

bool game_is_map(int screen) { return screen >= SCREEN_ROAD && screen <= SCREEN_CLOUDS; }

static void handle_commands(Game *g)
{
    while (g->queued && !g->next) {
        int command = g->queue[0];
        g->queued--;
        SDL_memmove(g->queue, g->queue + 1, (size_t)g->queued * sizeof *g->queue);
        if (command == COMMAND_REDRAW) {
            g->redraw = true;
            continue;
        }
        g->next = g->class->command ? g->class->command(g, command) : 0;
        if (g->next && !game_is_map(g->next)) audio_music_stop(&g->audio);
    }
}

void game_step(Game *g)
{
    if (g->quit) return;
    g->steps++;
    audio_step(&g->audio);
    if (audio_fading(&g->audio)) return;
    if (!g->next) {
        if (++g->seconds == GAME_FPS) {
            g->seconds = 0;
            if (g->class->second) g->class->second(g);
        }
        handle_commands(g);
        if (audio_fading(&g->audio)) return;
    }
    if (g->next) {
        open_next(g);
        return;
    }
    if (g->dissolve) {
        step_dissolve(g);
        return;
    }
    compose(g, g->frame);
    g->redraw = false;
    if (g->video) step_video(g);
}

void game_mouse(Game *g, MouseCode code, int x, int y)
{
    g->mouse_x = x;
    g->mouse_y = y;
    if (g->quit || g->next) return;
    g->mouse_active = g->class->mouse ? g->class->mouse(g, code, x, y) : game_buttons(g, code, x, y);
}

void game_escape(Game *g)
{
    if (g->quit || g->next) return;
    if (g->current == SCREEN_TITLE) game_post(g, COMMAND_SKIP);
    if (g->current < SCREEN_TASK) return;
    g->next = SDL_clamp(g->settings.menu, SCREEN_TRAIN, SCREEN_CLOUDS);
}

/* Only what starts later is silent or heard (0x457040). */
void game_switch_effects(Game *g)
{
    g->settings.effects = !g->settings.effects;
    g->audio.effects_on = g->settings.effects != 0;
}

void game_switch_music(Game *g)
{
    g->settings.music = !g->settings.music;
    audio_switch_music(&g->audio, g->settings.music != 0);
}

static void draw_pointer(const Cursor *c, int x, int y, Uint16 *out)
{
    for (int row = 0; row < c->h; row++) {
        for (int col = 0; col < c->w; col++) {
            const Uint8 *p = c->rgba + 4 * (row * c->w + col);
            int sx = x - c->hot_x + col, sy = y - c->hot_y + row;
            if (p[3] && sx >= 0 && sy >= 0 && sx < SCREEN_W && sy < SCREEN_H)
                out[sy * SCREEN_W + sx] = (Uint16)(p[0] >> 3 << 11 | p[1] >> 2 << 5 | p[2] >> 3);
        }
    }
}

void game_output(const Game *g, Uint16 *out)
{
    SDL_memcpy(out, g->frame, sizeof g->frame);
    if (!g->dissolve) draw_pointer(g->mouse_active ? &g->cursor_active : &g->cursor_idle, g->mouse_x, g->mouse_y, out);
}

void game_describe(Game *g, char *out, size_t size)
{
    static const char letters[] = "nhp-dl";
    char own[128] = "", buttons[MAX_BUTTONS + 1] = "";
    if (g->class && g->class->describe) g->class->describe(g, own, sizeof own);
    for (int i = 0; i < g->button_count; i++) buttons[i] = letters[g->buttons[i].state];
    SDL_snprintf(out, size, "screen=%d %s buttons=%s sound=%s music=%s dissolve=%d", g->quit ? SCREEN_QUIT : g->current,
                 own, buttons, g->audio.name, g->audio.music_name, g->dissolve != 0);
}

/* Settings and progress: the original's files, byte for byte. */

static void read_words(Game *g, const char *name, Sint32 *out, size_t count)
{
    size_t size = 0;
    char *path = NULL;
    Uint8 *data = NULL;
    if (g->save_folder && SDL_asprintf(&path, "%s%s", g->save_folder, name) > 0) data = SDL_LoadFile(path, &size);
    if (!data || size != 4 * count) {
        SDL_free(data);
        data = vfs_read_game(g->vfs, name, &size);
    }
    for (size_t i = 0; data && size == 4 * count && i < count; i++) out[i] = (Sint32)rd32(data + 4 * i);
    SDL_free(data);
    SDL_free(path);
}

static void write_words(Game *g, const char *name, const Sint32 *in, size_t count)
{
    Uint8 data[4 * TASKS];
    char *path = NULL;
    for (size_t i = 0; i < 4 * count; i++) data[i] = (Uint8)((Uint32)in[i / 4] >> 8 * (i % 4));
    if (!g->save_folder || SDL_asprintf(&path, "%s%s", g->save_folder, name) < 0) return;
    if (!SDL_SaveFile(path, data, 4 * count)) SDL_Log("%s: %s", path, SDL_GetError());
    SDL_free(path);
}

enum { SETTINGS_WORDS = sizeof(Settings) / sizeof(Sint32),
       SUITCASE_WORDS = SUITCASE_PLACES * (sizeof(Bookmark) / sizeof(Sint32)) };

static bool load_pointer(Game *g, int group, Cursor *out)
{
    for (int i = 0; i < g->resource_count; i++) {
        const PeResource *r = &g->resources[i];
        if (r->type_id != RESOURCE_CURSOR_GROUP || r->id != group || r->size < 20) continue;
        int id = rd16(r->data + 18);
        for (int k = 0; k < g->resource_count; k++)
            if (g->resources[k].type_id == RESOURCE_CURSOR && g->resources[k].id == id)
                return cursor_load(out, g->resources[k].data, g->resources[k].size);
    }
    return SDL_SetError("no pointer %d", group);
}

static bool start(Game *g, const GameOptions *o)
{
    size_t size;
    g->exe = vfs_read_game(g->vfs, "MP123.EXE", &size);
    g->resources = g->exe ? pe_resources(g->exe, size, &g->resource_count) : NULL;
    if (!g->resources || !load_pointer(g, POINTER_ACTIVE, &g->cursor_active) ||
        !load_pointer(g, POINTER_IDLE, &g->cursor_idle))
        return false;
    if (o->save_folder && !(g->save_folder = SDL_strdup(o->save_folder))) return false;
    g->settings = (Settings){ .effects = 1, .music = 1, .music_volume = 95, .button_volume = 90 };
    read_words(g, "MP123.CFG", (Sint32 *)&g->settings, SETTINGS_WORDS);
    read_words(g, "ZADANIA.CFG", g->progress, TASKS);
    read_words(g, "WALIZKA.SET", (Sint32 *)g->suitcase, SUITCASE_WORDS);
    g->settings.menu = SCREEN_TRAIN;
    g->settings.task = 0;
    g->random = o->seed;
    audio_open(&g->audio, g->vfs, o->sound);
    g->audio.effects_on = g->settings.effects != 0;
    g->audio.music_on = g->settings.music != 0;
    if (o->screen >= SCREEN_TASK) {
        g->settings.menu = SCREEN_ROAD;
        g->settings.task = o->screen / SCREEN_TASK;
    }
    if (!class_of(o->screen)) return SDL_SetError("screen %d comes with a later milestone", o->screen);
    return enter_screen(g, o->screen);
}

Game *game_open(Vfs *vfs, const GameOptions *options)
{
    Game *g = SDL_calloc(1, sizeof *g);
    if (g) g->vfs = vfs;
    else vfs_close(vfs);
    if (g && !start(g, options)) {
        SDL_free(g->save_folder); /* nothing happened that is worth keeping */
        g->save_folder = NULL;
        game_close(g);
        return NULL;
    }
    return g;
}

void game_close(Game *g)
{
    if (!g) return;
    leave_screen(g);
    write_words(g, "MP123.CFG", (const Sint32 *)&g->settings, SETTINGS_WORDS);
    write_words(g, "ZADANIA.CFG", g->progress, TASKS);
    write_words(g, "WALIZKA.SET", (const Sint32 *)g->suitcase, SUITCASE_WORDS);
    audio_close(&g->audio);
    img_free(&g->mask);
    SDL_free(g->cursor_active.rgba);
    SDL_free(g->cursor_idle.rgba);
    SDL_free(g->resources);
    SDL_free(g->exe);
    SDL_free(g->save_folder);
    vfs_close(g->vfs);
    SDL_free(g);
}
