/* Read-only access to the disc: an ISO 9660 image or an extracted copy of it.
 * Paths are relative to the disc root. Lookup ignores case and takes both '/' and '\'. */
#ifndef MP123_VFS_H
#define MP123_VFS_H

#include <SDL3/SDL_stdinc.h>

typedef struct Vfs Vfs;

/* NULL on failure, with the reason in SDL_GetError(). */
Vfs *vfs_open(const char *path);
void vfs_close(Vfs *vfs);

/* Files in order of their upper-case paths, '/' between parts. */
int vfs_count(const Vfs *vfs);
const char *vfs_path(const Vfs *vfs, int index);

/* Whole file, to be released with SDL_free(). NULL on failure. An empty file is not a failure. */
Uint8 *vfs_read(Vfs *vfs, const char *path, size_t *size);

/* A file as the game names it: the installed copy under SETUP first, then the disc root.
 * The original looks in that order (0x43cc70, 0x4240b0). */
Uint8 *vfs_read_game(Vfs *vfs, const char *name, size_t *size);

#endif
