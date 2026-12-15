#include "formats/sprite.h"

#include <SDL3/SDL.h>

#include "formats/img.h"
#include "util/bytes.h"

enum { HEADER = 16, FRAME_HEADER = 20, MAX_UNPACKED = 16 << 20 };

bool sprite_load(Sprite *s, const Uint8 *data, size_t size)
{
    SDL_zerop(s);
    s->shown = -1;
    if (size < HEADER) return SDL_SetError("not a sprite");
    if (SDL_memcmp(data, "ASPR", 4) == 0) s->kind = CHUNK_ASPR;
    else if (SDL_memcmp(data, "ACSP", 4) == 0) s->kind = CHUNK_ACSP;
    else if (SDL_memcmp(data, "SPRT", 4) == 0) s->kind = CHUNK_SPRT;
    else return SDL_SetError("not a sprite");
    s->declared = rd32(data + 4);
    s->width = rd32(data + 8);
    s->height = rd32(data + 12);

    size_t most = SDL_min((size_t)s->declared, (size - HEADER) / FRAME_HEADER);
    s->data = SDL_malloc(size);
    s->frames = SDL_calloc(most + 1, sizeof *s->frames);
    if (!s->data || !s->frames) {
        sprite_free(s);
        return false;
    }
    SDL_memcpy(s->data, data, size);
    size_t o = HEADER;
    while ((size_t)s->count < most && size - o >= FRAME_HEADER) {
        const Uint8 *p = s->data + o;
        Sint32 n = SDL_max((Sint32)rd32(p + 16), 0);
        if ((size_t)n > size - o - FRAME_HEADER) break;
        s->frames[s->count++] = (SpriteFrame){ (Sint32)rd32(p), (Sint32)rd32(p + 4), (Sint32)rd32(p + 8),
                                               (Sint32)rd32(p + 12), p + FRAME_HEADER, (size_t)n };
        o += FRAME_HEADER + (size_t)n;
    }
    return true;
}

void sprite_free(Sprite *s)
{
    SDL_free(s->frames);
    SDL_free(s->data);
    SDL_free(s->unpacked);
    SDL_zerop(s);
}

/* One run of pixels of a row. */
typedef struct {
    int count;
    int alpha;           /* 0: copy of the background, 1-255: weight of the pixels */
    bool skip;           /* leave the screen as it is */
    const Uint8 *pixels;
    int step;            /* bytes from pixel to pixel, 0 for a single colour */
} Run;

/* Read the run at *p and step past it. False if it does not fit into the row. */
static bool next_run(ChunkKind kind, const Uint8 **p, const Uint8 *end, int left, Run *run)
{
    if (end - *p < 2) return false;
    unsigned token = rd16(*p);
    *p += 2;
    bool single = token == 0;
    if (single) {
        if (end - *p < 2) return false;
        token = rd16(*p);
        *p += 2;
    }
    run->skip = false;
    if (kind == CHUNK_SPRT) {
        run->count = (int)(single ? token : token & 0x7FFF);
        run->alpha = single ? 0 : 255;
        run->step = token & 0x8000 ? 2 : 0;
    } else {
        run->count = (int)(token & 0xFF);
        run->alpha = (int)(token >> 8);
        run->step = single ? 0 : 2;
        run->skip = !single && !run->alpha;
    }
    if (run->count < 1 || run->count > left) return false;
    Sint64 stored = !run->alpha ? 0 : run->step ? 2 * run->count : 2;
    if (stored > end - *p) return false;
    run->pixels = *p;
    *p += stored;
    return true;
}

static bool rows_valid(ChunkKind kind, const Uint8 *p, size_t size, int rows)
{
    const Uint8 *end = p + size;
    for (; rows > 0; rows--) {
        if (end - p < 2) return false;
        int n = rd16(p);
        if (!n) {
            p += 2;
            continue;
        }
        if (n % 2 || n < 6 || n > end - p) return false;
        const Uint8 *row_end = p + n;
        int left = rd16(p + 4) / 2;
        Run run;
        for (p += 6; left; left -= run.count)
            if (!next_run(kind, &p, row_end, left, &run)) return false;
        if (p != row_end) return false;
    }
    return p == end;
}

