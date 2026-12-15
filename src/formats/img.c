#include "formats/img.h"

#include <SDL3/SDL.h>

#include "util/bytes.h"

enum { CLEAR = 256, FIRST = 257, TABLE = 0x10000, MAX_SIDE = 16384, MAX_PIXEL_BYTES = 64 << 20 };

typedef struct {
    Uint16 prefix[TABLE];
    Uint8 last[TABLE];    /* last byte of the string */
    Uint32 length[TABLE];
} Table;

bool lzw_decode(const Uint8 *in, size_t in_size, Uint32 codes, Uint8 *out, size_t out_size)
{
    Table *t = SDL_malloc(sizeof *t);
    if (!t) return false;
    for (int i = 0; i < CLEAR; i++) {
        t->prefix[i] = 0;
        t->last[i] = (Uint8)i;
        t->length[i] = 1;
    }

    Uint32 next = FIRST, prev = 0, bits = 0;
    int width = 9, have = 0;
    size_t in_at = 0, out_at = 0;
    bool fresh = false; /* a clear code came just before */
    const char *error = NULL;

    for (; codes; codes--) {
        while (have < width) {
            if (in_at == in_size) {
                error = "LZW data ends early";
                goto done;
            }
            bits |= (Uint32)in[in_at++] << have;
            have += 8;
        }
        Uint32 code = bits & ((1u << width) - 1);
        bits >>= width;
        have -= width;

        if (code == CLEAR && !fresh) {
            next = FIRST;
            width = 9;
            fresh = true;
            continue;
        }
        if (code > next || (fresh && code >= CLEAR)) {
            error = "LZW code out of range";
            goto done;
        }
        bool repeat = code == next; /* previous string plus its own first byte */
        Uint32 string = repeat ? prev : code;
        size_t length = t->length[string];
        if (length + repeat > out_size - out_at) {
            error = "LZW output is too long";
            goto done;
        }
        Uint32 walk = string;
        for (size_t i = length; i-- > 0; walk = t->prefix[walk]) out[out_at + i] = t->last[walk];
        Uint8 first = out[out_at];
        out_at += length;
        /* Quirk of the original (0x41147e): straight after a clear this byte comes out as 0. */
        if (repeat) out[out_at++] = next == FIRST ? 0 : first;

        if (!fresh && next < TABLE) {
            t->prefix[next] = (Uint16)prev;
            t->last[next] = first;
            t->length[next] = t->length[prev] + 1;
            next++;
            if (width < 16 && next >> width) width++;
        }
        prev = code;
        fresh = false;
    }
    if (in_at != in_size) error = "LZW data left over";
    else if (out_at != out_size) error = "LZW output is too short";
done:
    SDL_free(t);
    return error ? SDL_SetError("%s", error) : true;
}

/* Runs of 16-bit pixels. Uses up the input and fills the output exactly. */
static bool rle16_decode(const Uint8 *in, size_t in_size, Uint8 *out, size_t out_size)
{
    size_t i = 0, o = 0;
    while (i < in_size) {
        Uint8 control = in[i++];
        size_t n = 2u * ((control & 0x7Fu) + 1u);
        size_t used = control & 0x80 ? 2 : n;
        if (used > in_size - i) return SDL_SetError("RLE data ends early");
        if (n > out_size - o) return SDL_SetError("RLE output is too long");
        if (control & 0x80) {
            for (size_t k = 0; k < n; k++) out[o + k] = in[i + (k & 1)];
        } else {
            SDL_memcpy(out + o, in + i, n);
        }
        i += used;
        o += n;
    }
    return o == out_size || SDL_SetError("RLE output is too short");
}

bool img_load(Img *img, const Uint8 *data, size_t size)
{
    SDL_zerop(img);
    if (size < IMG_HEADER || SDL_memcmp(data, "IMG ", 4) != 0) return SDL_SetError("not an IMG picture");
    Uint32 payload = rd32(data + 4), raw = rd32(data + 8), width = rd32(data + 12), height = rd32(data + 16);
    Uint16 bpp = rd16(data + 20), method = rd16(data + 22);
    if (payload > size - IMG_HEADER) return SDL_SetError("IMG payload ends early");
    if (!width || !height || width > MAX_SIDE || height > MAX_SIDE || (bpp != 8 && bpp != 16) ||
        raw != width * height * (bpp / 8u) || raw > MAX_PIXEL_BYTES)
        return SDL_SetError("IMG size fields disagree");

    const Uint8 *body = data + IMG_HEADER;
    Uint8 *pixels = SDL_malloc(raw);
    if (!pixels) return false;
    bool ok;
    if ((method & 0xF) == 3) {
        if (payload < 12 || rd32(body) != raw || rd32(body + 4) != payload - 12)
            ok = SDL_SetError("LZW size fields disagree");
        else
            ok = lzw_decode(body + 12, payload - 12, rd32(body + 8), pixels, raw);
    } else if (method == 2 && bpp == 16) {
        ok = rle16_decode(body, payload, pixels, raw);
    } else {
        ok = SDL_SetError("unknown IMG method 0x%x", method);
    }
    if (!ok) {
        SDL_free(pixels);
        return false;
    }
    *img = (Img){ payload, (int)width, (int)height, bpp, method, rd16(data + 24), rd16(data + 26), pixels, raw };
    return true;
}

void img_free(Img *img)
{
    SDL_free(img->pixels);
    SDL_zerop(img);
}
