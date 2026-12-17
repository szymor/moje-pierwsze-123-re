/* Tests of the core on hand-made data; nothing here comes from the disc. */
#include <stdio.h>

#include <SDL3/SDL.h>

#include "formats/avi.h"
#include "formats/chunk.h"
#include "formats/img.h"
#include "formats/pe.h"
#include "formats/res.h"
#include "formats/sprite.h"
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

static void put16s(Uint8 *p, const Uint16 *v, int n)
{
    for (int i = 0; i < n; i++) {
        p[2 * i] = (Uint8)v[i];
        p[2 * i + 1] = (Uint8)(v[i] >> 8);
    }
}

/* A sprite whose frames are one row each, at x = 1, y = 0. */
static size_t make_sprite(Uint8 *p, const char *magic, const Uint16 *const *rows, int frames)
{
    size_t o = 16;
    SDL_memset(p, 0, 16);
    SDL_memcpy(p, magic, 4);
    put32(p + 4, (Uint32)frames);
    put32(p + 8, 8);
    put32(p + 12, 1);
    for (int i = 0; i < frames; i++) {
        Uint32 size = rows[i][0];
        const Uint32 head[] = { 1, 0, 8, 1, size };
        for (int k = 0; k < 5; k++) put32(p + o + 4 * k, head[k]);
        put16s(p + o + 20, rows[i], (int)size / 2);
        o += 20 + size;
    }
    return o;
}

