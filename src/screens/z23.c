/* Task 23: dominoes, sorted by the number of their dots. docs/tasks/Z23.md. */
#include "screens/screens.h"
#include "screens/task.h"

enum { DOMINOES = 28, SUMS = 13, MOVE_STEPS = 32, MOVING = 1000, FIGURE_Y = -20, EXAMPLE = 5 };
enum { PLAY_A = 250, PLAY_B = 150, PLACED = 50, NONE_LEFT = 400, REMINDER = 30 };
enum { COLUMN_W = 39, TOP = 50, ROW = 49 };

typedef struct {
    SDL_Point at;
    int group, sum;
    bool waiting, hidden;
} Domino;

typedef struct {
    Task task;
    Sprite shade[2], pictures, numbers[SUMS];
    bool shaded[2];        /* the half whose turn it is not */
    Tiles tiles;
    Domino dominoes[DOMINOES];
    int column[SUMS];      /* how many are there already */
    int turn;
    int moving, move_step, move_from; /* the figure's domino; step 0 if none */
    int dragged, lit;
    bool dragging, over;
    SDL_Point pointer;
} Z23;

static const SDL_Rect columns = { 14, 12, 546, 199 };

static SDL_Point column_place(const Z23 *z, int sum)
{
    return (SDL_Point){ 18 + COLUMN_W * sum, TOP + ROW * z->column[sum] };
}

static SDL_Point group_place(int group, int i)
{
    return (SDL_Point){ (group ? 366 : 20) + i % 7 * 38, 290 + i / 7 * 56 };
}

static SDL_Point between(SDL_Point a, SDL_Point b, int n)
{
    return (SDL_Point){ (a.x * (MOVE_STEPS - n) + b.x * n) >> 5, (a.y * (MOVE_STEPS - n) + b.y * n) >> 5 };
}

static int waiting(const Z23 *z)
{
    int n = 0;
    for (int i = 0; i < DOMINOES; i++) n += z->dominoes[i].waiting;
    return n;
}

static void shade(Game *g, Z23 *z, bool left, bool right)
{
    z->shaded[0] = left;
    z->shaded[1] = right;
    game_post(g, COMMAND_REDRAW);
}

static void lay_out(Z23 *z)
{
    SDL_zeroa(z->column);
    z->dragging = false;
    z->lit = -1;
    z->move_step = 0;
    for (int i = 0; i < DOMINOES; i++) {
        Domino *d = &z->dominoes[i];
        d->at = (SDL_Point){ 434 - i % 14 * 19, 108 + i / 14 * 49 };
        d->waiting = true;
        d->hidden = false;
    }
}

static void new_round(Game *g, Z23 *z)
{
    z->task.phase = GUESS;
    z->task.step = START;
    z->task.seconds++;
    lay_out(z);
    task_set_buttons(g, 0, 0, 0, 0, 0, 0);
}

static void start_part(Game *g, Z23 *z)
{
    z->task.phase = z->task.mode_a ? GUESSED : COUNT;
    z->task.step = START;
    lay_out(z);
    g->redraw = true;
}

static bool load(Game *g)
{
    static const int pictures[TASK_BUTTONS] = { 0x179, 0x17A, 0x17B, 0x17D, 0x17E, 0x17F };
    static const char *const sounds[TASK_BUTTONS] = { "DLP21_1", "DLP21_2", "DLP21_3", "DLP21_4", "DLP21_5",
                                                      "DLP21_6" };
    Z23 *z = g->screen;
    Sprite *sprites[3 + SUMS] = { &z->shade[0], &z->shade[1], &z->pictures };
    for (int i = 0; i < SUMS; i++) sprites[3 + i] = z->tiles.sprites[i] = &z->numbers[i];
    z->tiles.count = SUMS;
    z->task.y = FIGURE_Y;
    z->task.mode_a = true;
    for (int low = 0, i = 0; low <= 6; low++)
        for (int high = low; high <= 6; high++) z->dominoes[i++].sum = low + high;
    if (!task_load_buttons(g, &z->task, pictures, sounds) ||
        !task_load_bundle(g, "ZADANIA/Z23.GFX", sprites, SDL_arraysize(sprites)))
        return false;
    g->buttons[2].hidden = true;
    z->shaded[0] = z->shaded[1] = true;
    new_round(g, z);
    return true;
}

