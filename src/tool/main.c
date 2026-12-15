/* mp123tool: checks and dumps without a window. */
#include <stdio.h>
#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif

#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>

#include "formats/chunk.h"
#include "formats/img.h"
#include "formats/pe.h"
#include "vfs/vfs.h"

static const char usage[] =
    "usage: mp123tool COMMAND DATA [...]\n"
    "DATA is the disc image (.iso) or a folder with a copy of the disc.\n"
    "  ls DATA                   every file: path, size, CRC-32\n"
    "  cat DATA PATH             one file to standard output\n"
    "  img-dump DATA [--raw F]   every picture, one line each; --raw also writes all pixels to F\n";

static int fail(const char *what)
{
    fprintf(stderr, "mp123tool: %s: %s\n", what, SDL_GetError());
    return 1;
}

static int cmd_ls(Vfs *vfs)
{
    for (int i = 0; i < vfs_count(vfs); i++) {
        size_t size;
        Uint8 *data = vfs_read(vfs, vfs_path(vfs, i), &size);
        if (!data) return fail(vfs_path(vfs, i));
        printf("%s %llu %08x\n", vfs_path(vfs, i), (unsigned long long)size, (unsigned)SDL_crc32(0, data, size));
        SDL_free(data);
    }
    return 0;
}

static int cmd_cat(Vfs *vfs, const char *path)
{
    size_t size;
    Uint8 *data = vfs_read(vfs, path, &size);
    if (!data) return fail(path);
    bool ok = fwrite(data, 1, size, stdout) == size;
    SDL_free(data);
    return ok ? 0 : 1;
}

static bool dump_image(const char *label, const Uint8 *data, size_t size, FILE *raw)
{
    Img m;
    if (!img_load(&m, data, size)) return false;
    printf("%s %dx%d bpp=%d method=0x%02x payload=%u f24=%d f26=%d crc=%08x\n", label, m.width, m.height, m.bpp,
           (unsigned)m.method, (unsigned)m.payload, m.field24, m.field26,
           (unsigned)SDL_crc32(0, m.pixels, m.pixel_bytes));
    bool ok = !raw || fwrite(m.pixels, 1, m.pixel_bytes, raw) == m.pixel_bytes || SDL_SetError("write failed");
    img_free(&m);
    return ok;
}

static int cmd_img_dump(Vfs *vfs, const char *raw_path)
{
    FILE *raw = NULL;
    if (raw_path && !(raw = fopen(raw_path, "wb"))) {
        SDL_SetError("cannot write");
        return fail(raw_path);
    }
    int failures = 0;
    char label[600];
    for (int i = 0; i < vfs_count(vfs); i++) {
        const char *path = vfs_path(vfs, i), *dot = SDL_strrchr(path, '.');
        if (!dot || (SDL_strcmp(dot, ".IMG") != 0 && SDL_strcmp(dot, ".GFX") != 0)) continue;
        size_t size, offset = 0;
        Uint8 *data = vfs_read(vfs, path, &size);
        if (!data) {
            failures += fail(path);
            continue;
        }
        Chunk chunk;
        for (int n = 0; chunk_next(data, size, &offset, &chunk); n++) {
            SDL_snprintf(label, sizeof label, "%s#%d", path, n);
            if (chunk.kind == CHUNK_IMG && !dump_image(label, chunk.data, chunk.size, raw)) failures += fail(label);
        }
        if (offset != size) failures += fail(path);
        SDL_free(data);
    }

    size_t size;
    int count = 0;
    Uint8 *exe = vfs_read(vfs, "SETUP/MP123.EXE", &size);
    PeResource *res = exe ? pe_resources(exe, size, &count) : NULL;
    if (!res) failures += fail("SETUP/MP123.EXE");
    for (int i = 0; i < count; i++) {
        if (SDL_strcmp(res[i].type, "IMAGE") != 0) continue;
        SDL_snprintf(label, sizeof label, "SETUP/MP123.EXE:IMAGE/%d", res[i].id);
        if (!dump_image(label, res[i].data, res[i].size, raw)) failures += fail(label);
    }
    SDL_free(res);
    SDL_free(exe);
    if (raw && fclose(raw) != 0) failures++;
    return failures ? 1 : 0;
}

int main(int argc, char **argv)
{
#ifdef _WIN32
    _setmode(_fileno(stdout), _O_BINARY); /* same bytes on every platform */
#endif
    const char *command = argc > 2 ? argv[1] : "";
    bool ls = SDL_strcmp(command, "ls") == 0 && argc == 3;
    bool cat = SDL_strcmp(command, "cat") == 0 && argc == 4;
    bool img = SDL_strcmp(command, "img-dump") == 0 &&
               (argc == 3 || (argc == 5 && SDL_strcmp(argv[3], "--raw") == 0));
    if (!ls && !cat && !img) {
        fputs(usage, stderr);
        return 2;
    }
    Vfs *vfs = vfs_open(argv[2]);
    if (!vfs) return fail(argv[2]);
    int status = ls ? cmd_ls(vfs) : cat ? cmd_cat(vfs, argv[3]) : cmd_img_dump(vfs, argc == 5 ? argv[4] : NULL);
    vfs_close(vfs);
    return status;
}