static void test_sprites(void)
{
    enum { W = 8 };
    Uint16 screen[W], back[W];
    for (int i = 0; i < W; i++) screen[i] = back[i] = 0x1111;
    SpriteTarget t = { screen, back, W, 1, FAULT_NONE, false };
    Uint8 data[256];
    Sprite s;

    /* Two skipped pixels, a literal, a run of two, and one pixel at half weight. 0x7FFF is white in 555. */
    static const Uint16 first[] = { 26, 0, 12, 0x0002, 0xFF01, 0x7C10, 0, 0xFF02, 0x7FFF, 0x7F01, 0x7FFF, 0, 0 };
    static const Uint16 one[] = { 22, 0, 12, 0x0002, 0xFF01, 0x7C10, 0, 0xFF02, 0x7FFF, 0x7F01, 0x7FFF };
    static const Uint16 two[] = { 10, 0, 2, 0xFF01, 0x0001 };
    const Uint16 *rows[] = { one, two };
    size_t size = make_sprite(data, "ASPR", rows, 2);
    CHECK(sprite_load(&s, data, size) && s.count == 2 && s.kind == CHUNK_ASPR);
    CHECK(sprite_show(&s, 0, &t, 0, 0));
    CHECK(screen[2] == 0x1111 && screen[3] == 0xF830); /* the top bit of blue lands in green too */
    CHECK(screen[4] == 0xFFFF && screen[5] == 0xFFFF);
    /* red (2*8*128 + 31*8*127)/255 = 131, green (4*8*128 + 31*8*127)/255 = 139, blue (17*8*128 + ...)/255 = 191 */
    CHECK(screen[6] == (131 >> 3 << 11 | 139 >> 2 << 5 | 191 >> 3));
    CHECK(sprite_show(&s, 1, &t, 0, 0) && screen[1] == 1 && screen[3] == 0x1111 && screen[6] == 0x1111);
    CHECK(sprite_show(&s, 0, &t, -4, 0) && screen[0] == 0xFFFF); /* clipped at the left */
    CHECK(sprite_show(&s, 1, &t, 100, 0) && sprite_show(&s, 0, &t, 0, -5));
    CHECK(!sprite_show(&s, 2, &t, 0, 0));
    CHECK(sprite_frame_at(&s, 22050 / 9 + 1, 22050) == 1 && sprite_frame_at(&s, 2000, 22050) == 0);
    CHECK(sprite_frame_at(&s, 1000000, 22050) == 1);
    sprite_free(&s);

    const Uint16 *damaged[] = { first }; /* the row is longer than its runs */
    size = make_sprite(data, "ASPR", damaged, 1);
    CHECK(sprite_load(&s, data, size) && !sprite_show(&s, 0, &t, 0, 0) && s.shown == -1);
    sprite_free(&s);

    static const Uint16 zero[] = { 10, 0, 4, 0, 0 }; /* a run of no pixels must not hang */
    const Uint16 *stuck[] = { zero };
    size = make_sprite(data, "ASPR", stuck, 1);
    CHECK(sprite_load(&s, data, size) && !sprite_show(&s, 0, &t, 0, 0));
    sprite_free(&s);

    /* SPRT: two literals, a run of two, one pixel of background. 565, full weight. */
    static const Uint16 plain[] = { 20, 2, 10, 0x8002, 0x0102, 0x0304, 2, 0xABCD, 0, 1 };
    const Uint16 *sprt[] = { plain };
    size = make_sprite(data, "SPRT", sprt, 1);
    for (int i = 0; i < W; i++) screen[i] = 0x2222;
    CHECK(sprite_load(&s, data, size) && sprite_show(&s, 0, &t, 0, 0));
    CHECK(screen[1] == 0x2222 && screen[2] == 0x0102 && screen[3] == 0x0304 && screen[4] == 0xABCD &&
          screen[5] == 0xABCD && screen[6] == 0x1111 && screen[7] == 0x2222);
    sprite_free(&s);

    CHECK(sprite_load(&s, data, size - 1) && s.count == 0 && s.declared == 1); /* cut off */
    sprite_free(&s);
    CHECK(!sprite_load(&s, data, 15));

    /* ACSP: frame 0 sets pixels 1-2, frame 1 changes only pixel 1 back to the background. */
    static const Uint16 full[] = { 10, 0, 4, 0xFF02, 1, 2 }, delta[] = { 10, 0, 2, 0, 1 };
    const struct { const Uint16 *v; int n; } in[] = { { full, 6 }, { delta, 5 } };
    size_t o = 16;
    SDL_memset(data, 0, sizeof data);
    SDL_memcpy(data, "ACSP", 4);
    data[4] = 2;
    for (int i = 0; i < 2; i++) {
        int codes[32] = { 256 }, n = 1;
        Uint8 raw[16];
        put16s(raw, in[i].v, in[i].n);
        raw[0] = (Uint8)(2 * in[i].n);
        for (int k = 0; k < 2 * in[i].n; k++) codes[n++] = raw[k];
        Uint32 packed = (Uint32)pack9(codes, n, data + o + 32);
        const Uint32 head[] = { 1, 0, 8, 1, packed + 12, (Uint32)(2 * in[i].n), packed, (Uint32)n };
        for (int k = 0; k < 8; k++) put32(data + o + 4 * k, head[k]);
        o += 32 + packed;
    }
    for (int i = 0; i < W; i++) screen[i] = 0x1111;
    CHECK(sprite_load(&s, data, o) && sprite_show(&s, 1, &t, 0, 0)); /* frame 0 is drawn on the way */
    CHECK(screen[1] == 0x1111 && screen[2] == 2 && screen[3] == 0x1111);
    CHECK(sprite_show(&s, 0, &t, 0, 0) && screen[1] == 1 && screen[2] == 2);
    sprite_free(&s);
}

static void test_resources(void)
{
    Uint8 font[10 + 4] = "FONT\2\0A\0\2\0\1\2\3";
    Font f;
    CHECK(font_load(&f, font, sizeof font) && f.height == 2 && f.first == 'A' && f.count == 2 && f.rows[2] == 3);
    CHECK(!font_load(&f, font, sizeof font - 1));

    /* 2x1 cursor, 1 bit per pixel: the left pixel is white, the right one transparent. */
    Uint8 data[44 + 8 + 8] = { 1, 0, 2, 0, 40 };
    put32(data + 8, 2);
    put32(data + 12, 2);
    data[16] = data[18] = 1;
    SDL_memset(data + 48, 255, 3);
    data[52] = 0x80;
    data[56] = 0x40;
    static const Uint8 want[] = { 255, 255, 255, 255, 0, 0, 0, 0 };
    Cursor c;
    CHECK(cursor_load(&c, data, sizeof data) && c.hot_x == 1 && c.hot_y == 2 && c.w == 2 && c.h == 1);
    CHECK(SDL_memcmp(c.rgba, want, sizeof want) == 0);
    SDL_free(c.rgba);
    CHECK(!cursor_load(&c, data, sizeof data - 1));
}

