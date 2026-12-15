/* Tests of the core on hand-made data; nothing here comes from the disc. */
#include <stdio.h>

#include <SDL3/SDL.h>

#include "formats/chunk.h"
#include "formats/img.h"
#include "formats/pe.h"
#include "vfs/vfs.h"

static int failures;
#define CHECK(c) ((c) ? (void)0 : (void)(failures++, fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #c)))

/* Pack codes low bit first at the decoder's current width (9 is enough here). */
static size_t pack9(const int *codes, int n, Uint8 *out)
{
    size_t bits = 0;
    SDL_memset(out, 0, (size_t)(9 * n + 7) / 8);
    for (int i = 0; i < n; i++)
        for (int b = 0; b < 9; b++, bits++)
            if (codes[i] >> b & 1) out[bits / 8] |= (Uint8)(1 << bits % 8);
    return (bits + 7) / 8;
}

static bool lzw(const int *codes, int n, const char *want, size_t want_size)
{
    Uint8 in[64], out[64];
    size_t size = pack9(codes, n, in);
    return lzw_decode(in, size, (Uint32)n, out, want_size) && SDL_memcmp(out, want, want_size) == 0;
}

static void test_lzw(void)
{
    const int plain[] = { 256, 'a', 'b', 257, 259 };       /* a b ab aba: the last code is the one being defined */
    CHECK(lzw(plain, 5, "abababa", 7));
    const int quirk[] = { 256, 'a', 257, 257 };            /* first repeat after a clear ends in 0, its entry in 'a' */
    CHECK(lzw(quirk, 4, "aa\0aa", 5));
    const int again[] = { 256, 'a', 'b', 256, 'c', 'd', 257 };
    CHECK(lzw(again, 7, "abcdcd", 6));
    const int range[] = { 256, 'a', 300 };
    CHECK(!lzw(range, 3, "a", 1));
    const int twice[] = { 256, 256 };
    CHECK(!lzw(twice, 2, "", 0));
    CHECK(!lzw(plain, 5, "ababab", 6));                    /* output too long */
    CHECK(!lzw(plain, 5, "abababa?", 8));                  /* output too short */
    Uint8 in[8], out[8];
    size_t size = pack9(plain, 5, in);
    CHECK(!lzw_decode(in, size - 1, 5, out, 7));           /* input too short */
    CHECK(!lzw_decode(in, size, 3, out, 4));               /* input left over */
}

static void put32(Uint8 *p, Uint32 v)
{
    for (int i = 0; i < 4; i++) p[i] = (Uint8)(v >> 8 * i);
}

/* 4x1 picture, 16 bpp, method 2: a run of 3 pixels and one literal. */
static size_t make_img(Uint8 *p)
{
    static const Uint8 body[] = { 0x82, 0x34, 0x12, 0x00, 0x78, 0x56 };
    SDL_memset(p, 0, IMG_HEADER);
    SDL_memcpy(p, "IMG ", 4);
    put32(p + 4, sizeof body);
    put32(p + 8, 8);
    put32(p + 12, 4);
    put32(p + 16, 1);
    p[20] = 16;
    p[22] = 2;
    SDL_memcpy(p + IMG_HEADER, body, sizeof body);
    return IMG_HEADER + sizeof body;
}

static void test_img(void)
{
    static const Uint8 want[] = { 0x34, 0x12, 0x34, 0x12, 0x34, 0x12, 0x78, 0x56 };
    Uint8 data[64];
    size_t size = make_img(data);
    Img m;
    CHECK(img_load(&m, data, size) && m.width == 4 && m.height == 1 && SDL_memcmp(m.pixels, want, 8) == 0);
    img_free(&m);
    for (size_t n = 0; n < size; n++) CHECK(!img_load(&m, data, n));
    data[12] = 5; /* width no longer matches the raw size */
    CHECK(!img_load(&m, data, size));
}

