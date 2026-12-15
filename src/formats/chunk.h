/* GFX bundles and SEQ files: chunks one after another, without a directory. */
#ifndef MP123_FORMATS_CHUNK_H
#define MP123_FORMATS_CHUNK_H

#include <SDL3/SDL_stdinc.h>

typedef enum { CHUNK_IMG, CHUNK_ASPR, CHUNK_ACSP, CHUNK_SPRT } ChunkKind;

typedef struct {
    ChunkKind kind;
    const Uint8 *data; /* points into the bundle, magic included */
    size_t size;
} Chunk;

/* Take the chunk at *offset and step past it. False at the end of the data or on damage:
 * the end was reached cleanly only if *offset == size. */
bool chunk_next(const Uint8 *data, size_t size, size_t *offset, Chunk *chunk);

#endif
