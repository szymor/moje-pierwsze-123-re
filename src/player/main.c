/* mp123: the player. So far only the viewer mode exists. */
#include <stdio.h>

#define SDL_MAIN_USE_CALLBACKS
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>

#include "formats/chunk.h"
#include "formats/img.h"
#include "formats/pe.h"
#include "util/bytes.h"
#include "vfs/vfs.h"

enum { SCREEN_W = 640, SCREEN_H = 480, PAN_STEP = 32, MAX_PICTURES = 1024 };

typedef struct {
    char path[64]; /* file on the disc */
    int index;     /* chunk number, or resource id in the EXE */
    bool resource;
} Picture;

typedef struct {
    Vfs *vfs;
    Picture pictures[MAX_PICTURES];
    int count, current;
    Img img;
    int pan_x, pan_y;
    Uint16 frame[SCREEN_W * SCREEN_H]; /* RGB565, the format the art is stored in */
    SDL_Window *window;
    SDL_Renderer *renderer;
    SDL_Texture *texture;
    bool smooth;
} App;

static void label_of(const Picture *p, char *out, size_t capacity)
{
    SDL_snprintf(out, capacity, p->resource ? "%s:IMAGE/%d" : "%s#%d", p->path, p->index);
}

static void add_picture(App *app, const char *path, int index, bool resource)
{
    if (app->count == MAX_PICTURES) return;
    Picture *p = &app->pictures[app->count++];
    SDL_strlcpy(p->path, path, sizeof p->path);
    p->index = index;
    p->resource = resource;
}

static void list_pictures(App *app)
{
    for (int i = 0; i < vfs_count(app->vfs); i++) {
        const char *path = vfs_path(app->vfs, i), *dot = SDL_strrchr(path, '.');
        if (!dot || (SDL_strcmp(dot, ".IMG") != 0 && SDL_strcmp(dot, ".GFX") != 0)) continue;
        size_t size, offset = 0;
        Uint8 *data = vfs_read(app->vfs, path, &size);
        Chunk chunk;
        for (int n = 0; data && chunk_next(data, size, &offset, &chunk); n++)
            if (chunk.kind == CHUNK_IMG) add_picture(app, path, n, false);
        SDL_free(data);
    }
    size_t size;
    int count = 0;
    Uint8 *exe = vfs_read(app->vfs, "SETUP/MP123.EXE", &size);
    PeResource *res = exe ? pe_resources(exe, size, &count) : NULL;
    for (int i = 0; i < count; i++)
        if (SDL_strcmp(res[i].type, "IMAGE") == 0) add_picture(app, "SETUP/MP123.EXE", res[i].id, true);
    SDL_free(res);
    SDL_free(exe);
}

static bool load_picture(App *app, int number)
{
    const Picture *p = &app->pictures[number];
    size_t size;
    Uint8 *data = vfs_read(app->vfs, p->path, &size);
    if (!data) return false;
    Img img;
    bool found = false, ok = false;
    if (p->resource) {
        int count = 0;
        PeResource *res = pe_resources(data, size, &count);
        for (int i = 0; i < count && !found; i++) {
            found = SDL_strcmp(res[i].type, "IMAGE") == 0 && res[i].id == p->index;
            if (found) ok = img_load(&img, res[i].data, res[i].size);
        }
        SDL_free(res);
    } else {
        Chunk chunk;
        size_t offset = 0;
        for (int n = 0; !found && chunk_next(data, size, &offset, &chunk); n++) {
            found = n == p->index;
            if (found) ok = img_load(&img, chunk.data, chunk.size);
        }
    }
    SDL_free(data);
    if (!ok) return false;
    img_free(&app->img);
    app->img = img;
    app->current = number;
    app->pan_x = app->pan_y = 0;
    return true;
}

