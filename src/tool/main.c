/* mp123tool: checks and dumps without a window. */
#include <stdio.h>
#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif

#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>

#include "formats/avi.h"
#include "formats/chunk.h"
#include "formats/img.h"
#include "formats/pe.h"
#include "formats/res.h"
#include "formats/sprite.h"
#include "vfs/vfs.h"

static const char usage[] =
    "usage: mp123tool COMMAND DATA [...]\n"
    "DATA is the disc image (.iso) or a folder with a copy of the disc.\n"
    "  ls DATA                   every file: path, size, CRC-32\n"
    "  cat DATA PATH             one file to standard output\n"
    "  img-dump DATA [--raw F]   every picture, one line each; --raw also writes all pixels to F\n"
    "  sprite-dump DATA          every animation, with checksums of each frame\n"
    "  res-dump DATA             every resource of the EXE, with the font and cursors decoded\n"
    "  avi-dump DATA             the videos' streams, with checksums of their undecoded contents\n";

static int fail(const char *what)
{
    fprintf(stderr, "mp123tool: %s: %s\n", what, SDL_GetError());
    return 1;
}

/* CRC-32 as in zip files. SDL_crc32() gives the same result bit by bit, too slow for whole screens. */
static Uint32 crc32_of(const void *data, size_t size)
{
    static Uint32 table[256];
    if (!table[1])
        for (Uint32 i = 0; i < 256; i++) {
            Uint32 c = i;
            for (int bit = 0; bit < 8; bit++) c = c >> 1 ^ (c & 1 ? 0xEDB88320u : 0);
            table[i] = c;
        }
    Uint32 crc = 0xFFFFFFFFu;
    for (const Uint8 *p = data; size--; p++) crc = crc >> 8 ^ table[(crc ^ *p) & 0xFF];
    return ~crc;
}

