#include "screens/task.h"

enum { BLINK_PERIOD = 16, SECONDS_TO_MAP = 30, FIRST_REMINDER = 30, SECOND_REMINDER = 60, MISTAKES = 3 };

bool task_load(Game *g, Task *t) { return task_load_modes(g, t, COMMAND_MODE_A, "DLPP1", "DLPP2"); }

bool task_load_modes(Game *g, Task *t, int picture, const char *sound_a, const char *sound_b)
{
    const int pictures[TASK_BUTTONS] = { picture, picture + 1, COMMAND_REPEAT, COMMAND_AGAIN, COMMAND_NEW, COMMAND_BACK };
    const char *const sounds[TASK_BUTTONS] = { sound_a, sound_b, "DLPP3", "DLPP4", "DLPP5", "DLPP6" };
    return task_load_buttons(g, t, pictures, sounds);
}

bool task_load_buttons(Game *g, Task *t, const int *pictures, const char *const *sounds)
{
    for (int i = 0; i < TASK_BUTTONS; i++) {
        Button *b = game_add_button(g, pictures[i], sounds[i]);
        if (!b) return false;
        b->command = COMMAND_MODE_A + i;
    }
    task_set_buttons(g, 0, 0, 0, 0, 0, 0);
    Sint32 *progress = &g->progress[g->current / SCREEN_TASK - 1];
    *progress = SDL_max(*progress, PROGRESS_OPENED);
    t->layer = (SpriteLayer){ SDL_calloc(SCREEN_PIXELS, sizeof(Uint16)), SDL_calloc(SCREEN_PIXELS, 1), SCREEN_W,
                              SCREEN_H };
    return t->layer.pixels && t->layer.weight;
}

void task_free(Task *t)
{
    sprite_free(&t->figure);
    SDL_free(t->layer.pixels);
    SDL_free(t->layer.weight);
}

void task_play(Game *g, Task *t, const char *name, bool moving)
{
    char path[32], copy[16];
    size_t size;
    SDL_strlcpy(copy, name, sizeof copy); /* name may be t->name */
    SDL_snprintf(path, sizeof path, "SEQ/%s.SEQ", copy);
    sprite_free(&t->figure);
    Uint8 *data = vfs_read_game(g->vfs, path, &size);
    /* Some files are not on the disc and one is empty; then the figure speaks in its last pose. */
    if (!data || !sprite_load(&t->figure, data, size)) SDL_Log("%s: %s", path, SDL_GetError());
    else sprite_layer_clear(&t->figure, &t->layer);
    SDL_free(data);
    anim_start(&t->anim, t->figure.count, moving ? SPRITE_FPS : 0, false);
    SDL_strlcpy(t->name, copy, sizeof t->name);
    t->name_spoken = false;
    game_post(g, COMMAND_REDRAW);
}

bool task_done(const Game *g, const Task *t)
{
    return !g->redraw && !audio_playing(&g->audio) && !anim_playing(&t->anim);
}

void task_replay(Game *g, Task *t)
{
    anim_start(&t->anim, t->figure.count, SPRITE_FPS, false);
    game_post(g, COMMAND_REDRAW);
}

bool task_done_at(const Game *g, Task *t, int frame)
{
    if (t->anim.frame != frame && anim_playing(&t->anim)) return false;
    t->anim.step = 0;
    return !audio_playing(&g->audio);
}

bool task_nearly_done(const Game *g, Task *t) { return task_done_at(g, t, t->anim.count - 2); }

void task_set_buttons(Game *g, int b1, int b2, int b3, int b4, int b5, int b6)
{
    const int on[TASK_BUTTONS] = { b1, b2, b3, b4, b5, b6 };
    for (int i = 0; i < TASK_BUTTONS; i++)
        if (on[i] != KEEP) button_set(&g->buttons[i], on[i] ? BUTTON_NORMAL : BUTTON_OFF);
}

void task_hide_modes(Game *g) { g->buttons[0].hidden = g->buttons[1].hidden = true; }

static void interrupt(Game *g, Task *t, int phase)
{
    for (int i = 0; i < TASK_BUTTONS; i++) t->saved_buttons[i] = g->buttons[i].state;
    task_set_buttons(g, 0, 0, 0, 0, 0, 0);
    t->saved_phase = t->phase;
    t->saved_step = t->step;
    SDL_strlcpy(t->saved_name, t->name, sizeof t->saved_name);
    t->phase = phase;
    t->step = 0;
}

static void resume(Game *g, Task *t)
{
    t->phase = t->saved_phase;
    t->step = t->saved_step;
    if (t->name[0] && t->saved_name[0] && SDL_strcmp(t->name, t->saved_name) != 0)
        task_play(g, t, t->saved_name, false);
    for (int i = 0; i < TASK_BUTTONS; i++) button_set(&g->buttons[i], t->saved_buttons[i]);
    game_post(g, COMMAND_REDRAW);
}