static void unload(Game *g)
{
    Z23 *z = g->screen;
    task_free(&z->task);
    sprite_free(&z->shade[0]);
    sprite_free(&z->shade[1]);
    sprite_free(&z->pictures);
    for (int i = 0; i < SUMS; i++) sprite_free(&z->numbers[i]);
}

static void draw_scene(Game *g, const SpriteTarget *still)
{
    Z23 *z = g->screen;
    const SpriteTarget here = { still->pixels, still->pixels, still->w, still->h, FAULT_NONE, false };
    /* The second picture has both frames, and replaces the first. */
    for (int i = 0; i < 2; i++)
        if (z->shaded[i]) sprite_draw(&z->shade[i], 0, still, 0, 0);
    for (int i = 0; i < DOMINOES; i++) {
        const Domino *d = &z->dominoes[i];
        if (!d->hidden) sprite_draw(&z->pictures, i, &here, d->at.x, d->at.y);
    }
    if (z->dragging) task_draw(g, &z->task, still);
}

static void step_opening(Game *g, Z23 *z)
{
    Task *task = &z->task;
    if (task->step > START + 2 || (task->step > START && !task_done(g, task))) return;
    switch (task->step++) {
    case START: break;
    case START + 1: task_speak(g, task, "DZ23L0", "DZ21L0"); break;
    default:
        task_set_buttons(g, 1, 1, 0, 0, 1, 1);
        task_introduce_modes(g, task);
        break;
    }
}

/* Fourteen for each side. In the first mode the figure's example, 0 and 5 dots, is always on its side. */
static void share_out(Game *g, Z23 *z)
{
    int count[2] = { z->task.mode_a, 0 };
    for (int i = 0; i < DOMINOES; i++) {
        Domino *d = &z->dominoes[i];
        d->waiting = d->hidden = true;
        d->group = task_random(g, 2);
        if (z->task.mode_a && i == EXAMPLE) {
            d->group = 0;
            continue;
        }
        if (count[d->group] == DOMINOES / 2) d->group ^= 1;
        count[d->group]++;
    }
    z->task.step = MOVING;
    g->redraw = true;
}

static void step_sharing(Game *g, Z23 *z, const SpriteTarget *t)
{
    Task *task = &z->task;
    int slot[2] = { task->mode_a, 0 }, n = ++task->step - MOVING;
    for (int i = 0; i < DOMINOES; i++) {
        Domino *d = &z->dominoes[i];
        bool example = task->mode_a && i == EXAMPLE;
        SDL_Point at = between(d->at, group_place(d->group, example ? 0 : slot[d->group]++), n);
        sprite_draw(&z->pictures, i, t, at.x, at.y);
        if (n < MOVE_STEPS) continue;
        d->at = at;
        d->hidden = false;
    }
    if (n < MOVE_STEPS) return;
    task->step = START + 2;
    game_post(g, COMMAND_REDRAW);
}

static void put_in_column(Z23 *z, int i)
{
    Domino *d = &z->dominoes[i];
    d->at = column_place(z, d->sum);
    z->column[d->sum]++;
    d->waiting = d->hidden = false;
}

static void start_move(Z23 *z, int domino)
{
    z->moving = domino;
    z->move_step = MOVING; /* it starts with the next drawing */
    z->move_from = z->task.phase;
    z->task.phase = MOVING;
}

static void step_move(Game *g, Z23 *z, const SpriteTarget *t)
{
    if (z->move_step == MOVING && z->moving < 0) {
        z->moving = task_random(g, DOMINOES);
        for (int tries = 0; !z->dominoes[z->moving].waiting || z->dominoes[z->moving].group != 0; tries++) {
            if (tries == DOMINOES) {
                z->task.phase = z->move_from;
                return;
            }
            z->moving = (z->moving + 1) % DOMINOES;
        }
    }
    Domino *d = &z->dominoes[z->moving];
    if (z->move_step == MOVING) d->hidden = g->redraw = true;
    int n = ++z->move_step - MOVING;
    SDL_Point at = between(d->at, column_place(z, d->sum), n);
    sprite_draw(&z->pictures, z->moving, t, at.x, at.y);
    if (n < MOVE_STEPS) return;
    put_in_column(z, z->moving);
    z->task.phase = z->move_from;
    game_post(g, COMMAND_REDRAW);
}

static void say_number(Game *g, int number)
{
    char name[16];
    SDL_snprintf(name, sizeof name, "DLICZ%d", number);
    audio_play(&g->audio, name, VOLUME_FULL);
}

