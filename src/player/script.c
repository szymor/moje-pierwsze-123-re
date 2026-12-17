#include "player/script.h"

#include <stdio.h>
#include <string.h>

#include "player/window.h"

enum { MOST_STEPS = 60 * GAME_FPS, STATE_SIZE = 320 };

static bool state_has(Game *g, const char *text)
{
    char state[STATE_SIZE];
    game_describe(g, state, sizeof state);
    return SDL_strstr(state, text) != NULL;
}

static SDL_IOStream *record;

static void step(Game *g)
{
    game_step(g);
    if (!record) return;
    char state[STATE_SIZE];
    game_describe(g, state, sizeof state);
    SDL_IOprintf(record, "%08x %d %s\n", (unsigned)SDL_crc32(0, g->frame, sizeof g->frame), (int)g->steps,
                 state);
}

static void steps(Game *g, int n)
{
    while (n-- > 0) step(g);
}

static bool run_line(Game *g, const char *verb, const char *rest)
{
    static Uint16 frame[SCREEN_PIXELS];
    int x = 0, y = 0;
    bool point = SDL_sscanf(rest, "%d %d", &x, &y) == 2;
    if (SDL_strcmp(verb, "wait") == 0) {
        steps(g, SDL_atoi(rest));
    } else if (SDL_strcmp(verb, "until") == 0) {
        for (int i = 0; !state_has(g, rest); i++) {
            if (i == MOST_STEPS) return SDL_SetError("did not happen");
            step(g);
        }
    } else if (SDL_strcmp(verb, "expect") == 0) {
        if (!state_has(g, rest)) return SDL_SetError("not so");
    } else if (SDL_strcmp(verb, "move") == 0 && point) {
        game_mouse(g, MOUSE_MOVE, x, y);
        steps(g, 1);
    } else if (SDL_strcmp(verb, "press") == 0 && point) {
        game_mouse(g, MOUSE_DOWN, x, y);
        steps(g, 1);
    } else if (SDL_strcmp(verb, "release") == 0 && point) {
        game_mouse(g, MOUSE_UP, x, y);
        steps(g, 1);
    } else if ((SDL_strcmp(verb, "click") == 0 || SDL_strcmp(verb, "rclick") == 0) && point) {
        bool right = verb[0] == 'r';
        game_mouse(g, MOUSE_MOVE, x, y);
        game_mouse(g, right ? MOUSE_RIGHT_DOWN : MOUSE_DOWN, x, y);
        steps(g, 2);
        game_mouse(g, right ? MOUSE_RIGHT_UP : MOUSE_UP, x, y);
        steps(g, 1);
    } else if (SDL_strcmp(verb, "escape") == 0) {
        game_escape(g);
        steps(g, 1);
    } else if (SDL_strcmp(verb, "effects") == 0 || SDL_strcmp(verb, "music") == 0) {
        (verb[0] == 'e' ? game_switch_effects : game_switch_music)(g);
        steps(g, 1);
    } else if (SDL_strcmp(verb, "shot") == 0) {
        SDL_memcpy(frame, g->frame, sizeof frame);
        return window_save(frame, rest);
    } else if (SDL_strcmp(verb, "pointer") == 0) {
        game_output(g, frame);
        return window_save(frame, rest);
    } else if (SDL_strcmp(verb, "record") == 0) {
        if (record) SDL_CloseIO(record);
        record = SDL_IOFromFile(rest, "w");
        return record != NULL;
    } else if (SDL_strcmp(verb, "state") == 0) {
        char state[STATE_SIZE];
        game_describe(g, state, sizeof state);
        printf("%d %s\n", (int)g->steps, state);
    } else {
        return SDL_SetError("unknown command");
    }
    return true;
}

bool script_run(Game *g, const char *path)
{
    char *text = SDL_LoadFile(path, NULL), *next = NULL;
    int number = 0;
    bool ok = text != NULL;
    if (!ok) fprintf(stderr, "mp123: %s\n", SDL_GetError());
    for (char *line = text; ok && line; line = next) {
        number++;
        next = SDL_strchr(line, '\n');
        if (next) *next++ = 0;
        line[strcspn(line, "#\r")] = 0;
        size_t verb = strcspn(line, " ");
        char *rest = line + verb + (line[verb] != 0);
        for (size_t n = SDL_strlen(rest); n && rest[n - 1] == ' '; n--) rest[n - 1] = 0;
        line[verb] = 0;
        if (!*line || run_line(g, line, rest)) continue;
        char state[STATE_SIZE];
        game_describe(g, state, sizeof state);
        fprintf(stderr, "%s:%d: %s %s: %s\n  %s\n", path, number, line, rest, SDL_GetError(), state);
        ok = false;
    }
    if (record) SDL_CloseIO(record);
    record = NULL;
    SDL_free(text);
    return ok;
}
