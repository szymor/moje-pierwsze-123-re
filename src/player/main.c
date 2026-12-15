/* mp123: the player. So far only the viewer for pictures and animations exists. */
#include <stdio.h>

#define SDL_MAIN_USE_CALLBACKS
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>

#include "formats/chunk.h"
#include "formats/img.h"
#include "formats/pe.h"
#include "formats/sprite.h"
#include "util/bytes.h"
#include "vfs/vfs.h"

enum { SCREEN_W = 640, SCREEN_H = 480, PAN_STEP = 32, MAX_ITEMS = 2048 };

typedef struct {
    char path[64];   /* file on the disc */
    int index;       /* chunk number, or resource id in the EXE */
    char type[16];   /* resource type, or empty */
    bool sprite;
} Item;

typedef struct {
    Vfs *vfs;
    Item items[MAX_ITEMS];
    int count, current;
    Img img;         /* the picture, or the background of an animation */
    bool animated;
    Sprite sprite;
    bool playing;
    int pan_x, pan_y;

    SDL_AudioStream *audio;  /* NULL if there is no sound device */
    Uint8 *sound;            /* the WAV that goes with the animation, or NULL */
    Uint32 sound_bytes;
    SDL_AudioSpec sound_spec;
    Uint64 start;            /* when the animation started, for the time without sound */

    Uint16 scene[SCREEN_W * SCREEN_H]; /* RGB565, the format the art is stored in */
    Uint16 frame[SCREEN_W * SCREEN_H];
    SDL_Window *window;
    SDL_Renderer *renderer;
    SDL_Texture *texture;
    bool smooth;
} App;

static bool has_suffix(const char *path, const char *suffix)
{
    const char *dot = SDL_strrchr(path, '.');
    return dot && SDL_strcasecmp(dot, suffix) == 0;
}

static void label_of(const Item *p, char *out, size_t capacity)
{
    if (p->type[0]) SDL_snprintf(out, capacity, "%s:%s/%d", p->path, p->type, p->index);
    else if (has_suffix(p->path, ".SEQ")) SDL_strlcpy(out, p->path, capacity);
    else SDL_snprintf(out, capacity, "%s#%d", p->path, p->index);
}

static void add_item(App *app, const char *path, int index, const char *type, bool sprite)
{
    if (app->count == MAX_ITEMS) return;
    Item *p = &app->items[app->count++];
    SDL_strlcpy(p->path, path, sizeof p->path);
    SDL_strlcpy(p->type, type, sizeof p->type);
    p->index = index;
    p->sprite = sprite;
}

static void list_items(App *app)
{
    for (int i = 0; i < vfs_count(app->vfs); i++) {
        const char *path = vfs_path(app->vfs, i);
        if (has_suffix(path, ".SEQ")) add_item(app, path, 0, "", true);
        if (!has_suffix(path, ".IMG") && !has_suffix(path, ".GFX")) continue;
        size_t size, offset = 0;
        Uint8 *data = vfs_read(app->vfs, path, &size);
        Chunk chunk;
        for (int n = 0; data && chunk_next(data, size, &offset, &chunk); n++)
            add_item(app, path, n, "", chunk.kind != CHUNK_IMG);
        SDL_free(data);
    }
    size_t size;
    int count = 0;
    Uint8 *exe = vfs_read(app->vfs, "SETUP/MP123.EXE", &size);
    PeResource *res = exe ? pe_resources(exe, size, &count) : NULL;
    for (int i = 0; i < count; i++) {
        bool sprite = SDL_strcmp(res[i].type, "ANISPRITE") == 0;
        if (sprite || SDL_strcmp(res[i].type, "IMAGE") == 0)
            add_item(app, "SETUP/MP123.EXE", res[i].id, res[i].type, sprite);
    }
    SDL_free(res);
    SDL_free(exe);
}

static int find_item(const App *app, const char *name)
{
    for (int i = 0; i < app->count; i++) {
        char label[96];
        label_of(&app->items[i], label, sizeof label);
        if (SDL_strcasecmp(name, label) == 0) return i;
    }
    SDL_SetError("no such picture or animation");
    return -1;
}