static void speak(Game *g, Task *task, const char *anim, const char *sound)
{
    task_play(g, task, anim, true);
    if (sound) audio_play(&g->audio, sound, VOLUME_FULL);
}

static void let_play(Game *g, Z23 *z, int turn)
{
    Task *task = &z->task;
    z->turn = turn;
    shade(g, z, turn == 1, turn == 0);
    task->step = task->mode_a ? PLAY_A : PLAY_B;
    task->seconds = 0;
    task_set_buttons(g, !task->mode_a, task->mode_a, 0, 0, 1, 1);
}

/* First button: the figure and the player in turn. */
static void step_with_figure(Game *g, Z23 *z)
{
    Task *task = &z->task;
    if (task->step == PLAY_A || task->step > 404 || !task_done(g, task)) return;
    switch (task->step++) {
    case 100:
        task_set_buttons(g, 0, 0, 0, 0, 0, 0);
        speak(g, task, "DZ23L1A", "DZ23L1A");
        shade(g, z, true, true);
        break;
    case 101:
        speak(g, task, "DZ23L1B", "DZ23L1B");
        shade(g, z, false, false);
        share_out(g, z);
        break;
    case 102: task->step = 200; break;
    case 200:
        speak(g, task, "DZ23L2", "DZ23L2");
        shade(g, z, false, false);
        break;
    case 201:
        speak(g, task, "Z23_8C", NULL);
        shade(g, z, false, true);
        break;
    case 202:
        speak(g, task, "DZ23L3", "DZ23L3");
        start_move(z, EXAMPLE);
        break;
    case 203:
    case 303: say_number(g, z->dominoes[z->moving].sum); break;
    case 204:
        speak(g, task, "DZ23L4", "DZ23L4");
        shade(g, z, true, false);
        break;
    case 205:
    case 305: let_play(g, z, 1); break;
    case PLAY_A + PLACED:
        if (!waiting(z)) {
            task->step = NONE_LEFT;
            break;
        }
        task_set_buttons(g, 0, 0, 0, 0, 0, 0);
        speak(g, task, "Z23_8D", "DS3");
        break;
    case 301:
        speak(g, task, "Z23_8M", NULL);
        shade(g, z, false, true);
        break;
    case 302:
        game_post(g, COMMAND_REDRAW);
        start_move(z, -1);
        break;
    case 304: speak(g, task, "Z23_8M", "DZ23L4A"); break;
    case NONE_LEFT:
        shade(g, z, true, true);
        task_set_buttons(g, 0, 0, 0, 0, 0, 0);
        speak(g, task, "Z23_8D", "DS3");
        break;
    case 401: speak(g, task, "Z23_8M", "DLS14"); break;
    case 402: speak(g, task, "DZ23L6", "DZ23L6"); break;
    case 403: speak(g, task, "Z23DLS9", "DLS9"); break;
    case 404: task_set_buttons(g, 1, 1, 0, 0, 1, 1); break;
    default: break;
    }
}

/* Second button: two players. */
static void step_two_players(Game *g, Z23 *z)
{
    Task *task = &z->task;
    if (task->step == PLAY_B || task->step > 403 || !task_done(g, task)) return;
    switch (task->step++) {
    case 100:
        shade(g, z, false, false);
        task_set_buttons(g, 0, 0, 0, 0, 0, 0);
        speak(g, task, "Z23_8A", NULL);
        break;
    case 101:
        share_out(g, z);
        speak(g, task, "DZ23L7", "DZ23L7");
        break;
    case 102: let_play(g, z, 0); break;
    case PLAY_B + PLACED:
        if (!waiting(z)) {
            task->step = NONE_LEFT;
            break;
        }
        task_set_buttons(g, 0, 0, 0, 0, 0, 0);
        speak(g, task, "Z23_8D", "DS3");
        break;
    case 201: speak(g, task, "Z23DLS21", "DLS21"); break;
    case 202: let_play(g, z, !z->turn); break;
    case NONE_LEFT:
        shade(g, z, false, false);
        task_set_buttons(g, 0, 0, 0, 0, 0, 0);
        speak(g, task, "Z23_8B", NULL);
        break;
    case 401: speak(g, task, "Z23_8D", "DS3"); break;
    case 402: speak(g, task, "DZ23L8", "DZ23L8"); break;
    case 403: task_set_buttons(g, 1, 1, 0, 0, 1, 1); break;
    default: break;
    }
}

