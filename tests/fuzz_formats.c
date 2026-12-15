/* libFuzzer target for every reader that takes bytes from the disc. */
#include <SDL3/SDL.h>

#include "formats/chunk.h"
#include "formats/img.h"
#include "formats/pe.h"

int LLVMFuzzerTestOneInput(const Uint8 *data, size_t size);

int LLVMFuzzerTestOneInput(const Uint8 *data, size_t size)
{
    size_t offset = 0;
    Chunk chunk;
    Img img;
    while (chunk_next(data, size, &offset, &chunk))
        if (chunk.kind == CHUNK_IMG && img_load(&img, chunk.data, chunk.size)) img_free(&img);
    int count;
    SDL_free(pe_resources(data, size, &count));
    return 0;
}