bool sprite_rows(Sprite *s, int frame, const Uint8 **rows, size_t *size)
{
    if (frame < 0 || frame >= s->count) return SDL_SetError("no such frame");
    const SpriteFrame *f = &s->frames[frame];
    *rows = f->data;
    *size = f->size;
    if (!f->size) return true;
    if (s->kind == CHUNK_ACSP) {
        if (f->size < 12 || rd32(f->data + 4) != f->size - 12 || rd32(f->data) > MAX_UNPACKED)
            return SDL_SetError("damaged frame");
        size_t raw = rd32(f->data);
        if (raw > s->unpacked_size) {
            Uint8 *larger = SDL_realloc(s->unpacked, raw);
            if (!larger) return false;
            s->unpacked = larger;
            s->unpacked_size = raw;
        }
        if (!s->unpacked || !lzw_decode(f->data + 12, f->size - 12, rd32(f->data + 8), s->unpacked, raw))
            return SDL_SetError("damaged frame");
        *rows = s->unpacked;
        *size = raw;
    }
    return rows_valid(s->kind, *rows, *size, f->h) || SDL_SetError("damaged frame");
}

/* One channel of 5 bits, as the original's table at 0x513258 (made at 0x458e50): 8-bit result. */
static unsigned mix(unsigned under, unsigned over, unsigned alpha)
{
    return (8 * under * (255 - alpha) + 8 * over * alpha) / 255;
}

static Uint16 blend(unsigned under, unsigned over, unsigned alpha)
{
    unsigned r = mix(under >> 11, over >> 11, alpha);
    unsigned g = mix(under >> 6 & 31, over >> 6 & 31, alpha);
    unsigned b = mix(under & 31, over & 31, alpha);
    return (Uint16)(r >> 3 << 11 | g >> 2 << 5 | b >> 3);
}

/* The same with both pixels taken for RGB555, a fault in one of the original's routines. */
static Uint16 blend_shifted(unsigned under, unsigned over, unsigned alpha)
{
    unsigned r = mix(under >> 10 & 31, over >> 10 & 31, alpha);
    unsigned g = mix(under >> 5 & 31, over >> 5 & 31, alpha);
    unsigned b = mix(under & 31, over & 31, alpha);
    return (Uint16)(r >> 3 << 11 | g >> 2 << 5 | b >> 3);
}

/* Walk over checked rows: draw them, put the background back where they have pixels, or, with a layer,
 * record them there instead. */
static void paint(const Sprite *s, const SpriteFrame *f, const Uint8 *p, const SpriteTarget *t,
                  const SpriteLayer *layer, int at_x, int at_y, bool erase)
{
    if (!f->size) return;
    int w = layer ? layer->w : t->w, h = layer ? layer->h : t->h;
    Sint64 y = (Sint64)at_y + f->y;
    for (int row = 0; row < f->h; row++, y++) {
        int n = rd16(p);
        const Uint8 *q = p + 6, *end = p + (n ? n : 2);
        if (n && y >= 0 && y < h) {
            size_t line = (size_t)y * (size_t)w;
            Sint64 x = (Sint64)at_x + f->x + rd16(p + 2) / 2;
            Run run;
            for (int left = rd16(p + 4) / 2; left; left -= run.count, x += run.count) {
                if (!next_run(s->kind, &q, end, left, &run)) return; /* cannot happen: checked before */
                if (run.skip) continue;
                int alpha = erase ? 0 : run.alpha;
                for (Sint64 i = SDL_max(0, -x); i < run.count && x + i < w; i++) {
                    size_t at = line + (size_t)(x + i);
                    unsigned over = alpha ? rd16(run.pixels + i * run.step) : 0;
                    /* ASPR and ACSP store RGB555. The original's conversion (0x45de60) makes the top
                     * bit of blue the lowest bit of green. */
                    if (s->kind != CHUNK_SPRT) over = (over << 1 & 0xFFE0) | (over & 0x1F);
                    if (!layer && t->half && alpha) {
                        unsigned under = t->background[at];
                        t->pixels[at] = s->kind == CHUNK_SPRT ? (Uint16)(((under & 0xF7DE) + (over & 0xF7DE)) >> 1)
                                                              : blend(under, over, (unsigned)alpha >> 1);
                    } else if (layer) {
                        layer->pixels[at] = (Uint16)over;
                        layer->weight[at] = (Uint8)alpha;
                    } else {
                        t->pixels[at] = !alpha         ? t->background[at]
                                        : alpha == 255 ? (Uint16)over
                                        : t->shifted_runs && !run.step
                                            ? blend_shifted(t->background[at], over, (unsigned)alpha)
                                            : blend(t->background[at], over, (unsigned)alpha);
                    }
                }
            }
        }
        p = end;
    }
}

