/* Tests of the engine's parts on hand-made data. */
#include <stdio.h>

#include <SDL3/SDL.h>

#include "engine/anim.h"
#include "engine/button.h"
#include "engine/game.h"

static int failures;
#define CHECK(c) ((c) ? (void)0 : (void)(failures++, fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #c)))

enum { W = 4 };

static void put16(Uint8 **p, unsigned v)
{
    *(*p)++ = (Uint8)v;
    *(*p)++ = (Uint8)(v >> 8);
}

static void put32(Uint8 **p, unsigned v)
{
    put16(p, v & 0xFFFF);
    put16(p, v >> 16);
}

/* SPRT or ASPR; every frame is one row: an empty pixel, then two pixels of 'colour + frame'. */
static bool make(Sprite *s, const char *magic, unsigned run, int frames, unsigned colour)
{
    Uint8 data[512], *p = data + 4;
    SDL_memcpy(data, magic, 4);
    put32(&p, (unsigned)frames);
    put32(&p, W);
    put32(&p, 1);
    for (int i = 0; i < frames; i++) {
        const unsigned head[] = { 0, 0, W, 1, 12 };
        for (int k = 0; k < 5; k++) put32(&p, head[k]);
        const unsigned row[] = { 12, 2, 4, run, colour + (unsigned)i, colour + (unsigned)i };
        for (int k = 0; k < 6; k++) put16(&p, row[k]);
    }
    return sprite_load(s, data, (size_t)(p - data));
}

static void test_anim(void)
{
    Anim a;
    anim_start(&a, 3, GAME_FPS / 2, false); /* half a frame per drawing */
    int seen[8];
    for (int i = 0; i < 8; i++) {
        seen[i] = a.frame;
        anim_advance(&a);
    }
    const int once[] = { 0, 0, 1, 1, 2, 2, 0, 0 };
    CHECK(SDL_memcmp(seen, once, sizeof once) == 0);
    CHECK(!anim_playing(&a) && a.frame == 0);
    anim_start(&a, 3, GAME_FPS, true);
    for (int i = 0; i < 7; i++) anim_advance(&a);
    CHECK(anim_playing(&a) && a.frame == 1);
    anim_stop_at(&a, 9);
    CHECK(!anim_playing(&a) && a.frame == 2);
    anim_start(&a, 0, 9, false);
    CHECK(!anim_playing(&a));
}

static void test_button(void)
{
    Button b = { 0 };
    CHECK(make(&b.sprite, "SPRT", 0x8002, 4, 100));
    button_set(&b, BUTTON_NORMAL);
    CHECK(button_mouse(&b, MOUSE_MOVE, 0, 0) == BUTTON_MISSED);
    CHECK(button_mouse(&b, MOUSE_MOVE, 1, 0) == BUTTON_ENTERED && b.frame == 1);
    CHECK(button_mouse(&b, MOUSE_MOVE, 3, 0) == BUTTON_HIT); /* one past the last pixel counts */
    CHECK(button_mouse(&b, MOUSE_DOWN, 1, 0) == BUTTON_HIT && b.frame == 2);
    CHECK(button_mouse(&b, MOUSE_MOVE, 1, 5) == BUTTON_MISSED && b.state == BUTTON_PRESSED && b.frame == 0);
    CHECK(button_mouse(&b, MOUSE_UP, 2, 0) == BUTTON_CLICKED && b.state == BUTTON_HOVER);
    button_set(&b, BUTTON_OFF);
    CHECK(b.frame == 3 && button_mouse(&b, MOUSE_UP, 2, 0) == BUTTON_MISSED);
    sprite_free(&b.sprite);
}

/* A layer drawn over a background gives the same pixels as drawing straight onto it. */
static void test_layer(void)
{
    Uint16 direct[W], mixed[W], behind[W] = { 0x1234, 0x5678, 0x9ABC, 0xDEF0 }, kept[W] = { 0 };
    Uint8 weight[W] = { 0 };
    Sprite s;
    SpriteLayer layer = { kept, weight, W, 1 };
    SpriteTarget t = { direct, behind, W, 1, FAULT_NONE, false }, u = { mixed, behind, W, 1, FAULT_NONE, false };
    CHECK(make(&s, "ASPR", 127 << 8 | 2, 2, 0x2ACE));
    SDL_memcpy(direct, behind, sizeof behind);
    SDL_memcpy(mixed, behind, sizeof behind);
    CHECK(sprite_draw(&s, 1, &t, 0, 0));
    CHECK(sprite_to_layer(&s, 1, &layer, 0, 0));
    sprite_layer_draw(&layer, &u);
    CHECK(SDL_memcmp(direct, mixed, sizeof direct) == 0);
    CHECK(direct[0] == behind[0] && direct[1] != behind[1] && direct[3] == behind[3]);
    CHECK(sprite_draw(&s, 0, &t, -2, 0) && sprite_draw(&s, 0, &t, W, 0)); /* partly and wholly outside */
    CHECK(!sprite_to_layer(&s, 2, &layer, 0, 0));
    sprite_free(&s);
}

int main(void)
{
    test_anim();
    test_button();
    test_layer();
    if (!failures) puts("ok");
    return failures != 0;
}
