#include "vfs/vfs.h"

#include <SDL3/SDL.h>

#include "util/bytes.h"

enum {
    SECTOR = 2048,
    MAX_PATH_CHARS = 512,
    MAX_DEPTH = 16,          /* a damaged image could nest directories forever */
    MAX_ENTRIES = 100000,
    MAX_DIR_BYTES = 16 << 20,
    MAX_FILE_BYTES = 512 << 20
};

typedef struct {
    char *path;   /* upper case, '/' separated */
    char *host;   /* directory back end: path on the host */
    Uint32 sector;
    Uint32 size;  /* ISO back end */
} Entry;

struct Vfs {
    SDL_IOStream *iso; /* NULL for the directory back end */
    Entry *entries;
    int count, capacity;
};

static char upper(char c) { return c >= 'a' && c <= 'z' ? (char)(c - 'a' + 'A') : c; }

/* Canonical form of a path; false if it does not fit. */
static bool canonical(char *out, size_t capacity, const char *path)
{
    size_t n = 0;
    while (*path == '/' || *path == '\\') path++;
    for (; *path; path++) {
        if (n + 1 >= capacity) return false;
        out[n++] = *path == '\\' ? '/' : upper(*path);
    }
    while (n && out[n - 1] == '.') n--; /* "README." */
    out[n] = '\0';
    return true;
}

static bool add(Vfs *vfs, const char *path, char *host, Uint32 sector, Uint32 size)
{
    char name[MAX_PATH_CHARS];
    if (!canonical(name, sizeof name, path)) return SDL_SetError("path too long: %s", path);
    if (vfs->count == MAX_ENTRIES) return SDL_SetError("too many files");
    if (vfs->count == vfs->capacity) {
        int capacity = vfs->capacity ? vfs->capacity * 2 : 1024;
        Entry *grown = SDL_realloc(vfs->entries, (size_t)capacity * sizeof *grown);
        if (!grown) return false;
        vfs->entries = grown;
        vfs->capacity = capacity;
    }
    char *copy = SDL_strdup(name);
    if (!copy) return false;
    vfs->entries[vfs->count++] = (Entry){ copy, host, sector, size };
    return true;
}

static int SDLCALL by_path(const void *a, const void *b)
{
    return SDL_strcmp(((const Entry *)a)->path, ((const Entry *)b)->path);
}

static Uint8 *read_at(SDL_IOStream *io, Uint32 sector, size_t size)
{
    Uint8 *data = SDL_malloc(size + 1);
    if (!data) return NULL;
    if (SDL_SeekIO(io, (Sint64)sector * SECTOR, SDL_IO_SEEK_SET) < 0 || SDL_ReadIO(io, data, size) != size) {
        SDL_free(data);
        SDL_SetError("the disc image ends early (sector %" SDL_PRIu32 ")", sector);
        return NULL;
    }
    return data;
}

static bool walk_iso(Vfs *vfs, Uint32 sector, Uint32 size, const char *prefix, int depth)
{
    if (depth > MAX_DEPTH || size > MAX_DIR_BYTES) return SDL_SetError("damaged directory in the disc image");
    Uint8 *dir = read_at(vfs->iso, sector, size);
    if (!dir) return false;
    bool ok = true;
    for (Uint32 o = 0; ok && o < size;) {
        const Uint8 *rec = dir + o;
        Uint32 n = rec[0];
        if (n == 0) { /* records never cross a sector */
            o = (o / SECTOR + 1) * SECTOR;
            continue;
        }
        if (n < 34 || n > size - o || 33u + rec[32] > n) {
            ok = SDL_SetError("damaged directory record in the disc image");
            break;
        }
        o += n;
        int chars = rec[32];
        const char *name = (const char *)rec + 33;
        if (chars == 1 && (name[0] == 0 || name[0] == 1)) continue; /* "." and ".." */
        for (int i = 0; i < chars; i++)
            if (name[i] == ';') chars = i;
        char path[MAX_PATH_CHARS];
        if (SDL_snprintf(path, sizeof path, "%s%.*s", prefix, chars, name) >= (int)sizeof path - 1) {
            ok = SDL_SetError("path too long in the disc image");
        } else if (rec[25] & 2) {
            SDL_strlcat(path, "/", sizeof path);
            ok = walk_iso(vfs, rd32(rec + 2), rd32(rec + 10), path, depth + 1);
        } else {
            ok = add(vfs, path, NULL, rd32(rec + 2), rd32(rec + 10));
        }
    }
    SDL_free(dir);
    return ok;
}