/* A chunk of 32-bit words; the size is filled in. */
static size_t words(Uint8 *p, const char *name, const Uint32 *v, int n)
{
    SDL_memcpy(p, name, 4);
    put32(p + 4, (Uint32)(4 * n));
    for (int i = 0; i < n; i++) put32(p + 8 + 4 * i, v[i]);
    return (size_t)(8 + 4 * n);
}

static size_t list(Uint8 *p, const char *name, size_t inside)
{
    SDL_memcpy(p, "LIST", 4);
    put32(p + 4, (Uint32)inside + 4);
    SDL_memcpy(p + 8, name, 4);
    return inside + 12;
}

static void test_avi(void)
{
    enum { VIDS = 0x73646976, AUDS = 0x73647561, CVID = 0x64697663 };
    const Uint32 main_header[14] = { 100000, 0, 0, 0, 5, 0, 2 }; /* five frames promised, three there */
    const Uint32 video[14] = { VIDS, CVID, 0, 0, 0, 1, 10 }, picture[10] = { 40, 16, 8, 1 | 24 << 16, CVID };
    const Uint32 audio[14] = { AUDS }, sound[4] = { 1 | 1 << 16, 8000, 8000, 1 | 8 << 16 };
    Uint8 file[700] = "RIFF....AVI ";
    size_t n = 24, end;
    n += words(file + n, "avih", main_header, 14);
    end = n + 12;
    end += words(file + end, "strh", video, 14);
    end += words(file + end, "strf", picture, 10);
    n += list(file + n, "strl", end - n - 12);
    end = n + 12;
    end += words(file + end, "strh", audio, 14);
    end += words(file + end, "strf", sound, 4);
    n += list(file + n, "strl", end - n - 12);
    list(file + 12, "hdrl", n - 24);
    size_t movi = n;
    n += 12;
    static const char movie[] = "00dc\3\0\0\0abc\0" "01wb\2\0\0\0de" "00dc\0\0\0\0" "01wb\1\0\0\0f\0" "00dc\2\0\0\0gh";
    SDL_memcpy(file + n, movie, sizeof movie - 1);
    n += sizeof movie - 1;
    list(file + movi, "movi", n - movi - 12);
    put32(file + 4, (Uint32)n - 8);
    Avi avi;
    CHECK(avi_load(&avi, file, n));
    CHECK(SDL_strcmp(avi.codec, "cvid") == 0 && avi.width == 16 && avi.height == 8 && avi.bits == 24);
    CHECK(avi.rate == 10 && avi.scale == 1 && avi.frames == 5 && avi.count == 3);
    CHECK(avi.pictures[0].size == 3 && file[avi.pictures[0].offset] == 'a');
    CHECK(avi.pictures[1].size == 0 && file[avi.pictures[2].offset] == 'g');
    CHECK(avi.sound.freq == 8000 && avi.bytes == 3 && SDL_memcmp(avi.samples, "def", 3) == 0);
    avi_free(&avi);
    for (size_t cut = 0; cut < n; cut++) /* any end: fewer pictures or a refusal, no reading past it */
        if (avi_load(&avi, file, cut)) avi_free(&avi);
    put32(file + movi + 16, 0xFFFFFFFF);
    CHECK(avi_load(&avi, file, n) && avi.count == 1);
    avi_free(&avi);
    CHECK(!avi_load(&avi, (const Uint8 *)"RIFF....WAVE", 12));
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
    test_sprites();
    test_resources();
    test_avi();
    int count;
    CHECK(!pe_resources((const Uint8 *)"MZ", 2, &count));
    if (!failures) puts("core tests passed");
    return failures != 0;
}
