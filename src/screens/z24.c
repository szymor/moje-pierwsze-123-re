/* Task 24: guess the number in the box, with a curtain over those that it cannot be. The disc numbers it 25.
 * docs/tasks/Z24.md. */
#include "screens/screens.h"
#include "screens/task.h"

enum { NUMBERS = 15, SIGNS = 3, BLINK = 16, CURTAIN_PERIOD = 11 };
enum { SHOWING = 1000, SHOW_PERIOD = 8, CURTAIN_SPEED = 8, MEET = 320, OPEN_FROM = 324, OPEN_X = 580, CLOSE_FROM = 560 };
enum { OPENING = 200, PUT_IN = 250, CHOOSE_SIGN = 350, GUESS_NUMBER = 550, DRAW_CURTAIN = 650, DONE = 50, RIGHT = 500,
       CLOSED = 700, GUESSED_IT = 800, REMIND = 900, REMINDER = 30 };
enum { CELL_X = 45, CELL_W = 36, FROM_X = 80, SIGN_X = 567, SIGN_Y = 270, SIGN_STEP = 44, SIGN_SIZE = 56 };
enum { CARRY_TOP = 50 };
enum { EQUAL, LESS, MORE };

static const SDL_Rect in_box = { 306, 309, 200, 103 };
static const SDL_Point card_place = { 321, 245 };

typedef struct {
    Task task;             /* task.count is the number in the box */
    Sprite signs[SIGNS], shade, sides, left_half, right_half, box, tiger, numbers[NUMBERS], cards[NUMBERS];
    Tiles tiles;
    bool shown[NUMBERS], signs_shown, sides_shown, box_shown, tiger_shown;
    Anim box_anim, tiger_anim, card_anim;
    int card;              /* the one that has come out of the box, -1 if none */
    int sign_frame[SIGNS], sign_blink[SIGNS];
    int guess, low, high;  /* the curtain leaves low to high */
    int beat;              /* the curtain moves every eleventh drawing */
    int curtain_x;         /* of the right half, while the curtain closes and opens between two rounds; 0 if not */
    bool opens;
    int dragged;
    bool dragging, over;
    SDL_Point pointer;
} Z24;

static void show_numbers(Z24 *z, bool show)
{
    for (int i = 0; i < NUMBERS; i++) z->shown[i] = show;
    tiles_reset(&z->tiles);
}

static void open_range(Z24 *z)
{
    z->low = 1;
    z->high = NUMBERS;
}

static void rest(Z24 *z, bool box)
{
    show_numbers(z, false);
    open_range(z);
    SDL_zeroa(z->sign_frame);
    z->signs_shown = z->tiger_shown = z->dragging = false;
    z->box_shown = box;
    anim_start(&z->box_anim, z->box.count, 0, false);
    anim_start(&z->tiger_anim, z->tiger.count, 0, false);
    z->card = -1;
    z->curtain_x = 0;
}

static void new_round(Game *g, Z24 *z)
{
    z->task.phase = GUESS;
    z->task.step = OPENING;
    z->task.seconds++;
    rest(z, false);
    task_set_buttons(g, 0, 0, 0, 0, 0, 0);
    game_post(g, COMMAND_REDRAW);
}

static void start_part(Game *g, Z24 *z)
{
    z->task.phase = z->task.mode_a ? GUESSED : COUNT;
    z->task.step = START;
    rest(z, true);
    z->sides_shown = true;
    z->guess = z->task.count = 0;
    task_set_buttons(g, 0, 0, 0, 0, 0, 0);
    game_post(g, COMMAND_REDRAW);
}