static bool open_iso(Vfs *vfs, const char *path)
{
    vfs->iso = SDL_IOFromFile(path, "rb");
    if (!vfs->iso) return false;
    Uint8 *pvd = read_at(vfs->iso, 16, SECTOR);
    if (!pvd) return SDL_SetError("%s is not an ISO 9660 disc image", path);
    bool ok = SDL_memcmp(pvd, "\1CD001", 6) == 0;
    Uint32 sector = rd32(pvd + 158), size = rd32(pvd + 166);
    SDL_free(pvd);
    if (!ok) return SDL_SetError("%s is not an ISO 9660 disc image", path);
    return walk_iso(vfs, sector, size, "", 0);
}

static bool open_directory(Vfs *vfs, const char *root)
{
    int count = 0;
    char **found = SDL_GlobDirectory(root, NULL, 0, &count);
    if (!found) return false;
    bool ok = true;
    for (int i = 0; ok && i < count; i++) {
        char *host = NULL;
        SDL_PathInfo info;
        if (SDL_asprintf(&host, "%s/%s", root, found[i]) < 0) {
            ok = false;
        } else if (!SDL_GetPathInfo(host, &info) || info.type != SDL_PATHTYPE_FILE) {
            SDL_free(host);
        } else if (!add(vfs, found[i], host, 0, 0)) {
            SDL_free(host);
            ok = false;
        }
    }
    SDL_free(found);
    return ok;
}

static const Entry *lookup(const Vfs *vfs, const char *path)
{
    char name[MAX_PATH_CHARS];
    if (!vfs->count || !canonical(name, sizeof name, path)) return NULL;
    Entry key = { name, NULL, 0, 0 };
    return SDL_bsearch(&key, vfs->entries, (size_t)vfs->count, sizeof key, by_path);
}

Vfs *vfs_open(const char *path)
{
    SDL_PathInfo info;
    if (!SDL_GetPathInfo(path, &info)) return NULL;
    Vfs *vfs = SDL_calloc(1, sizeof *vfs);
    if (!vfs) return NULL;
    bool ok = info.type == SDL_PATHTYPE_DIRECTORY ? open_directory(vfs, path) : open_iso(vfs, path);
    if (ok) {
        if (vfs->count) SDL_qsort(vfs->entries, (size_t)vfs->count, sizeof *vfs->entries, by_path);
        if (!lookup(vfs, "SETUP/MP123.EXE"))
            ok = SDL_SetError("%s is not the \"Moje pierwsze 1 2 3\" disc (no SETUP/MP123.EXE)", path);
    }
    if (!ok) {
        vfs_close(vfs);
        return NULL;
    }
    return vfs;
}

void vfs_close(Vfs *vfs)
{
    if (!vfs) return;
    for (int i = 0; i < vfs->count; i++) {
        SDL_free(vfs->entries[i].path);
        SDL_free(vfs->entries[i].host);
    }
    SDL_free(vfs->entries);
    if (vfs->iso) SDL_CloseIO(vfs->iso);
    SDL_free(vfs);
}

int vfs_count(const Vfs *vfs) { return vfs->count; }

const char *vfs_path(const Vfs *vfs, int index) { return vfs->entries[index].path; }

static Uint8 *read_entry(Vfs *vfs, const Entry *e, size_t *size)
{
    if (!vfs->iso) return SDL_LoadFile(e->host, size);
    if (e->size > MAX_FILE_BYTES) {
        SDL_SetError("%s is too large", e->path);
        return NULL;
    }
    *size = e->size;
    return read_at(vfs->iso, e->sector, e->size);
}

Uint8 *vfs_read(Vfs *vfs, const char *path, size_t *size)
{
    const Entry *e = lookup(vfs, path);
    if (e) return read_entry(vfs, e, size);
    SDL_SetError("no such file on the disc: %s", path);
    return NULL;
}

Uint8 *vfs_read_game(Vfs *vfs, const char *name, size_t *size)
{
    char installed[MAX_PATH_CHARS];
    if (SDL_snprintf(installed, sizeof installed, "SETUP/%s", name) < (int)sizeof installed) {
        const Entry *e = lookup(vfs, installed);
        if (e) return read_entry(vfs, e, size);
    }
    return vfs_read(vfs, name, size);
}