void task_speak(Game *g, Task *t, const char *anim, const char *sound)
{
    interrupt(g, t, PHASE_SPEAK);
    SDL_strlcpy(t->speak_anim, anim, sizeof t->speak_anim);
    SDL_strlcpy(t->speak_sound, sound, sizeof t->speak_sound);
    /* The original remembers where the name is, not what it is, and the new name has just gone to the same place. So
     * after a speech that follows another one the figure keeps its last pose (0x43d840). */
    if (t->name_spoken) SDL_strlcpy(t->saved_name, anim, sizeof t->saved_name);
}

void task_say(Game *g, Task *t, const char *anim, const char *sound)
{
    task_speak(g, t, anim, sound);
    t->saved_name[0] = 0;
}

void task_introduce_modes(Game *g, Task *t) { interrupt(g, t, PHASE_INTRODUCE); }

void task_introduce_third(Game *g, Task *t)
{
    interrupt(g, t, PHASE_INTRODUCE_THIRD);
    t->saved_name[0] = 0; /* the figure keeps its pose */
}

static void step_speak(Game *g, Task *t)
{
    if (!task_done(g, t)) return;
    if (t->step == 0) {
        t->step = 1;
        task_play(g, t, t->speak_anim, true);
        t->name_spoken = true;
        if (t->speak_sound[0]) audio_play(&g->audio, t->speak_sound, VOLUME_FULL);
    } else {
        resume(g, t);
    }
}

/* Steps 0 and 1 start buttons 1 and 2, or step 0 button 3; during the next step they blink. */
static void step_introduce(Game *g, Task *t, int first, int count)
{
    Button *buttons = &g->buttons[first];
    if (!task_done(g, t)) {
        if (t->step == 0) return;
        t->blink = (t->blink + 1) % BLINK_PERIOD;
        if (t->blink == BLINK_PERIOD / 2) button_set(&buttons[t->step - 1], BUTTON_DARK);
        if (t->blink == 0) button_set(&buttons[t->step - 1], BUTTON_LIT);
        return;
    }
    if (t->step > 0) button_set(&buttons[t->step - 1], BUTTON_OFF);
    if (t->step == 0) t->blink = 0;
    if (t->step < count) {
        game_say_button(g, &buttons[t->step]);
        button_set(&buttons[t->step], BUTTON_LIT);
        t->step++;
    } else {
        resume(g, t);
    }
}

static bool part_moves(const TaskPart *p) { return p->from < p->to || p->to == -1; }

static void start_part(Game *g, Task *t)
{
    const TaskPart *p = t->part;
    if (!p->anim && !p->sound && p->from == -1 && p->to == -1) {
        t->anim.step = 0;
        t->phase = t->saved_phase;
        t->step = t->saved_step;
        return;
    }
    if (p->anim) task_play(g, t, p->anim, true);
    anim_go_to(&t->anim, p->from);
    anim_set_rate(&t->anim, part_moves(p) ? SPRITE_FPS : 0);
    if (p->sound) audio_play(&g->audio, p->sound, VOLUME_FULL);
}

void task_play_parts(Game *g, Task *t, const TaskPart *parts)
{
    t->saved_phase = t->phase;
    t->saved_step = t->step;
    t->phase = PHASE_PARTS;
    t->part = parts;
    t->part_waits = false;
    start_part(g, t);
}

/* A part that stands still starts when the recording before it is over; the original does nothing else meanwhile
 * (0x43c240). */
static void step_parts(Game *g, Task *t)
{
    if (!t->part_waits) {
        if (!task_done(g, t) && t->part->to != t->anim.frame) return;
        t->part++;
        t->part_waits = !part_moves(t->part) || t->part->from == -1;
        if (t->part_waits) t->anim.step = 0;
        game_post(g, COMMAND_REDRAW);
    }
    if (t->part_waits && audio_playing(&g->audio)) return;
    t->part_waits = false;
    start_part(g, t);
}

bool task_mouse(Game *g, Task *t, MouseCode code, int x, int y)
{
    if (code == MOUSE_RIGHT_DOWN && !task_done(g, t) && t->phase != PHASE_PARTS) {
        t->anim.step = 0;
        audio_stop(&g->audio);
    }
    return game_buttons(g, code, x, y);
}

void task_second(Game *g, Task *t)
{
    t->seconds++;
    if (t->phase != PHASE_FINISHED || t->seconds < SECONDS_TO_MAP) return;
    game_post(g, COMMAND_BACK);
    t->seconds = 0;
}