static bool load(Game *g)
{
    static const int pictures[TASK_BUTTONS] = { 0x179, 0x17A, 0x17B, 0x17D, 0x17E, 0x17F };
    static const char *const sounds[TASK_BUTTONS] = { "DLP21_1", "DLP21_2", "DLP21_3", "DLP21_4", "DLP21_5",
                                                      "DLP21_6" };
    enum { FIRST = SIGNS + 6 };
    Z24 *z = g->screen;
    Sprite *sprites[FIRST + 2 * NUMBERS] = { &z->signs[0], &z->signs[1], &z->signs[2], &z->shade, &z->sides,
                                             &z->left_half, &z->right_half, &z->box, &z->tiger };
    for (int i = 0; i < NUMBERS; i++) {
        sprites[FIRST + i] = z->tiles.sprites[i] = &z->numbers[i];
        sprites[FIRST + NUMBERS + i] = &z->cards[i];
    }
    z->tiles.count = NUMBERS;
    z->task.mode_a = true;
    if (!task_load_buttons(g, &z->task, pictures, sounds) ||
        !task_load_bundle(g, "ZADANIA/Z25.GFX", sprites, SDL_arraysize(sprites)))
        return false;
    g->buttons[2].hidden = true;
    new_round(g, z);
    return true;
}

static void unload(Game *g)
{
    Z24 *z = g->screen;
    Sprite *others[] = { &z->shade, &z->sides, &z->left_half, &z->right_half, &z->box, &z->tiger };
    task_free(&z->task);
    for (size_t i = 0; i < SDL_arraysize(others); i++) sprite_free(others[i]);
    for (int i = 0; i < SIGNS; i++) sprite_free(&z->signs[i]);
    for (int i = 0; i < NUMBERS; i++) {
        sprite_free(&z->numbers[i]);
        sprite_free(&z->cards[i]);
    }
}

/* To the last frame, where the original stops before its time is over. */
static bool draw_once(Game *g, Sprite *s, Anim *a, const SpriteTarget *t)
{
    sprite_draw(s, a->frame, t, 0, 0);
    if (a->frame == a->count - 1) {
        a->step = 0;
        game_post(g, COMMAND_REDRAW);
        return true;
    }
    if (!g->redraw) anim_advance(a);
    return false;
}

static void draw_moving(Game *g, Z24 *z, const SpriteTarget *t)
{
    tiles_draw_moving(g, &z->tiles, t);
    if (z->box_shown && anim_playing(&z->box_anim)) {
        if (draw_once(g, &z->box, &z->box_anim, t) && z->task.count > 0) {
            z->card = z->task.count - 1;
            anim_start(&z->card_anim, z->cards[z->card].count, SPRITE_FPS, true);
        }
    } else if (z->tiger_shown && draw_once(g, &z->tiger, &z->tiger_anim, t)) {
        z->tiger_shown = false;
        z->box_shown = true;
        anim_start(&z->box_anim, z->box.count, 0, false);
    }
    if (z->card >= 0) {
        sprite_draw(&z->cards[z->card], z->card_anim.frame, t, card_place.x, card_place.y);
        if (!g->redraw) anim_advance(&z->card_anim);
    }
    const SpriteTarget bare = { t->pixels, g->background, t->w, t->h, FAULT_NONE, false }; /* not over the still sign */
    for (int i = 0; i < SIGNS; i++)
        if (z->sign_frame[i]) sprite_draw(&z->signs[i], z->sign_frame[i], &bare, 0, 0);
    task_draw(g, &z->task, t);
}