/* Copy the visible part of the picture to the frame. Masks are shown as shades of grey. */
static void compose(App *app)
{
    const Img *m = &app->img;
    app->pan_x = SDL_clamp(app->pan_x, 0, SDL_max(0, m->width - SCREEN_W));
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
            app->frame[y * SCREEN_W + x] = value;
        }
    }
}

static void set_title(App *app)
{
    char label[96], title[160];
    label_of(&app->pictures[app->current], label, sizeof label);
    SDL_snprintf(title, sizeof title, "%s  %dx%d  (%d/%d)", label, app->img.width, app->img.height, app->current + 1,
                 app->count);
    SDL_SetWindowTitle(app->window, title);
}

static void step_picture(App *app, int by)
{
    int number = (app->current + by + app->count) % app->count;
    if (load_picture(app, number)) set_title(app);
    else SDL_Log("picture %d: %s", number, SDL_GetError());
}

static SDL_AppResult fail(const char *what)
{
    fprintf(stderr, "mp123: %s: %s\n", what, SDL_GetError());
    return SDL_APP_FAILURE;
}

SDL_AppResult SDL_AppInit(void **state, int argc, char **argv)
{
    const char *data = SDL_getenv("MP123_DATA"), *view = NULL, *shot = NULL;
    bool bad = false;
    for (int i = 1; i < argc; i++) {
        const char **value = SDL_strcmp(argv[i], "--data") == 0   ? &data
                             : SDL_strcmp(argv[i], "--view") == 0 ? &view
                             : SDL_strcmp(argv[i], "--shot") == 0 ? &shot
                                                                  : NULL;
        if (value && i + 1 < argc) *value = argv[++i];
        else bad = true;
    }
    if (bad || !data) {
        fputs("usage: mp123 --data DISC [--view PICTURE] [--shot FILE.bmp]\n"
              "DISC is the disc image (.iso) or a folder with a copy of the disc (or set MP123_DATA).\n"
              "PICTURE is a name from \"mp123tool img-dump\", for example ZADANIA/Z01.GFX#0.\n"
              "--shot saves the 640x480 frame and exits without opening a window.\n"
              "Keys: Page Up/Down change the picture, arrows move over large ones, S smooth scaling,\n"
              "F11 full screen, Esc quit.\n", stderr);
        return SDL_APP_FAILURE;
    }

    App *app = SDL_calloc(1, sizeof *app);
    if (!app) return SDL_APP_FAILURE;
    *state = app;
    app->vfs = vfs_open(data);
    if (!app->vfs) return fail(data);
    list_pictures(app);
    int number = -1;
    for (int i = 0; i < app->count && number < 0; i++) {
        char label[96];
        label_of(&app->pictures[i], label, sizeof label);
        if (!view || SDL_strcasecmp(view, label) == 0) number = i;
    }
    if (number < 0) {
        SDL_SetError("no such picture");
        return fail(view ? view : data);
    }
    if (!load_picture(app, number)) return fail(view ? view : data);

    if (shot) {
        compose(app);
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
    return SDL_APP_CONTINUE;
}

SDL_AppResult SDL_AppEvent(void *state, SDL_Event *event)
{
    App *app = state;
    if (event->type == SDL_EVENT_QUIT) return SDL_APP_SUCCESS;
    if (event->type != SDL_EVENT_KEY_DOWN) return SDL_APP_CONTINUE;
    switch (event->key.key) {
    case SDLK_ESCAPE: return SDL_APP_SUCCESS;
    case SDLK_PAGEDOWN: step_picture(app, 1); break;
    case SDLK_PAGEUP: step_picture(app, -1); break;
    case SDLK_LEFT: app->pan_x -= PAN_STEP; break;
    case SDLK_RIGHT: app->pan_x += PAN_STEP; break;
    case SDLK_UP: app->pan_y -= PAN_STEP; break;
    case SDLK_DOWN: app->pan_y += PAN_STEP; break;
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
    compose(app);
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
    img_free(&app->img);
    vfs_close(app->vfs);
    SDL_free(app);
}