void task_draw(Game *g, Task *t, const SpriteTarget *target)
{
    if (t->figure.count) {
        if (g->redraw && t->anim.frame == 0) sprite_layer_clear(&t->figure, &t->layer);
        sprite_to_layer(&t->figure, t->anim.frame, &t->layer, t->x, t->y);
        if (!g->redraw) anim_advance(&t->anim);
    }
    sprite_layer_draw(&t->layer, target);
    if (t->phase == PHASE_SPEAK) step_speak(g, t);
    else if (t->phase == PHASE_INTRODUCE) step_introduce(g, t, 0, 2);
    else if (t->phase == PHASE_INTRODUCE_THIRD) step_introduce(g, t, 2, 1);
    else if (t->phase == PHASE_PARTS) step_parts(g, t);
}

void task_finish(Game *g, Task *t)
{
    Sint32 *progress = &g->progress[g->current / SCREEN_TASK - 1];
    *progress = SDL_max(*progress, PROGRESS_FINISHED);
    task_set_buttons(g, 0, 0, 0, 0, 1, 1);
    t->phase = PHASE_FINISHED;
    t->seconds = 0;
}

void task_remove_figure(Task *t)
{
    sprite_free(&t->figure);
    sprite_layer_clear(&t->figure, &t->layer);
}

void task_stand_still(Task *t)
{
    t->anim.frame = 0;
    t->anim.step = 0;
}

void task_draw_carried(const SpriteTarget *t, Sprite *s, int frame, SDL_Point pointer, bool full)
{
    SpriteTarget here = *t;
    here.half = !full;
    int w = (int)s->width, h = (int)s->height, x = pointer.x - w / 2, y = pointer.y - h / 2;
    x = SDL_clamp(x, 0, t->w - w);
    y = SDL_clamp(y, 0, t->h - h);
    sprite_draw(s, frame, &here, x, y);
}

bool task_load_bundle(Game *g, const char *path, Sprite *const *sprites, int count)
{
    size_t size, offset = 0;
    Img img = { 0 };
    Uint8 *data = vfs_read_game(g->vfs, path, &size);
    bool ok = data && game_bundle_next(data, size, &offset, &img, NULL) && game_set_background(g, &img);
    for (int i = 0; ok && i < count; i++) ok = game_bundle_next(data, size, &offset, NULL, sprites[i]);
    img_free(&img);
    SDL_free(data);
    return ok;
}

int task_random(Game *g, int n)
{
    int number = game_random(g) * n / 32767;
    return SDL_min(number, n - 1);
}

void task_random_frame(Game *g, Anim *a) { anim_go_to(a, task_random(g, SDL_max(a->count, 1))); }

int task_scaled(Game *g, int n) { return game_random(g) * n / 32767; }

void task_scatter(Game *g, SDL_Point *places, int i, SDL_Rect area, int w, int h, bool keep)
{
    SDL_Point *p = &places[i];
    for (int other = keep ? 0 : -1; other < i;) {
        if (other >= 0) {
            const SDL_Point *q = &places[other];
            if (p->x + w < q->x || q->x + w < p->x || p->y + h < q->y || q->y + h < p->y) {
                other++;
                continue;
            }
        }
        p->x = area.x + task_scaled(g, area.w);
        p->y = area.y + task_scaled(g, area.h);
        other = 0;
    }
}

void tiles_reset(Tiles *tiles)
{
    for (int i = 0; i < tiles->count; i++) anim_start(&tiles->anims[i], tiles->sprites[i]->count, 0, false);
    tiles->ended = 0;
}

void tiles_draw_moving(Game *g, Tiles *tiles, const SpriteTarget *t)
{
    for (int i = 0; i < tiles->count; i++) {
        if (anim_playing(&tiles->anims[i])) {
            if (tiles_play(g, tiles, i, t)) tiles->ended |= 1u << i;
        } else if (tiles->ended & 1u << i) {
            if (g->redraw) tiles->ended &= ~(1u << i);
            else tiles_draw(tiles, i, t);
        }
    }
}

void tiles_draw(Tiles *tiles, int tile, const SpriteTarget *t)
{
    sprite_draw(tiles->sprites[tile], tiles->anims[tile].frame, t, 0, 0);
}

void tiles_draw_resting(Tiles *tiles, const SpriteTarget *t)
{
    for (int i = 0; i < tiles->count; i++)
        if (!anim_playing(&tiles->anims[i])) tiles_draw(tiles, i, t);
}

bool tiles_play(Game *g, Tiles *tiles, int tile, const SpriteTarget *t)
{
    tiles_draw(tiles, tile, t);
    if (!g->redraw) anim_advance(&tiles->anims[tile]);
    return !anim_playing(&tiles->anims[tile]);
}