static void draw_scene(Game *g, const SpriteTarget *still)
{
    Z24 *z = g->screen;
    const SpriteTarget here = { still->pixels, still->pixels, still->w, still->h, FAULT_NONE, false };
    SpriteTarget curtain = *still;
    curtain.fault = FAULT_ALL;
    for (int i = 0; i < NUMBERS; i++)
        if (z->shown[i] && !anim_playing(&z->tiles.anims[i])) tiles_draw(&z->tiles, i, &here);
    if (z->low > 1)
        sprite_draw(&z->shade, 0, &curtain, CELL_X + CELL_W * (z->low - 1) - (int)z->shade.width, 0);
    if (z->high < NUMBERS) sprite_draw(&z->shade, 0, &curtain, CELL_X + CELL_W * z->high, 0);
    for (int i = 0; i < SIGNS && z->signs_shown; i++) sprite_draw(&z->signs[i], 0, &here, 0, 0);
    if (z->box_shown && !anim_playing(&z->box_anim)) sprite_draw(&z->box, z->box_anim.frame, &here, 0, 0);
    if (z->sides_shown) sprite_draw(&z->sides, 0, still, 0, 0); /* not over the shade */
    if (!z->dragging) return;
    /* While a number is carried the original draws the buttons twice (0x425d50), and soft parts come out darker. */
    for (int i = 0; i < TASK_BUTTONS; i++)
        if (!g->buttons[i].hidden) button_draw(&g->buttons[i], &here);
    if (z->task.anim.frame == 0) task_draw(g, &z->task, still); /* so is the figure, but only then (0x43c240) */
}

static void draw_curtain(Z24 *z, const SpriteTarget *t, int x)
{
    SpriteTarget here = *t;
    here.fault = FAULT_ALL;
    sprite_draw(&z->right_half, 0, &here, x, 0);
    sprite_draw(&z->left_half, 0, &here, t->w - x - (int)z->left_half.width, 0);
}

static void step_opening(Game *g, Z24 *z, const SpriteTarget *t)
{
    Task *task = &z->task;
    if (task->step >= OPENING) {
        draw_curtain(z, t, task->step + OPEN_FROM - OPENING);
        task->step += CURTAIN_SPEED;
        if (task->step + OPEN_FROM - OPENING < OPEN_X) return;
        z->sides_shown = true;
        task->step = START;
        game_post(g, COMMAND_REDRAW);
    }
    if (task->step > START + 2 || (task->step > START && !task_done(g, task))) return;
    switch (task->step++) {
    case START: break;
    case START + 1:
        task_set_buttons(g, KEEP, KEEP, 1, 0, KEEP, 1);
        task_speak(g, task, "DZ25L0", "DZ21L0");
        break;
    default:
        task_set_buttons(g, 1, 1, 0, 0, 1, 1);
        task_introduce_modes(g, task);
        break;
    }
}

static void speak(Game *g, Task *task, const char *anim, const char *sound)
{
    task_play(g, task, anim, true);
    if (sound) audio_play(&g->audio, sound, VOLUME_FULL);
}

static void say_number(Game *g, Task *task, const char *pattern, int number)
{
    char sound[16];
    SDL_snprintf(sound, sizeof sound, pattern, number);
    task_say(g, task, "Z25_8M", sound);
}

static void buttons_off(Game *g) { task_set_buttons(g, 0, 0, 0, 0, 0, 0); }

static void let_play(Game *g, Z24 *z, int step)
{
    z->task.step = step;
    task_set_buttons(g, !z->task.mode_a, z->task.mode_a, 0, 0, 1, 1);
}

static void figure_guesses(Game *g, Z24 *z)
{
    char anim[16], sound[16];
    z->guess = z->low + task_random(g, z->high - z->low + 1);
    SDL_snprintf(anim, sizeof anim, "Z25LS22%X", (unsigned)z->guess);
    SDL_snprintf(sound, sizeof sound, "DLS22_%d", z->guess);
    speak(g, &z->task, anim, sound);
    tiles_go(&z->tiles, z->guess - 1, true);
}

static void blink_sign(Z24 *z, int sign)
{
    z->sign_blink[sign] = (z->sign_blink[sign] + 1) % BLINK;
    if (z->sign_blink[sign] == BLINK / 2) z->sign_frame[sign] = 1;
    else if (z->sign_blink[sign] == 0) z->sign_frame[sign] = 0;
}

