/* Resources of a PE (Win32) executable. */
#ifndef MP123_FORMATS_PE_H
#define MP123_FORMATS_PE_H

#include <SDL3/SDL_stdinc.h>

typedef struct {
    char type[32]; /* upper-case type name; empty if the type is a number */
    int type_id;   /* 0 if the type is a name */
    char name[32];
    int id;
    int language;
    const Uint8 *data; /* points into the executable */
    size_t size;
} PeResource;

/* All resources in directory order, to be released with SDL_free(). NULL on failure. */
PeResource *pe_resources(const Uint8 *exe, size_t size, int *count);

#endif