int tiles_hit(const Tiles *tiles, int x, int y)
{
    for (int i = 0; i < tiles->count; i++)
        if (sprite_hit(tiles->sprites[i], tiles->anims[i].frame, 0, 0, x, y)) return i;
    return -1;
}

void tiles_start(Tiles *tiles, int tile, bool loop)
{
    tiles_reset(tiles);
    tiles_go(tiles, tile, loop);
}

void tiles_go(Tiles *tiles, int tile, bool loop)
{
    anim_start(&tiles->anims[tile], tiles->sprites[tile]->count, SPRITE_FPS, loop);
}

bool tiles_mouse(Game *g, Task *task, Tiles *tiles, MouseCode code, int x, int y)
{
    int hit = tiles_hit(tiles, x, y);
    if (hit >= 0 && code == MOUSE_DOWN) {
        tiles_start(tiles, hit, false);
        task->step = hit;
        audio_play(&g->audio, "KLIK", VOLUME_FULL);
    }
    return hit >= 0;
}

int task_number(const Game *g) { return g->current / SCREEN_TASK; }

static void name_of(const Game *g, const char *pattern, char *out, size_t size)
{
    SDL_snprintf(out, size, pattern, task_number(g));
}

void task_tell(Game *g, Task *t, const char *pattern)
{
    char name[16];
    name_of(g, pattern, name, sizeof name);
    task_play(g, t, name, true);
    audio_play(&g->audio, name, VOLUME_FULL);
}

void task_tell_aside(Game *g, Task *t, const char *pattern)
{
    char name[16];
    name_of(g, pattern, name, sizeof name);
    task_speak(g, t, name, name);
}

void task_counted(Game *g, Task *t)
{
    char name[16];
    name_of(g, "Z%02d_8M", name, sizeof name);
    task_play(g, t, name, true);
    SDL_snprintf(name, sizeof name, "DLICZ%d", t->step);
    audio_play(&g->audio, name, VOLUME_FULL);
    task_set_buttons(g, KEEP, KEEP, KEEP, 1, KEEP, KEEP);
}

void task_start_result(Game *g, Task *t)
{
    t->phase = RESULT;
    t->step = START;
    task_set_buttons(g, 0, 0, 0, 0, 0, 0);
    g->redraw = true;
}

void task_step_result(Game *g, Task *t)
{
    char anim[16], sound[16];
    if (!task_done(g, t)) return;
    switch (t->step++) {
    case START:
        name_of(g, "Z%02d_8M", anim, sizeof anim);
        SDL_snprintf(sound, sizeof sound, "DEND%d", t->count);
        break;
    case START + 1:
        name_of(g, "Z%02d_8D", anim, sizeof anim);
        SDL_strlcpy(sound, "DS3", sizeof sound);
        break;
    case START + 2:
        name_of(g, t->mode_a ? "Z%dDLS4" : "Z%dDLS3", anim, sizeof anim);
        SDL_strlcpy(sound, t->mode_a ? "DLS4" : "DLS3", sizeof sound);
        break;
    default: task_finish(g, t); return;
    }
    task_play(g, t, anim, true);
    audio_play(&g->audio, sound, VOLUME_FULL);
}

void task_draw_number(Game *g, Anim *a, Sprite *s, const SpriteTarget *t)
{
    sprite_draw(s, a->frame, t, 0, 0);
    if (!g->redraw) anim_advance(a);
}

void task_mistake(Game *g, Task *t)
{
    char name[16];
    if (++t->mistakes < MISTAKES || !t->mode_a) {
        audio_play(&g->audio, "DS2", VOLUME_FULL);
        return;
    }
    t->mistakes = 0;
    name_of(g, "Z%dDLS2", name, sizeof name);
    task_speak(g, t, name, "DLS2");
}

void task_remind(Game *g, Task *t)
{
    char name[16];
    if (t->phase != COUNT) return;
    if (t->mode_a && t->seconds >= SECOND_REMINDER) {
        name_of(g, "Z%dDLS2", name, sizeof name);
        task_speak(g, t, name, "DLS2");
        t->seconds = 0;
    } else if (t->seconds == FIRST_REMINDER) {
        name_of(g, "Z%dDLS1", name, sizeof name);
        task_speak(g, t, name, "DLS1");
        if (!t->mode_a) t->seconds = 0;
    }
}

void task_describe(const Task *t, char *out, size_t size)
{
    SDL_snprintf(out, size, "phase=%d step=%d count=%d mode=%c figure=%s:%d", t->phase, t->step, t->count,
                 t->mode_a ? 'A' : 'B', t->name, t->anim.frame);
}
