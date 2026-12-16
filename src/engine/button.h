/* Tool bar buttons, docs/re/shell.md. */
#ifndef MP123_ENGINE_BUTTON_H
#define MP123_ENGINE_BUTTON_H

#include "formats/sprite.h"

typedef enum { MOUSE_MOVE = 1, MOUSE_DOWN, MOUSE_UP, MOUSE_DOUBLE, MOUSE_RIGHT_DOWN, MOUSE_RIGHT_UP } MouseCode;

typedef enum {
    BUTTON_NORMAL, BUTTON_HOVER, BUTTON_PRESSED,
    BUTTON_OFF,
    BUTTON_DARK, BUTTON_LIT /* the two halves of blinking; not clickable */
} ButtonState;

typedef struct {
    Sprite sprite;
    int command;       /* also the number of its resource */
    const char *sound; /* said when the pointer arrives */
    ButtonState state;
    int frame;
    bool hidden;       /* drawn by the screen itself, if at all */
} Button;

typedef enum { BUTTON_MISSED, BUTTON_HIT, BUTTON_ENTERED, BUTTON_CLICKED } ButtonEvent;

void button_set(Button *b, ButtonState state);
ButtonEvent button_mouse(Button *b, MouseCode code, int x, int y);
void button_draw(Button *b, const SpriteTarget *t);

/* The original's hit test (0x45da80): between the first and the last drawn pixel of the row. */
bool sprite_hit(Sprite *s, int frame, int at_x, int at_y, int x, int y);
/* Without the gaps inside a row. For SPRT pictures. */
bool sprite_hit_exact(Sprite *s, int frame, int at_x, int at_y, int x, int y);

#endif
