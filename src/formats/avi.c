#include "formats/avi.h"

#include <SDL3/SDL.h>

#include "util/bytes.h"

enum { MOST_LISTS = 4, MAX_SIDE = 4096, MAX_FREQ = 192000, MAX_FRAMES = 1 << 20 };

typedef struct {
    Avi *avi;
    const Uint8 *data;
    int streams, video, audio; /* -1: not found yet */
    int room;                  /* for pictures */
} Reader;

static bool is(const Uint8 *p, const char *magic) { return SDL_memcmp(p, magic, 4) == 0; }

static bool stream_header(Reader *r, const Uint8 *p, size_t size)
{
    int number = r->streams++;
    if (size < 28) return SDL_SetError("AVI: short stream header");
    if (is(p, "vids") && r->video < 0) {
        r->video = number;
        r->avi->scale = rd32(p + 20);
        r->avi->rate = rd32(p + 24);
    } else if (is(p, "auds") && r->audio < 0) {
        r->audio = number;
    }
    return true;
}

static bool stream_format(Reader *r, const Uint8 *p, size_t size)
{
    Avi *a = r->avi;
    int number = r->streams - 1;
    if (number >= 0 && number == r->video) {
        if (size < 20) return SDL_SetError("AVI: short picture format");
        Uint32 w = rd32(p + 4), h = rd32(p + 8);
        if (!w || !h || w > MAX_SIDE || h > MAX_SIDE) return SDL_SetError("AVI: bad picture size");
        a->width = (int)w;
        a->height = (int)h;
        a->bits = rd16(p + 14);
        SDL_memcpy(a->codec, p + 16, 4);
    } else if (number >= 0 && number == r->audio) {
        int channels = size >= 16 ? rd16(p + 2) : 0, bits = size >= 16 ? rd16(p + 14) : 0;
        if (channels < 1 || channels > 2 || rd16(p) != 1 || (bits != 8 && bits != 16) || rd32(p + 4) < 1000 ||
            rd32(p + 4) > MAX_FREQ)
            return SDL_SetError("AVI: sound is not plain PCM");
        a->sound = (SDL_AudioSpec){ bits == 8 ? SDL_AUDIO_U8 : SDL_AUDIO_S16LE, channels, (int)rd32(p + 4) };
    }
    return true;
}

static bool stream_data(Reader *r, int number, const Uint8 *p, Uint32 size)
{
    Avi *a = r->avi;
    if (number == r->video) {
        if (a->count == r->room) {
            if (r->room >= MAX_FRAMES) return SDL_SetError("AVI: too many pictures");
            r->room = r->room ? 2 * r->room : 256;
            AviPicture *more = SDL_realloc(a->pictures, (size_t)r->room * sizeof *more);
            if (!more) return false;
            a->pictures = more;
        }
        a->pictures[a->count++] = (AviPicture){ (Uint32)(p - r->data), size };
    } else if (number == r->audio && size) {
        Uint8 *more = SDL_realloc(a->samples, (size_t)a->bytes + size);
        if (!more) return false;
        a->samples = more;
        SDL_memcpy(a->samples + a->bytes, p, size);
        a->bytes += size;
    }
    return true;
}

/* Chunks between two offsets. What reaches past the end is cut off there. */
static bool walk(Reader *r, size_t at, size_t end, int depth)
{
    while (end - at >= 8) {
        const Uint8 *p = r->data + at, *body = p + 8;
        size_t left = end - at - 8, size = SDL_min((size_t)rd32(p + 4), left);
        bool ok = true;
        if (is(p, "LIST") && size >= 4) {
            if ((is(body, "hdrl") || is(body, "strl") || is(body, "movi") || is(body, "rec ")) && depth < MOST_LISTS)
                ok = walk(r, at + 12, at + 8 + size, depth + 1);
        } else if (is(p, "avih") && size >= 20) {
            r->avi->frames = (int)SDL_min(rd32(body + 16), (Uint32)MAX_FRAMES);
        } else if (is(p, "strh")) {
            ok = stream_header(r, body, size);
        } else if (is(p, "strf")) {
            ok = stream_format(r, body, size);
        } else if (SDL_isdigit(p[0]) && SDL_isdigit(p[1]) &&
                   ((p[2] == 'd' && (p[3] == 'b' || p[3] == 'c')) || (p[2] == 'w' && p[3] == 'b'))) {
            ok = stream_data(r, (p[0] - '0') * 10 + p[1] - '0', body, (Uint32)size);
        }
        if (!ok) return false;
        at += 8 + SDL_min(size + (size & 1), left);
    }
    return true;
}

bool avi_load(Avi *avi, const Uint8 *data, size_t size)
{
    SDL_zerop(avi);
    Reader r = { .avi = avi, .data = data, .video = -1, .audio = -1 };
    if (size < 12 || size > SDL_MAX_UINT32 || !is(data, "RIFF") || !is(data + 8, "AVI "))
        return SDL_SetError("not an AVI file");
    if (walk(&r, 12, size, 0) && avi->width && avi->count && avi->rate && avi->scale) {
        avi->frames = SDL_max(avi->frames, avi->count);
        if (avi->sound.freq) avi->bytes -= avi->bytes % (Uint32)SDL_AUDIO_FRAMESIZE(avi->sound);
        return true;
    }
    avi_free(avi);
    return SDL_SetError("AVI without pictures, or damaged");
}

void avi_free(Avi *avi)
{
    SDL_free(avi->pictures);
    SDL_free(avi->samples);
    SDL_zerop(avi);
}