/* The curtain follows the figure's wrong guess, one number at a time. */
static bool move_curtain(Game *g, Z24 *z)
{
    if (z->beat != 0) return false;
    if (z->guess < z->task.count) z->low++;
    else z->high--;
    show_numbers(z, true);
    game_post(g, COMMAND_REDRAW);
    return (z->guess < z->task.count && z->low > z->guess) || z->high < z->guess;
}

static void open_box(Game *g, Z24 *z, const char *name)
{
    task_say(g, &z->task, name, name);
    anim_start(&z->box_anim, z->box.count, SPRITE_FPS, false);
    show_numbers(z, true);
    open_range(z);
}

static void tiger_comes(Z24 *z)
{
    z->card = -1;
    z->box_shown = false;
    z->tiger_shown = true;
    anim_start(&z->tiger_anim, z->tiger.count, SPRITE_FPS, false);
}

/* The six explanations of the signs, after the first guess and as a reminder. */
static void explain_sign(Game *g, Z24 *z, int part)
{
    static const char *const names[] = { "DZ25L4A", "DZ25L4B", "DZ25L4C", "DZ25L4D" };
    z->signs_shown = true;
    if (part % 2 == 0) SDL_zeroa(z->sign_frame);
    if (part == 0) speak(g, &z->task, names[0], names[0]);
    else if (part % 2 == 1) speak(g, &z->task, names[part / 2 + 1], names[part / 2 + 1]);
}

/* First button: the figure guesses, then the player. */
static void step_alone(Game *g, Z24 *z)
{
    Task *task = &z->task;
    int step = task->step, blinking = step >= REMIND ? step - REMIND : step - 304;
    bool nearly = step == 202 || step == 301 || step == 807;
    if (!(nearly ? task_nearly_done(g, task) : task_done(g, task))) {
        if (blinking == 2 || blinking == 4 || blinking == 6) blink_sign(z, blinking / 2 - 1);
        return;
    }
    if (step == 402 && !move_curtain(g, z)) return;
    if (step == 502 && anim_playing(&z->box_anim)) return;
    task->step++;
    switch (step) {
    case 200: speak(g, task, "DZ25L2", "DZ25L2"); break;
    case 201:
    case 806: speak(g, task, "Z25_8O", NULL); break;
    case 202:
    case 807: let_play(g, z, PUT_IN); break;
    case 300:
        buttons_off(g);
        speak(g, task, "Z25_8P", NULL);
        break;
    case 301: speak(g, task, "DZ25L3", "DZ25L3"); break;
    case 302:
    case 403: speak(g, task, "Z25_8K", NULL); break;
    case 303:
    case 404: figure_guesses(g, z); break;
    case 304: case 305: case 306: case 307: case 308: case 309: case 310: explain_sign(g, z, step - 304); break;
    case 900: case 901: case 902: case 903: case 904: case 905: case 906: explain_sign(g, z, step - REMIND); break;
    case 312:
        let_play(g, z, CHOOSE_SIGN);
        task->seconds = 0;
        break;
    case 405: let_play(g, z, CHOOSE_SIGN); break;
    case 907: task->step = CHOOSE_SIGN; break;
    case 400:
        buttons_off(g);
        speak(g, task, "Z25_8A", NULL);
        break;
    case 401:
        tiles_reset(&z->tiles);
        speak(g, task, "DZ25L5", "DZ25L5");
        break;
    case RIGHT:
        buttons_off(g);
        speak(g, task, "Z25_8A", NULL);
        break;
    case 501: open_box(g, z, "DZ25L6"); break;
    case 503: task_say(g, task, "Z25_8D", "DS3"); break;
    case 504:
        buttons_off(g);
        say_number(g, task, "DEND%d", task->count);
        break;
    case 505:
        tiger_comes(z);
        task_say(g, task, "DZ25L7", "DZ25L7");
        break;
    case 506:
        task_play(g, task, "Z25_8M", false);
        z->curtain_x = CLOSE_FROM;
        z->opens = false;
        break;
    case 507: task_say(g, task, "DZ25L8", "DZ25L8"); break;
    case 508:
        task->count = 1 + task_random(g, NUMBERS);
        let_play(g, z, GUESS_NUMBER);
        break;
    case 601: speak(g, task, "Z25_8A", NULL); break;
    case 805:
        tiger_comes(z);
        task_say(g, task, "DZ25L11", "DZ25L11");
        break;
    default: break;
    }
}

