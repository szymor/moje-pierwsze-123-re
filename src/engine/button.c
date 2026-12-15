#include "engine/button.h"

#include "util/bytes.h"

bool sprite_hit(Sprite *s, int frame, int at_x, int at_y, int x, int y)
{
    const Uint8 *row;
    size_t size;
    if (frame < 0 || frame >= s->count) return false;
    const SpriteFrame *f = &s->frames[frame];
    Sint64 dx = (Sint64)x - at_x - f->x, dy = (Sint64)y - at_y - f->y;
    if (dx < 0 || dy < 0 || dx >= f->w || dy >= f->h || !f->size || !sprite_rows(s, frame, &row, &size)) return false;
    for (; dy; dy--) row += rd16(row) ? rd16(row) : 2;
    /* One pixel past the last still counts. */
    return rd16(row) && dx >= rd16(row + 2) / 2 && dx <= rd16(row + 2) / 2 + rd16(row + 4) / 2;
}

void button_set(Button *b, ButtonState state)
{
    static const int frame[] = { 0, 1, 2, 3, 0, 1 };
    b->state = state;
    b->frame = frame[state];
}

ButtonEvent button_mouse(Button *b, MouseCode code, int x, int y)
{
    if (b->state >= BUTTON_OFF) return BUTTON_MISSED;
    if (!sprite_hit(&b->sprite, b->sprite.count > 1, 0, 0, x, y)) {
        /* Dragged off, the button looks normal but still counts as held (0x45e360). */
        if (b->state == BUTTON_PRESSED && code == MOUSE_MOVE) b->frame = 0;
        else button_set(b, BUTTON_NORMAL);
        return BUTTON_MISSED;
    }
    bool entered = b->state == BUTTON_NORMAL;
    if (code == MOUSE_DOWN || code == MOUSE_RIGHT_DOWN || (code == MOUSE_MOVE && b->state == BUTTON_PRESSED))
        button_set(b, BUTTON_PRESSED);
    else button_set(b, BUTTON_HOVER);
    if (code == MOUSE_UP || code == MOUSE_RIGHT_UP) return BUTTON_CLICKED;
    return entered ? BUTTON_ENTERED : BUTTON_HIT;
}

void button_draw(Button *b, const SpriteTarget *t)
{
    if (!b->hidden) sprite_draw(&b->sprite, b->frame, t, 0, 0);
}
