#include "formats/chunk.h"

#include <SDL3/SDL.h>

#include "formats/img.h"
#include "util/bytes.h"

/* Sprites: magic, frame count, width, height, then per frame five 32-bit values, the last
 * being the size of the data that follows. 0 if damaged. */
static size_t sprite_size(const Uint8 *p, size_t size)
{
    if (size < 16) return 0;
    size_t o = 16;
    for (Uint32 frames = rd32(p + 4); frames; frames--) {
        if (size - o < 20) return 0;
        Uint32 n = rd32(p + o + 16);
        o += 20;
        if (n >> 31) n = 0; /* signed in the original, which skips such frames */
        if (n > size - o) return 0;
        o += n;
    }
    return o;
}

bool chunk_next(const Uint8 *data, size_t size, size_t *offset, Chunk *chunk)
{
    static const char magics[][5] = { "IMG ", "ASPR", "ACSP", "SPRT" };
    size_t o = *offset, left = size - o;
    if (!left) return false;
    const Uint8 *p = data + o;
    for (int kind = 0; left >= 4 && kind < (int)SDL_arraysize(magics); kind++) {
        if (SDL_memcmp(p, magics[kind], 4) != 0) continue;
        size_t n;
        if (kind == CHUNK_IMG)
            n = left >= IMG_HEADER && rd32(p + 4) <= left - IMG_HEADER ? IMG_HEADER + (size_t)rd32(p + 4) : 0;
        else
            n = sprite_size(p, left);
        if (!n) return SDL_SetError("chunk at offset %u ends early", (unsigned)o);
        *chunk = (Chunk){ (ChunkKind)kind, p, n };
        *offset = o + n;
        return true;
    }
    return SDL_SetError("unknown chunk at offset %u", (unsigned)o);
}