/* Second button: one player hides a number and another one guesses. */
static void step_two_players(Game *g, Z24 *z)
{
    Task *task = &z->task;
    int step = task->step++;
    switch (step) {
    case 200: speak(g, task, "Z25_8A", NULL); break;
    case 201: task_say(g, task, "DZ25L12", "DZ25L12"); break;
    case 202:
    case 807:
        task->anim.step = 0;
        let_play(g, z, PUT_IN);
        break;
    case 300:
        buttons_off(g);
        speak(g, task, "Z25_8B", NULL);
        break;
    case 301: task_say(g, task, "Z25DLS21", "DLS21"); break;
    case 302: task_say(g, task, "Z25DLS27", "DLS27"); break;
    case 303:
        let_play(g, z, GUESS_NUMBER);
        task->seconds = 0;
        break;
    case 601: speak(g, task, "Z25_8C", NULL); break;
    case 805:
        tiger_comes(z);
        task_say(g, task, "Z25DLS21", "DLS21");
        break;
    case 806: task_say(g, task, "DZ25L14", "DZ25L14"); break;
    default: break;
    }
}

/* What both have: the player guesses. */
static bool step_guessing(Game *g, Z24 *z)
{
    Task *task = &z->task;
    bool less = z->guess < task->count;
    int step = task->step;
    if (step < 600 || step == 601 || (step >= 805 && step <= 899) || step >= REMIND) return false;
    if (step == DRAW_CURTAIN || step == DRAW_CURTAIN + 1) return true;
    if (step == 802 ? anim_playing(&z->box_anim) : !task_done(g, task)) return true;
    task->step++;
    switch (step) {
    case 600:
        buttons_off(g);
        say_number(g, task, "DLICZ%d", z->guess);
        break;
    case 602: task_say(g, task, less ? "Z25DLS25" : "Z25DLS26", less ? "DLS25" : "DLS26"); break;
    case 603: task_say(g, task, "DZ25L9", "DZ25L9"); break;
    case 604:
        show_numbers(z, true);
        let_play(g, z, DRAW_CURTAIN);
        game_post(g, COMMAND_REDRAW);
        break;
    case CLOSED:
        buttons_off(g);
        audio_play(&g->audio, "DS12", VOLUME_FULL);
        break;
    case 701: speak(g, task, "Z25_8A", NULL); break;
    case 702: task_say(g, task, "Z25DLS27", "DLS27"); break;
    case 703: let_play(g, z, GUESS_NUMBER); break;
    case GUESSED_IT:
        buttons_off(g);
        speak(g, task, "Z25_8B", NULL);
        break;
    case 801: open_box(g, z, "DZ25L10"); break;
    case 803: task_say(g, task, "Z25_8D", "DS3"); break;
    case 804:
        buttons_off(g);
        say_number(g, task, "DEND%d", task->count);
        break;
    default: break;
    }
    return true;
}

/* The numbers come one after the other. */
static void step_showing(Game *g, Z24 *z)
{
    Task *task = &z->task;
    int n = task->step - SHOWING;
    if (g->redraw) return;
    if (n % SHOW_PERIOD == 0) {
        z->shown[n / SHOW_PERIOD] = true;
        tiles_go(&z->tiles, n / SHOW_PERIOD, false);
    }
    if (++task->step == SHOWING + NUMBERS * SHOW_PERIOD) task->step = 200;
}

static bool waits(int step)
{
    return step == PUT_IN || step == CHOOSE_SIGN || step == GUESS_NUMBER;
}