bool sprite_draw(Sprite *s, int frame, const SpriteTarget *t, int x, int y)
{
    const Uint8 *rows;
    size_t size;
    if (!sprite_rows(s, frame, &rows, &size)) return false;
    paint(s, &s->frames[frame], rows, t, NULL, x, y, false);
    return true;
}

void sprite_layer_clear(Sprite *s, const SpriteLayer *layer)
{
    SDL_memset(layer->weight, 0, (size_t)layer->w * (size_t)layer->h);
    s->shown = -1;
}

bool sprite_to_layer(Sprite *s, int frame, const SpriteLayer *layer, int x, int y)
{
    const Uint8 *rows;
    size_t size;
    bool ok = true;
    if (frame < 0 || frame >= s->count) return SDL_SetError("no such frame");
    if (frame == s->shown) return true;
    int first = frame;
    if (s->kind != CHUNK_ACSP) sprite_layer_clear(s, layer);
    else if (frame > s->shown) first = s->shown + 1;
    else first = 0;
    for (int i = first; i <= frame; i++) {
        ok = sprite_rows(s, i, &rows, &size);
        if (ok) paint(s, &s->frames[i], rows, NULL, layer, x, y, false);
    }
    s->shown = frame;
    return ok;
}

void sprite_layer_draw(const SpriteLayer *layer, const SpriteTarget *t)
{
    size_t n = (size_t)layer->w * (size_t)layer->h;
    for (size_t i = 0; i < n; i++) {
        unsigned a = layer->weight[i];
        if (a) t->pixels[i] = a == 255 ? layer->pixels[i] : blend(t->background[i], layer->pixels[i], a);
    }
}

bool sprite_show(Sprite *s, int frame, const SpriteTarget *t, int x, int y)
{
    const Uint8 *rows;
    size_t size;
    if (frame < 0 || frame >= s->count) return SDL_SetError("no such frame");
    if (frame == s->shown) return true;
    bool ok = true;
    if (s->kind == CHUNK_ACSP) {
        for (int i = frame < s->shown ? 0 : s->shown + 1; i <= frame; i++) {
            ok = sprite_rows(s, i, &rows, &size);
            if (ok) paint(s, &s->frames[i], rows, t, NULL, x, y, false);
        }
        s->shown = frame;
        return ok;
    }
    if (!sprite_rows(s, frame, &rows, &size)) return false;
    const Uint8 *old;
    if (s->shown >= 0 && sprite_rows(s, s->shown, &old, &size)) paint(s, &s->frames[s->shown], old, t, NULL, x, y, true);
    paint(s, &s->frames[frame], rows, t, NULL, x, y, false);
    s->shown = frame;
    return true;
}

int sprite_frame_at(const Sprite *s, Uint64 samples, int rate)
{
    Uint64 frame = rate > 0 ? samples * SPRITE_FPS / (Uint64)rate : 0;
    return frame < (Uint64)s->count ? (int)frame : SDL_max(s->count - 1, 0);
}