/* Load the item as a picture or an animation, whichever it is. */
static bool read_item(App *app, const Item *p, Img *img, Sprite *sprite)
{
    size_t size;
    Uint8 *data = vfs_read(app->vfs, p->path, &size);
    if (!data) return false;
    bool found = false, ok = false;
    if (p->type[0]) {
        int count = 0;
        PeResource *res = pe_resources(data, size, &count);
        for (int i = 0; i < count && !found; i++) {
            found = SDL_strcmp(res[i].type, p->type) == 0 && res[i].id == p->index;
            if (!found) continue;
            ok = p->sprite ? sprite_load(sprite, res[i].data, res[i].size) : img_load(img, res[i].data, res[i].size);
        }
        SDL_free(res);
    } else if (has_suffix(p->path, ".SEQ")) {
        ok = sprite_load(sprite, data, size);
    } else {
        Chunk chunk;
        size_t offset = 0;
        for (int n = 0; !found && chunk_next(data, size, &offset, &chunk); n++) {
            found = n == p->index;
            if (!found) continue;
            ok = p->sprite ? sprite_load(sprite, chunk.data, chunk.size) : img_load(img, chunk.data, chunk.size);
        }
    }
    SDL_free(data);
    return ok;
}

/* Speech has the same name as its animation: SEQ/DZ1L1.SEQ and WAV/DZ1L1.WAV. */
static void load_sound(App *app, const Item *p)
{
    SDL_free(app->sound);
    app->sound = NULL;
    if (!has_suffix(p->path, ".SEQ")) return;
    const char *slash = SDL_strrchr(p->path, '/');
    char name[96];
    SDL_snprintf(name, sizeof name, "WAV/%s", slash ? slash + 1 : p->path);
    SDL_strlcpy(SDL_strrchr(name, '.'), ".WAV", 5);
    size_t size;
    Uint8 *wav = vfs_read_game(app->vfs, name, &size);
    if (wav && !SDL_LoadWAV_IO(SDL_IOFromConstMem(wav, size), true, &app->sound_spec, &app->sound, &app->sound_bytes))
        app->sound = NULL;
    SDL_free(wav);
}

static void start_animation(App *app)
{
    app->playing = true;
    app->start = SDL_GetTicks();
    if (!app->audio) return;
    SDL_ClearAudioStream(app->audio);
    if (!app->sound) return;
    SDL_SetAudioStreamFormat(app->audio, &app->sound_spec, NULL);
    SDL_PutAudioStreamData(app->audio, app->sound, (int)app->sound_bytes);
    SDL_FlushAudioStream(app->audio);
}

static bool load_item(App *app, int number)
{
    const Item *p = &app->items[number];
    Img img = { 0 };
    Sprite sprite = { 0 };
    if (!read_item(app, p, &img, &sprite)) return false;
    if (p->sprite) {
        sprite_free(&app->sprite);
        app->sprite = sprite;
        load_sound(app, p);
    } else {
        img_free(&app->img);
        app->img = img;
        app->pan_x = app->pan_y = 0;
    }
    app->animated = p->sprite;
    app->current = number;
    if (app->animated) start_animation(app);
    else if (app->audio) SDL_ClearAudioStream(app->audio);
    return true;
}

/* Milliseconds since the animation started. While sound plays, its position is the clock. */
static Uint64 play_time(App *app)
{
    Uint64 now = SDL_GetTicks();
    if (app->audio && app->sound) {
        int queued = SDL_GetAudioStreamQueued(app->audio);
        if (queued > 0) {
            Uint32 second = (Uint32)(app->sound_spec.freq * SDL_AUDIO_FRAMESIZE(app->sound_spec));
            Uint64 played = app->sound_bytes - SDL_min((Uint32)queued, app->sound_bytes);
            Uint64 time = played * 1000 / second;
            app->start = now - time; /* so the clock goes on from here when the sound ends */
            return time;
        }
    }
    return now - app->start;
}

/* Show the animation as it is after 'time' milliseconds. Like the original (0x45ca30), an animation
 * that has run to its end goes back to its first frame. */
static void animate(App *app, Uint64 time)
{
    SpriteTarget t = { app->frame, app->scene, SCREEN_W, SCREEN_H };
    Sprite *s = &app->sprite;
    bool over = time * SPRITE_FPS / 1000 >= (Uint64)s->count;
    int frame = over ? 0 : sprite_frame_at(s, time, 1000);
    if (s->count) sprite_show(s, frame, &t, -app->pan_x, -app->pan_y);
    if (over) app->playing = false;
}