static void step_playing(Game *g, Z24 *z)
{
    Task *task = &z->task;
    if (waits(task->step)) return;
    if (task->step >= SHOWING) {
        step_showing(g, z);
    } else if (task->step == START) {
        if (!task_done(g, task)) return;
        buttons_off(g);
        task->step = SHOWING;
        if (task->mode_a) speak(g, task, "DZ25L1", "DZ25L1");
    } else if (!step_guessing(g, z)) {
        if (task->mode_a) step_alone(g, z);
        else if (task_done(g, task)) step_two_players(g, z);
    }
}

/* Between the two rounds the curtain closes and opens again. */
static void step_curtain(Game *g, Z24 *z, const SpriteTarget *t)
{
    if (g->redraw) return;
    draw_curtain(z, t, z->curtain_x);
    z->curtain_x += z->opens ? CURTAIN_SPEED : -CURTAIN_SPEED;
    if (z->curtain_x < MEET) {
        z->curtain_x = OPEN_FROM;
        z->opens = true;
        z->sides_shown = false;
        game_post(g, COMMAND_REDRAW);
    } else if (z->curtain_x >= OPEN_X) {
        z->curtain_x = 0;
        z->sides_shown = true;
        game_post(g, COMMAND_REDRAW);
    }
}

static void draw(Game *g, const SpriteTarget *t)
{
    Z24 *z = g->screen;
    int phase = z->task.phase;
    z->beat = (z->beat + 1) % CURTAIN_PERIOD;
    if (z->dragging) {
        SDL_Point p = z->pointer;
        p.y = SDL_max(p.y, CARRY_TOP + (int)z->cards[z->dragged].height / 2);
        task_draw_carried(t, &z->cards[z->dragged], 0, p, z->over);
        draw_moving(g, z, t);
        return;
    }
    if (phase == GUESS && z->task.step >= OPENING) {
        step_opening(g, z, t);
        return;
    }
    draw_moving(g, z, t);
    if (z->curtain_x > 0) step_curtain(g, z, t);
    else if (phase == GUESS) step_opening(g, z, t);
    else if (phase == GUESSED || phase == COUNT) step_playing(g, z);
}

static int number_at(Z24 *z, int x, int y)
{
    for (int i = 0; i < NUMBERS; i++)
        if (sprite_hit(&z->numbers[i], z->tiles.anims[i].frame, 0, 0, x, y)) return i;
    return -1;
}

static bool take(Game *g, Z24 *z, MouseCode code, int x, int y)
{
    int i = number_at(z, x, y);
    if (i >= 0 && code == MOUSE_DOWN) {
        z->shown[i] = false;
        z->dragged = i;
        z->dragging = true;
        z->over = true;
        g->redraw = true;
    }
    return i >= 0;
}

static void carry(Game *g, Z24 *z, MouseCode code, int x, int y)
{
    z->over = SDL_PointInRect(&(SDL_Point){ x, y }, &in_box);
    if (code != MOUSE_UP) return;
    z->dragging = false;
    z->shown[z->dragged] = true;
    g->redraw = true;
    audio_play(&g->audio, z->over ? "DS12" : "DS2", VOLUME_FULL);
    if (!z->over) return;
    z->task.count = z->dragged + 1;
    z->task.step += DONE;
}

static bool choose_sign(Game *g, Z24 *z, MouseCode code, int x, int y)
{
    Task *task = &z->task;
    int sign = -1;
    bool active = false;
    for (int i = 0; i < SIGNS; i++) {
        int top = SIGN_Y + SIGN_STEP * i;
        if (x < SIGN_X || x >= SIGN_X + SIGN_SIZE || y <= top || y >= top + SIGN_SIZE) continue;
        active = true;
        if (code != MOUSE_DOWN) continue;
        sign = i;
        break;
    }
    if (sign < 0) return active;
    if (sign != (z->guess == task->count ? EQUAL : z->guess < task->count ? LESS : MORE)) {
        speak(g, task, "Z25_8I", "DS2");
        task_speak(g, task, "Z25DLS23", "DLS23");
    } else if (sign == EQUAL) {
        speak(g, task, "Z25_8D", "DS3");
        task->step = RIGHT;
    } else {
        audio_play(&g->audio, "DS12", VOLUME_FULL);
        task->step += DONE;
    }
    return true;
}