static void test_chunks(void)
{
    Uint8 data[256] = { 0 };
    size_t img = make_img(data), size = img + 16 + 2 * 20 + 3, offset = 0;
    Uint8 *sprite = data + img;
    SDL_memcpy(sprite, "SPRT", 4);
    put32(sprite + 4, 2);
    put32(sprite + 16 + 16, 3);               /* frame 0: 3 bytes */
    put32(sprite + 16 + 20 + 3 + 16, 0);      /* frame 1: none */
    Chunk c;
    CHECK(chunk_next(data, size, &offset, &c) && c.kind == CHUNK_IMG && c.size == img);
    CHECK(chunk_next(data, size, &offset, &c) && c.kind == CHUNK_SPRT && c.size == size - img);
    CHECK(!chunk_next(data, size, &offset, &c) && offset == size);
    offset = img;
    CHECK(!chunk_next(data, size - 1, &offset, &c) && offset == img);
    offset = 4;
    CHECK(!chunk_next(data, size, &offset, &c) && offset == 4);
}

static void dir_record(Uint8 *p, const char *name, int chars, Uint32 sector, Uint32 size, bool directory)
{
    p[0] = (Uint8)((33 + chars + 1) & ~1);
    put32(p + 2, sector);
    put32(p + 10, size);
    p[25] = directory ? 2 : 0;
    p[32] = (Uint8)chars;
    SDL_memcpy(p + 33, name, (size_t)chars);
}

static void test_iso(void)
{
    enum { S = 2048, SECTORS = 22 };
    const char *path = "test_core.iso";
    Uint8 *d = SDL_calloc(SECTORS, S);
    SDL_memcpy(d + 16 * S, "\1CD001", 6);
    dir_record(d + 16 * S + 156, "\0", 1, 18, S, true);
    dir_record(d + 18 * S, "\0", 1, 18, S, true);
    dir_record(d + 18 * S + 34, "\1", 1, 18, S, true);
    dir_record(d + 18 * S + 68, "SETUP", 5, 19, S, true);
    dir_record(d + 18 * S + 106, "README.;1", 9, 20, 5, false);
    dir_record(d + 18 * S + 148, "EMPTY.DAT;1", 11, 20, 0, false);
    dir_record(d + 19 * S, "MP123.EXE;1", 11, 21, 3, false);
    dir_record(d + 19 * S + 44, "README.;1", 9, 21, 4, false);
    SDL_memcpy(d + 20 * S, "hello", 5);
    SDL_memcpy(d + 21 * S, "exe!", 4);
    CHECK(SDL_SaveFile(path, d, SECTORS * S));
    Vfs *v = vfs_open(path);
    CHECK(v != NULL);
    if (v) {
        size_t size = 0;
        CHECK(vfs_count(v) == 4 && SDL_strcmp(vfs_path(v, 0), "EMPTY.DAT") == 0);
        Uint8 *f = vfs_read(v, "\\setup\\mp123.exe", &size);
        CHECK(f && size == 3 && SDL_memcmp(f, "exe", 3) == 0);
        SDL_free(f);
        f = vfs_read(v, "readme", &size);
        CHECK(f && size == 5);
        SDL_free(f);
        f = vfs_read_game(v, "readme", &size); /* the copy under SETUP wins */
        CHECK(f && size == 4);
        SDL_free(f);
        f = vfs_read_game(v, "empty.dat", &size);
        CHECK(f && size == 0);
        SDL_free(f);
        CHECK(!vfs_read(v, "nothing", &size));
        vfs_close(v);
    }
    dir_record(d + 19 * S, "LOOP", 4, 19, S, true); /* a directory inside itself */
    CHECK(SDL_SaveFile(path, d, SECTORS * S) && !vfs_open(path));
    CHECK(SDL_SaveFile(path, d, 100) && !vfs_open(path));
    SDL_RemovePath(path);
    SDL_free(d);
}

int main(void)
{
    test_lzw();
    test_img();
    test_chunks();
    test_iso();
    int count;
    CHECK(!pe_resources((const Uint8 *)"MZ", 2, &count));
    if (!failures) puts("core tests passed");
    return failures != 0;
}