/* Copy the visible part of the picture to the frame. Masks are shown as shades of grey. */
static void draw_scene(App *app)
{
    const Img *m = &app->img;
    int wide = SDL_max(m->width, app->animated ? (int)SDL_min(app->sprite.width, 4096) : 0);
    app->pan_x = SDL_clamp(app->pan_x, 0, SDL_max(0, wide - SCREEN_W));
    app->pan_y = SDL_clamp(app->pan_y, 0, SDL_max(0, m->height - SCREEN_H));
    for (int y = 0; y < SCREEN_H; y++) {
        for (int x = 0; x < SCREEN_W; x++) {
            int sx = x + app->pan_x, sy = y + app->pan_y;
            Uint16 value = 0;
            if (sx < m->width && sy < m->height) {
                size_t at = (size_t)sy * (size_t)m->width + (size_t)sx;
                if (m->bpp == 16) {
                    value = rd16(m->pixels + 2 * at);
                } else {
                    unsigned v = m->pixels[at];
                    value = (Uint16)((v >> 3) << 11 | (v >> 2) << 5 | v >> 3);
                }
            }
            app->scene[y * SCREEN_W + x] = value;
        }
    }
    SDL_memcpy(app->frame, app->scene, sizeof app->frame);
    app->sprite.shown = -1; /* the scene is fresh, so nothing is drawn yet */
    app->playing = app->animated;
}

static void set_title(App *app)
{
    char label[96], title[160];
    label_of(&app->items[app->current], label, sizeof label);
    if (app->animated)
        SDL_snprintf(title, sizeof title, "%s  %d frames%s  (%d/%d)", label, app->sprite.count,
                     app->sound ? ", sound" : "", app->current + 1, app->count);
    else
        SDL_snprintf(title, sizeof title, "%s  %dx%d  (%d/%d)", label, app->img.width, app->img.height,
                     app->current + 1, app->count);
    SDL_SetWindowTitle(app->window, title);
}

static void step_item(App *app, int by)
{
    /* Step over what cannot be read: one animation on the disc is empty. */
    for (int tries = 0, number = app->current; tries < app->count; tries++) {
        number = (number + by + app->count) % app->count;
        if (load_item(app, number)) break;
        SDL_Log("%s: %s", app->items[number].path, SDL_GetError());
    }
    draw_scene(app);
    set_title(app);
}

static SDL_AppResult fail(const char *what)
{
    fprintf(stderr, "mp123: %s: %s\n", what, SDL_GetError());
    return SDL_APP_FAILURE;
}

SDL_AppResult SDL_AppInit(void **state, int argc, char **argv)
{
    const char *data = SDL_getenv("MP123_DATA"), *view = NULL, *back = NULL, *shot = NULL, *at = NULL;
    bool bad = false;
    for (int i = 1; i < argc; i++) {
        const char **value = SDL_strcmp(argv[i], "--data") == 0         ? &data
                             : SDL_strcmp(argv[i], "--view") == 0       ? &view
                             : SDL_strcmp(argv[i], "--background") == 0 ? &back
                             : SDL_strcmp(argv[i], "--shot") == 0       ? &shot
                             : SDL_strcmp(argv[i], "--at") == 0         ? &at
                                                                        : NULL;
        if (value && i + 1 < argc) *value = argv[++i];
        else bad = true;
    }
    if (bad || !data) {
        fputs("usage: mp123 --data DISC [--view NAME] [--background PICTURE] [--shot FILE.bmp [--at SECONDS]]\n"
              "DISC is the disc image (.iso) or a folder with a copy of the disc (or set MP123_DATA).\n"
              "NAME is a picture or an animation, for example ZADANIA/Z01.GFX#0 or SEQ/DZ1L1.SEQ;\n"
              "\"mp123tool img-dump\" and \"sprite-dump\" list them. Speech is played along.\n"
              "--background puts a picture behind the animations.\n"
              "--shot saves the 640x480 frame, --at that many seconds into the animation, and exits\n"
              "without opening a window.\n"
              "Keys: Page Up/Down previous and next, Space plays again, arrows move over large pictures,\n"
              "S smooth scaling, F11 full screen, Esc quit.\n", stderr);
        return SDL_APP_FAILURE;
    }

    App *app = SDL_calloc(1, sizeof *app);
    if (!app) return SDL_APP_FAILURE;
    *state = app;
    app->vfs = vfs_open(data);
    if (!app->vfs) return fail(data);
    list_items(app);
    if (back) {
        int number = find_item(app, back);
        if (number < 0 || app->items[number].sprite || !load_item(app, number)) return fail(back);
    }
    int number = view ? find_item(app, view) : 0;
    if (number < 0 || !load_item(app, number)) return fail(view ? view : data);
    draw_scene(app);

    if (shot) {
        if (app->animated) animate(app, (Uint64)(SDL_max(at ? SDL_atof(at) : 0, 0) * 1000));
        SDL_Surface *s = SDL_CreateSurfaceFrom(SCREEN_W, SCREEN_H, SDL_PIXELFORMAT_RGB565, app->frame, SCREEN_W * 2);
        SDL_Surface *rgb = s ? SDL_ConvertSurface(s, SDL_PIXELFORMAT_BGR24) : NULL;
        bool ok = rgb && SDL_SaveBMP(rgb, shot);
        SDL_DestroySurface(rgb);
        SDL_DestroySurface(s);
        return ok ? SDL_APP_SUCCESS : fail(shot);
    }

    if (!SDL_Init(SDL_INIT_VIDEO)) return fail("SDL");
    if (!SDL_CreateWindowAndRenderer("mp123", SCREEN_W, SCREEN_H, SDL_WINDOW_RESIZABLE, &app->window, &app->renderer))
        return fail("window");
    SDL_SetRenderVSync(app->renderer, 1);
    if (!SDL_SetRenderLogicalPresentation(app->renderer, SCREEN_W, SCREEN_H, SDL_LOGICAL_PRESENTATION_LETTERBOX))
        return fail("scaling");
    app->texture = SDL_CreateTexture(app->renderer, SDL_PIXELFORMAT_RGB565, SDL_TEXTUREACCESS_STREAMING, SCREEN_W,
                                     SCREEN_H);
    if (!app->texture) return fail("texture");
    SDL_SetTextureScaleMode(app->texture, SDL_SCALEMODE_NEAREST);
    set_title(app);

    /* Without sound the animations still play, by the clock. */
    if (SDL_InitSubSystem(SDL_INIT_AUDIO))
        app->audio = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, NULL, NULL, NULL);
    if (app->audio) SDL_ResumeAudioStreamDevice(app->audio);
    else SDL_Log("no sound: %s", SDL_GetError());
    if (app->animated) start_animation(app);
    return SDL_APP_CONTINUE;
}