static bool guess(Game *g, Z24 *z, MouseCode code, int x, int y)
{
    int i = number_at(z, x, y);
    if (code == MOUSE_DOWN) {
        if (i < 0) {
            audio_play(&g->audio, "DS2", VOLUME_FULL);
        } else {
            z->guess = i + 1;
            tiles_start(&z->tiles, i, true);
            if (z->guess == z->task.count) z->task.step = GUESSED_IT;
            else z->task.step += DONE;
        }
    }
    return i >= 0;
}

/* The curtain follows the mouse; wherever it is let go, it goes to its place. */
static void pull_curtain(Game *g, Z24 *z, MouseCode code, int x)
{
    int cell = (x - FROM_X) / CELL_W;
    z->task.step = DRAW_CURTAIN + 1;
    g->redraw = true;
    if (z->guess < z->task.count) {
        z->low = SDL_clamp(cell + 3, 1, z->high + 1);
        if (code == MOUSE_UP) z->low = z->guess + 1;
    } else {
        z->high = SDL_min(SDL_max(cell + 1, z->low - 1), NUMBERS);
        if (code == MOUSE_UP) z->high = z->guess - 1;
    }
    if (code == MOUSE_UP) z->task.step = CLOSED;
}

static bool mouse(Game *g, MouseCode code, int x, int y)
{
    Z24 *z = g->screen;
    Task *task = &z->task;
    bool active = false;
    if (code == MOUSE_DOUBLE) code = MOUSE_DOWN;
    task->seconds = 0;
    z->pointer = (SDL_Point){ x, y };
    if (z->dragging) {
        carry(g, z, code, x, y);
        return false;
    }
    if (z->curtain_x == 0 && (task->phase == GUESSED || task->phase == COUNT)) {
        switch (task->step) {
        case PUT_IN: active = take(g, z, code, x, y); break;
        case CHOOSE_SIGN: active = choose_sign(g, z, code, x, y); break;
        case GUESS_NUMBER: active = guess(g, z, code, x, y); break;
        case DRAW_CURTAIN:
        case DRAW_CURTAIN + 1:
            pull_curtain(g, z, code, x);
            active = true;
            break;
        default: break;
        }
    }
    if (z->dragging) return active;
    return task_mouse(g, task, code, x, y) || active;
}

static int command(Game *g, int number)
{
    Z24 *z = g->screen;
    switch (number) {
    case COMMAND_MODE_A:
    case COMMAND_MODE_B:
        z->task.mode_a = number == COMMAND_MODE_A;
        start_part(g, z);
        break;
    case COMMAND_NEW:
        new_round(g, z);
        g->redraw = true;
        break;
    case COMMAND_BACK: return g->settings.menu;
    default: break;
    }
    return 0;
}

static void second(Game *g)
{
    Task *task = &((Z24 *)g->screen)->task;
    if (task->phase != GUESSED || task->step != CHOOSE_SIGN || ++task->seconds < REMINDER) return;
    task_play(g, task, "Z25_8N", true);
    task->step = REMIND;
    task->seconds = 0;
}

static void describe(Game *g, char *out, size_t size)
{
    Z24 *z = g->screen;
    task_describe(&z->task, out, size);
    size_t used = SDL_strlen(out);
    SDL_snprintf(out + used, size - used, " guess=%d range=%d-%d", z->guess, z->low, z->high);
}

const ScreenClass z24_screen = { sizeof(Z24), load, unload, mouse, command, second, draw_scene, draw, describe };
