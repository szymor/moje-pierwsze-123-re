/* libFuzzer target for every reader that takes bytes from the disc. */
#include <SDL3/SDL.h>

#include "formats/avi.h"
#include "formats/chunk.h"
#include "formats/img.h"
#include "formats/pe.h"
#include "formats/res.h"
#include "formats/sprite.h"

int LLVMFuzzerTestOneInput(const Uint8 *data, size_t size);

int LLVMFuzzerTestOneInput(const Uint8 *data, size_t size)
{
    size_t offset = 0;
    Chunk chunk;
    Img img;
    while (chunk_next(data, size, &offset, &chunk))
        if (chunk.kind == CHUNK_IMG && img_load(&img, chunk.data, chunk.size)) img_free(&img);
    static Uint16 screen[64 * 48], background[64 * 48];
    SpriteTarget target = { screen, background, 64, 48, FAULT_NONE, false };
    Sprite sprite;
    if (sprite_load(&sprite, data, size)) {
        for (int i = 0; i < sprite.count && i < 50; i++) sprite_show(&sprite, i, &target, -3, -3);
        sprite_free(&sprite);
    }
    Avi avi;
    if (avi_load(&avi, data, size)) avi_free(&avi);
    Font font;
    font_load(&font, data, size);
    Cursor cursor;
    if (cursor_load(&cursor, data, size)) SDL_free(cursor.rgba);
    int count;
    SDL_free(pe_resources(data, size, &count));
    return 0;
}