SDL_AppResult SDL_AppEvent(void *state, SDL_Event *event)
{
    App *app = state;
    if (event->type == SDL_EVENT_QUIT) return SDL_APP_SUCCESS;
    if (event->type != SDL_EVENT_KEY_DOWN) return SDL_APP_CONTINUE;
    switch (event->key.key) {
    case SDLK_ESCAPE: return SDL_APP_SUCCESS;
    case SDLK_PAGEDOWN: step_item(app, 1); break;
    case SDLK_PAGEUP: step_item(app, -1); break;
    case SDLK_LEFT:
        app->pan_x -= PAN_STEP;
        draw_scene(app);
        break;
    case SDLK_RIGHT:
        app->pan_x += PAN_STEP;
        draw_scene(app);
        break;
    case SDLK_UP:
        app->pan_y -= PAN_STEP;
        draw_scene(app);
        break;
    case SDLK_DOWN:
        app->pan_y += PAN_STEP;
        draw_scene(app);
        break;
    case SDLK_SPACE:
        if (app->animated) start_animation(app);
        break;
    case SDLK_S:
        app->smooth = !app->smooth;
        SDL_SetTextureScaleMode(app->texture, app->smooth ? SDL_SCALEMODE_LINEAR : SDL_SCALEMODE_NEAREST);
        break;
    case SDLK_F11:
        SDL_SetWindowFullscreen(app->window, !(SDL_GetWindowFlags(app->window) & SDL_WINDOW_FULLSCREEN));
        break;
    default: break;
    }
    return SDL_APP_CONTINUE;
}

SDL_AppResult SDL_AppIterate(void *state)
{
    App *app = state;
    if (app->playing) animate(app, play_time(app));
    SDL_UpdateTexture(app->texture, NULL, app->frame, SCREEN_W * 2);
    SDL_SetRenderDrawColor(app->renderer, 0, 0, 0, 255);
    SDL_RenderClear(app->renderer);
    SDL_RenderTexture(app->renderer, app->texture, NULL, NULL);
    SDL_RenderPresent(app->renderer);
    return SDL_APP_CONTINUE;
}

void SDL_AppQuit(void *state, SDL_AppResult result)
{
    (void)result;
    App *app = state;
    if (!app) return;
    SDL_DestroyTexture(app->texture);
    SDL_DestroyRenderer(app->renderer);
    SDL_DestroyWindow(app->window);
    SDL_DestroyAudioStream(app->audio);
    SDL_free(app->sound);
    sprite_free(&app->sprite);
    img_free(&app->img);
    vfs_close(app->vfs);
    SDL_free(app);
}
