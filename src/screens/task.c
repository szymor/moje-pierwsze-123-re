#include "screens/task.h"

enum { BLINK_PERIOD = 16, SECONDS_TO_MAP = 30 };

bool task_load(Game *g, Task *t)
{
    static const char *const sounds[TASK_BUTTONS] = { "DLPP1", "DLPP2", "DLPP3", "DLPP4", "DLPP5", "DLPP6" };
    for (int i = 0; i < TASK_BUTTONS; i++)
        if (!game_add_button(g, COMMAND_MODE_A + i, sounds[i])) return false;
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
    /* One file on the disc is empty; then there is speech without a figure. */
    if (!data || !sprite_load(&t->figure, data, size)) SDL_Log("%s: %s", path, SDL_GetError());
    SDL_free(data);
    anim_start(&t->anim, t->figure.count, moving ? SPRITE_FPS : 0, false);
    sprite_layer_clear(&t->figure, &t->layer);
    SDL_strlcpy(t->name, copy, sizeof t->name);
    game_post(g, COMMAND_REDRAW);
}

bool task_done(const Game *g, const Task *t)
{
    return !g->redraw && !audio_playing(&g->audio) && !anim_playing(&t->anim);
}

void task_set_buttons(Game *g, int b1, int b2, int b3, int b4, int b5, int b6)
{
    const int on[TASK_BUTTONS] = { b1, b2, b3, b4, b5, b6 };
    for (int i = 0; i < TASK_BUTTONS; i++)
        if (on[i] != KEEP) button_set(&g->buttons[i], on[i] ? BUTTON_NORMAL : BUTTON_OFF);
}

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
}

void task_introduce_modes(Game *g, Task *t) { interrupt(g, t, PHASE_INTRODUCE); }

static void step_speak(Game *g, Task *t)
{
    if (!task_done(g, t)) return;
    if (t->step == 0) {
        t->step = 1;
        task_play(g, t, t->speak_anim, true);
        audio_play(&g->audio, t->speak_sound, VOLUME_FULL);
    } else {
        resume(g, t);
    }
}

/* Steps 0 and 1 start buttons 1 and 2; during steps 1 and 2 they blink. */
static void step_introduce(Game *g, Task *t)
{
    if (!task_done(g, t)) {
        if (t->step == 0) return;
        t->blink = (t->blink + 1) % BLINK_PERIOD;
        if (t->blink == BLINK_PERIOD / 2) button_set(&g->buttons[t->step - 1], BUTTON_DARK);
        if (t->blink == 0) button_set(&g->buttons[t->step - 1], BUTTON_LIT);
        return;
    }
    if (t->step > 0) button_set(&g->buttons[t->step - 1], BUTTON_OFF);
    if (t->step == 0) t->blink = 0;
    if (t->step < 2) {
        game_say_button(g, &g->buttons[t->step]);
        button_set(&g->buttons[t->step], BUTTON_LIT);
        t->step++;
    } else {
        resume(g, t);
    }
}

bool task_mouse(Game *g, Task *t, MouseCode code, int x, int y)
{
    if (code == MOUSE_RIGHT_DOWN && !task_done(g, t)) {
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
        sprite_layer_draw(&t->layer, target);
        if (!g->redraw) anim_advance(&t->anim);
    }
    if (t->phase == PHASE_SPEAK) step_speak(g, t);
    else if (t->phase == PHASE_INTRODUCE) step_introduce(g, t);
}

void task_finish(Game *g, Task *t)
{
    Sint32 *progress = &g->progress[g->current / SCREEN_TASK - 1];
    *progress = SDL_max(*progress, PROGRESS_FINISHED);
    task_set_buttons(g, 0, 0, 0, 0, 1, 1);
    t->phase = PHASE_FINISHED;
    t->seconds = 0;
}

void task_describe(const Task *t, char *out, size_t size)
{
    SDL_snprintf(out, size, "phase=%d step=%d count=%d mode=%c figure=%s:%d", t->phase, t->step, t->count,
                 t->mode_a ? 'A' : 'B', t->name, t->anim.frame);
}
