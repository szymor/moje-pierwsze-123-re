#include "formats/pe.h"

#include <SDL3/SDL.h>

#include "util/bytes.h"

enum { MAX_RESOURCES = 4096 };

typedef struct {
    const Uint8 *exe;
    size_t size;
    size_t sections, base; /* file offsets of the section table and the resource directory */
    int section_count;
    PeResource *out;
    int count;
} Reader;

static bool fits(const Reader *r, size_t offset, size_t bytes)
{
    return offset <= r->size && bytes <= r->size - offset;
}

static bool file_offset(const Reader *r, Uint32 rva, size_t *offset)
{
    for (int i = 0; i < r->section_count; i++) {
        const Uint8 *s = r->exe + r->sections + 40u * (size_t)i;
        Uint32 start = rd32(s + 12), bytes = rd32(s + 16);
        if (rva >= start && rva - start < bytes) {
            *offset = (size_t)(rva - start) + rd32(s + 20);
            return true;
        }
    }
    return SDL_SetError("damaged resource address in the executable");
}

/* A numeric id, or a counted UTF-16 string (kept only as far as it is ASCII). */
static bool read_name(const Reader *r, Uint32 value, char *name, size_t capacity, int *id)
{
    name[0] = '\0';
    *id = 0;
    if (!(value >> 31)) {
        *id = (int)value;
        return true;
    }
    size_t at = r->base + (value & 0x7FFFFFFF);
    if (!fits(r, at, 2)) return SDL_SetError("damaged resource name in the executable");
    size_t n = rd16(r->exe + at);
    if (!fits(r, at + 2, 2 * n)) return SDL_SetError("damaged resource name in the executable");
    if (n >= capacity) n = capacity - 1;
    for (size_t i = 0; i < n; i++) {
        Uint16 c = rd16(r->exe + at + 2 + 2 * i);
        name[i] = c >= 32 && c < 127 ? (char)SDL_toupper(c) : '?';
    }
    name[n] = '\0';
    return true;
}

static bool walk(Reader *r, Uint32 directory, int level, PeResource *item)
{
    size_t at = r->base + directory;
    if (!fits(r, at, 16)) return SDL_SetError("damaged resource directory in the executable");
    int n = rd16(r->exe + at + 12) + rd16(r->exe + at + 14);
    if (!fits(r, at + 16, 8u * (size_t)n)) return SDL_SetError("damaged resource directory in the executable");
    for (int i = 0; i < n; i++) {
        const Uint8 *entry = r->exe + at + 16 + 8 * i;
        Uint32 name = rd32(entry), child = rd32(entry + 4);
        if ((child >> 31) != (level < 2)) return SDL_SetError("damaged resource directory in the executable");
        child &= 0x7FFFFFFF;
        if (level == 0) {
            if (!read_name(r, name, item->type, sizeof item->type, &item->type_id)) return false;
        } else if (level == 1) {
            if (!read_name(r, name, item->name, sizeof item->name, &item->id)) return false;
        } else {
            size_t leaf = r->base + child, data;
            if (!fits(r, leaf, 16)) return SDL_SetError("damaged resource entry in the executable");
            if (!file_offset(r, rd32(r->exe + leaf), &data)) return false;
            item->size = rd32(r->exe + leaf + 4);
            if (!fits(r, data, item->size)) return SDL_SetError("a resource ends outside the executable");
            if (r->count == MAX_RESOURCES) return SDL_SetError("too many resources in the executable");
            item->language = (int)(name & 0xFFFF);
            item->data = r->exe + data;
            r->out[r->count++] = *item;
            continue;
        }
        if (!walk(r, child, level + 1, item)) return false;
    }
    return true;
}

PeResource *pe_resources(const Uint8 *exe, size_t size, int *count)
{
    Reader r = { .exe = exe, .size = size };
    *count = 0;
    size_t pe = size >= 64 && exe[0] == 'M' && exe[1] == 'Z' ? rd32(exe + 60) : size;
    if (!fits(&r, pe, 24 + 120) || SDL_memcmp(exe + pe, "PE\0\0", 4) != 0 || rd16(exe + pe + 24) != 0x10B) {
        SDL_SetError("not a 32-bit Windows executable");
        return NULL;
    }
    r.section_count = rd16(exe + pe + 6);
    r.sections = pe + 24 + rd16(exe + pe + 20);
    if (!fits(&r, r.sections, 40u * (size_t)r.section_count)) {
        SDL_SetError("damaged section table in the executable");
        return NULL;
    }
    if (!file_offset(&r, rd32(exe + pe + 24 + 112), &r.base)) return NULL;
    r.out = SDL_calloc(MAX_RESOURCES, sizeof *r.out);
    if (!r.out) return NULL;
    PeResource item = { 0 };
    if (!walk(&r, 0, 0, &item)) {
        SDL_free(r.out);
        return NULL;
    }
    *count = r.count;
    return r.out;
}