static int cmd_ls(Vfs *vfs)
{
    for (int i = 0; i < vfs_count(vfs); i++) {
        size_t size;
        Uint8 *data = vfs_read(vfs, vfs_path(vfs, i), &size);
        if (!data) return fail(vfs_path(vfs, i));
        printf("%s %llu %08x\n", vfs_path(vfs, i), (unsigned long long)size, (unsigned)crc32_of(data, size));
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
           (unsigned)crc32_of(m.pixels, m.pixel_bytes));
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

enum { SCREEN_W = 640, SCREEN_H = 480 };

/* Draw the frames in order on a fixed pattern and print checksums of rows and screen. */
static bool dump_sprite(const char *label, const Uint8 *data, size_t size)
{
    static Uint16 background[SCREEN_W * SCREEN_H], screen[SCREEN_W * SCREEN_H];
    static const char kinds[][5] = { "IMG ", "ASPR", "ACSP", "SPRT" };
    Sprite s;
    if (!sprite_load(&s, data, size)) return false;
    for (int i = 0; i < SCREEN_W * SCREEN_H; i++)
        screen[i] = background[i] = (Uint16)(i % SCREEN_W * 3 + i / SCREEN_W * 1237);
    SpriteTarget t = { screen, background, SCREEN_W, SCREEN_H, FAULT_NONE, false };
    printf("%s %s %ux%u frames=%d/%u\n", label, kinds[s.kind], (unsigned)s.width, (unsigned)s.height, s.count,
           (unsigned)s.declared);
    for (int i = 0; i < s.count; i++) {
        const SpriteFrame *f = &s.frames[i];
        printf("  %d %d,%d %dx%d size=%u", i, f->x, f->y, f->w, f->h, (unsigned)f->size);
        const Uint8 *rows;
        size_t rows_size;
        if (!sprite_rows(&s, i, &rows, &rows_size)) {
            puts(" damaged");
            continue;
        }
        Uint32 crc = crc32_of(rows, rows_size);
        sprite_show(&s, i, &t, 0, 0);
        printf(" rows=%08x screen=%08x\n", (unsigned)crc, (unsigned)crc32_of(screen, sizeof screen));
    }
    sprite_free(&s);
    return true;
}

static int cmd_sprite_dump(Vfs *vfs)
{
    int failures = 0;
    char label[600];
    for (int i = 0; i < vfs_count(vfs); i++) {
        const char *path = vfs_path(vfs, i), *dot = SDL_strrchr(path, '.');
        bool seq = dot && SDL_strcmp(dot, ".SEQ") == 0;
        if (!seq && !(dot && SDL_strcmp(dot, ".GFX") == 0)) continue;
        size_t size, offset = 0;
        Uint8 *data = vfs_read(vfs, path, &size);
        if (!data) {
            failures += fail(path);
            continue;
        }
        Chunk chunk;
        if (seq) {
            if (size && !dump_sprite(path, data, size)) failures += fail(path);
        } else {
            for (int n = 0; chunk_next(data, size, &offset, &chunk); n++) {
                SDL_snprintf(label, sizeof label, "%s#%d", path, n);
                if (chunk.kind != CHUNK_IMG && !dump_sprite(label, chunk.data, chunk.size)) failures += fail(label);
            }
            if (offset != size) failures += fail(path);
        }
        SDL_free(data);
    }
    size_t size;
    int count = 0;
    Uint8 *exe = vfs_read(vfs, "SETUP/MP123.EXE", &size);
    PeResource *res = exe ? pe_resources(exe, size, &count) : NULL;
    if (!res) failures += fail("SETUP/MP123.EXE");
    for (int i = 0; i < count; i++) {
        if (SDL_strcmp(res[i].type, "ANISPRITE") != 0) continue;
        SDL_snprintf(label, sizeof label, "SETUP/MP123.EXE:ANISPRITE/%d", res[i].id);
        if (!dump_sprite(label, res[i].data, res[i].size)) failures += fail(label);
    }
    SDL_free(res);
    SDL_free(exe);
    return failures ? 1 : 0;
}

static int cmd_res_dump(Vfs *vfs)
{
    size_t size;
    int count = 0, failures = 0;
    Uint8 *exe = vfs_read(vfs, "SETUP/MP123.EXE", &size);
    PeResource *res = exe ? pe_resources(exe, size, &count) : NULL;
    if (!res) failures += fail("SETUP/MP123.EXE");
    for (int i = 0; i < count; i++) {
        const PeResource *r = &res[i];
        if (r->type_id) printf("%d/", r->type_id);
        else printf("%s/", r->type);
        if (r->name[0]) printf("%s", r->name);
        else printf("%d", r->id);
        printf(" language=%d size=%u crc=%08x", r->language, (unsigned)r->size,
               (unsigned)crc32_of(r->data, r->size));
        Font font;
        Cursor c;
        if (SDL_strcmp(r->type, "RASTERFONT") == 0) {
            if (font_load(&font, r->data, r->size))
                printf(" font height=%d first=%d glyphs=%d", font.height, font.first, font.count);
            else failures += fail("font");
        } else if (r->type_id == 1) {
            if (cursor_load(&c, r->data, r->size)) {
                printf(" cursor %dx%d hot=%d,%d rgba=%08x", c.w, c.h, c.hot_x, c.hot_y,
                       (unsigned)crc32_of(c.rgba, (size_t)(4 * c.w * c.h)));
                SDL_free(c.rgba);
            } else failures += fail("cursor");
        }
        putchar('\n');
    }
    SDL_free(res);
    SDL_free(exe);
    return failures ? 1 : 0;
}

static int cmd_avi_dump(Vfs *vfs)
{
    int failures = 0;
    for (int i = 0; i < vfs_count(vfs); i++) {
        const char *path = vfs_path(vfs, i), *dot = SDL_strrchr(path, '.');
        if (!dot || SDL_strcmp(dot, ".AVI") != 0) continue;
        size_t size;
        Uint8 *data = vfs_read(vfs, path, &size);
        Avi avi;
        if (!data || !avi_load(&avi, data, size)) {
            failures += fail(path);
            SDL_free(data);
            continue;
        }
        Uint32 crc = 0, bytes = 0;
        for (int n = 0; n < avi.count; n++) {
            crc = SDL_crc32(crc, data + avi.pictures[n].offset, avi.pictures[n].size);
            bytes += avi.pictures[n].size;
        }
        printf("%s %s %dx%d bits=%d rate=%u/%u frames=%d pictures=%d size=%u crc=%08x\n", path, avi.codec, avi.width,
               avi.height, avi.bits, (unsigned)avi.rate, (unsigned)avi.scale, avi.frames, avi.count, (unsigned)bytes,
               (unsigned)crc);
        printf("  sound freq=%d channels=%d bits=%d size=%u crc=%08x\n", avi.sound.freq, avi.sound.channels,
               (int)SDL_AUDIO_BITSIZE(avi.sound.format), (unsigned)avi.bytes,
               (unsigned)SDL_crc32(0, avi.samples, avi.bytes));
        avi_free(&avi);
        SDL_free(data);
    }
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
    bool sprites = SDL_strcmp(command, "sprite-dump") == 0 && argc == 3;
    bool resources = SDL_strcmp(command, "res-dump") == 0 && argc == 3;
    bool videos = SDL_strcmp(command, "avi-dump") == 0 && argc == 3;
    if (!ls && !cat && !img && !sprites && !resources && !videos) {
        fputs(usage, stderr);
        return 2;
    }
    Vfs *vfs = vfs_open(argv[2]);
    if (!vfs) return fail(argv[2]);
    int status = ls          ? cmd_ls(vfs)
                 : cat       ? cmd_cat(vfs, argv[3])
                 : sprites   ? cmd_sprite_dump(vfs)
                 : resources ? cmd_res_dump(vfs)
                 : videos    ? cmd_avi_dump(vfs)
                             : cmd_img_dump(vfs, argc == 5 ? argv[4] : NULL);
    vfs_close(vfs);
    return status;
}