static void draw(Game *g, const SpriteTarget *t)
{
    Z23 *z = g->screen;
    Task *task = &z->task;
    if (z->dragging) {
        if (g->redraw) return;
        SDL_Point p = z->pointer;
        p.y = SDL_max(p.y, TOP + (int)z->pictures.height / 2);
        task_draw_carried(t, &z->pictures, z->dragged, p, z->over);
        if (z->lit >= 0) tiles_play(g, &z->tiles, z->lit, t);
        return;
    }
    task_draw(g, &z->task, t);
    if (task->phase == MOVING) step_move(g, z, t);
    else if (task->step >= MOVING && (task->phase == GUESSED || task->phase == COUNT)) step_sharing(g, z, t);
    else if (task->phase == GUESS) step_opening(g, z);
    else if (task->phase == GUESSED) step_with_figure(g, z);
    else if (task->phase == COUNT) step_two_players(g, z);
}

static void wrong(Game *g, Task *task, const char *sound)
{
    audio_play(&g->audio, "DS2", VOLUME_FULL);
    task_play(g, task, "Z23_8I", true);
    task_speak(g, task, "Z23DLS19", sound);
}

static bool take(Game *g, Z23 *z, MouseCode code, int x, int y)
{
    for (int i = 0; i < DOMINOES; i++) {
        Domino *d = &z->dominoes[i];
        if (!sprite_hit(&z->pictures, i, d->at.x, d->at.y, x, y)) continue;
        if (code != MOUSE_DOWN) return true;
        if (!d->waiting || d->group != z->turn) {
            wrong(g, &z->task, "DLS20");
            return true;
        }
        z->dragged = i;
        z->dragging = d->hidden = true;
        z->over = false;
        z->lit = -1;
        g->redraw = true;
        return true;
    }
    return false;
}

static void carry(Game *g, Z23 *z, MouseCode code, int x, int y)
{
    z->over = SDL_PointInRect(&(SDL_Point){ x, y }, &columns);
    int sum = z->over ? (x - columns.x) / COLUMN_W : -1, lit = sum < SUMS ? sum : -1;
    if (lit >= 0 && lit != z->lit) tiles_start(&z->tiles, lit, true);
    z->lit = lit;
    if (code != MOUSE_UP) return;
    Domino *d = &z->dominoes[z->dragged];
    z->dragging = d->hidden = false;
    z->lit = -1;
    g->redraw = true;
    if (!z->over) {
        audio_play(&g->audio, "DS2", VOLUME_FULL);
        return;
    }
    say_number(g, sum);
    if (d->sum == sum) {
        put_in_column(z, z->dragged);
        z->task.step += PLACED;
    } else {
        wrong(g, &z->task, "DLS19");
    }
}

static bool mouse(Game *g, MouseCode code, int x, int y)
{
    Z23 *z = g->screen;
    Task *task = &z->task;
    bool active = false;
    if (code == MOUSE_DOUBLE) code = MOUSE_DOWN;
    task->seconds = 0;
    z->pointer = (SDL_Point){ x, y };
    if (z->dragging) {
        carry(g, z, code, x, y);
        return false;
    }
    if ((task->phase == GUESSED && task->step == PLAY_A) || (task->phase == COUNT && task->step == PLAY_B))
        active = take(g, z, code, x, y);
    if (z->dragging) return active;
    return task_mouse(g, task, code, x, y) || active;
}

static int command(Game *g, int number)
{
    Z23 *z = g->screen;
    switch (number) {
    case COMMAND_MODE_A:
    case COMMAND_MODE_B:
        z->task.mode_a = number == COMMAND_MODE_A;
        task_set_buttons(g, !z->task.mode_a, z->task.mode_a, KEEP, KEEP, KEEP, KEEP);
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
    Task *task = &((Z23 *)g->screen)->task;
    if (task->phase != GUESSED || task->step != PLAY_A || ++task->seconds < REMINDER) return;
    task_tell_aside(g, task, "DZ%dL5");
    task->seconds = 0;
}

static void describe(Game *g, char *out, size_t size)
{
    Z23 *z = g->screen;
    task_describe(&z->task, out, size);
    size_t used = SDL_strlen(out);
    SDL_snprintf(out + used, size - used, " turn=%d left=%d", z->turn, waiting(z));
}

const ScreenClass z23_screen = { sizeof(Z23), load, unload, mouse, command, second, draw_scene, draw, describe };
