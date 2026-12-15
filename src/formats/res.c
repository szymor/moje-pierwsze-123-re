#include "formats/res.h"

#include <SDL3/SDL.h>

#include "util/bytes.h"

bool font_load(Font *font, const Uint8 *data, size_t size)
{
    if (size < 10 || SDL_memcmp(data, "FONT", 4) != 0) return SDL_SetError("not a font");
    *font = (Font){ rd16(data + 4), rd16(data + 6), rd16(data + 8), data + 10 };
    if (size - 10 != (size_t)font->height * (size_t)font->count || font->first + font->count > 256)
        return SDL_SetError("font size fields disagree");
    return true;
}

bool cursor_load(Cursor *cursor, const Uint8 *data, size_t size)
{
    enum { COLOURS = 44, MAX_SIDE = 256 };
    if (size < COLOURS) return SDL_SetError("cursor ends early");
    Uint32 w = rd32(data + 8), h2 = rd32(data + 12);
    unsigned bpp = rd16(data + 18);
    if (rd32(data + 4) != 40 || (bpp != 1 && bpp != 4) || rd32(data + 20) || !w || w > MAX_SIDE || !h2 ||
        h2 > 2 * MAX_SIDE || h2 % 2)
        return SDL_SetError("unknown cursor kind");
    size_t h = h2 / 2, colours = (size_t)4 << bpp;
    size_t stride = (w * bpp + 31) / 32 * 4, mask_stride = (w + 31) / 32 * 4;
    if (size < COLOURS + colours + h * (stride + mask_stride)) return SDL_SetError("cursor ends early");
    const Uint8 *pixels = data + COLOURS + colours, *mask = pixels + h * stride;
    Uint8 *out = SDL_malloc(4 * w * h);
    if (!out) return false;
    for (size_t y = 0; y < h; y++) {
        size_t line = h - 1 - y; /* stored bottom up */
        for (size_t x = 0; x < w; x++) {
            unsigned shift = 8 - bpp - (unsigned)(x * bpp % 8);
            unsigned i = pixels[line * stride + x * bpp / 8] >> shift & ((1u << bpp) - 1);
            const Uint8 *bgr = data + COLOURS + 4 * i;
            Uint8 *p = out + 4 * (y * w + x);
            p[0] = bgr[2];
            p[1] = bgr[1];
            p[2] = bgr[0];
            p[3] = mask[line * mask_stride + x / 8] >> (7 - x % 8) & 1 ? 0 : 255;
        }
    }
    *cursor = (Cursor){ rd16(data), rd16(data + 2), (int)w, (int)h, out };
    return true;
}
