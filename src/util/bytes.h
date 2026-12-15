/* Little-endian reads from byte buffers. Callers check bounds. */
#ifndef MP123_UTIL_BYTES_H
#define MP123_UTIL_BYTES_H

#include <SDL3/SDL_stdinc.h>

static inline Uint16 rd16(const Uint8 *p) { return (Uint16)(p[0] | p[1] << 8); }
static inline Uint32 rd32(const Uint8 *p) { return (Uint32)rd16(p) | (Uint32)rd16(p + 2) << 16; }

#endif
