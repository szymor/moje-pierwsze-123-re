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

enum { BLOCKS = 20, BLOCK_W = SCREEN_W / BLOCKS, BLOCK_H = SCREEN_H / BLOCKS };

static SDL_IOStream *record, *blocks;
static struct { int from, to, every; char folder[1024]; } pictures;

/* CRC-32, eight bytes at a time. SDL's takes 10 ms for a frame. */
static Uint32 checksum(const Uint16 *pixels, size_t n)
{
    static Uint32 table[8][256];
    if (!table[0][1]) {
        for (Uint32 i = 0; i < 256; i++) {
            Uint32 c = i;
            for (int k = 0; k < 8; k++) c = c >> 1 ^ (c & 1 ? 0xEDB88320u : 0);
            table[0][i] = c;
        }
        for (int t = 1; t < 8; t++) {
            for (int i = 0; i < 256; i++) table[t][i] = table[t - 1][i] >> 8 ^ table[0][table[t - 1][i] & 255];
        }
    }
    Uint32 c = ~0u;
    for (size_t i = 0; i + 4 <= n; i += 4) {
        Uint32 a = c ^ (pixels[i] | (Uint32)pixels[i + 1] << 16), b = pixels[i + 2] | (Uint32)pixels[i + 3] << 16;
        c = table[7][a & 255] ^ table[6][a >> 8 & 255] ^ table[5][a >> 16 & 255] ^ table[4][a >> 24] ^
            table[3][b & 255] ^ table[2][b >> 8 & 255] ^ table[1][b >> 16 & 255] ^ table[0][b >> 24];
    }
    return ~c;
}

static void write_blocks(const Uint16 *frame)
{
    static Uint32 last[BLOCKS * BLOCKS];
    Uint16 block[BLOCK_W * BLOCK_H];
    for (int i = 0; i < BLOCKS * BLOCKS; i++) {
        const Uint16 *from = frame + i / BLOCKS * BLOCK_H * SCREEN_W + i % BLOCKS * BLOCK_W;
        for (int y = 0; y < BLOCK_H; y++) SDL_memcpy(block + y * BLOCK_W, from + y * SCREEN_W, BLOCK_W * sizeof *block);
        Uint32 sum = checksum(block, SDL_arraysize(block));
        if (sum != last[i]) SDL_IOprintf(blocks, "%d %08x\n", i, (unsigned)sum);
        last[i] = sum;
    }
}

static void step(Game *g)
{
    game_step(g);
    int n = (int)g->steps;
    if (pictures.every && n >= pictures.from && n <= pictures.to && (n - pictures.from) % pictures.every == 0) {
        char path[1100];
        SDL_snprintf(path, sizeof path, "%s/%06d.bmp", pictures.folder, n);
        window_save(g->frame, path);
    }
    if (blocks) write_blocks(g->frame);
    if (!record) return;
    char state[STATE_SIZE];
    game_describe(g, state, sizeof state);
    SDL_IOprintf(record, "%08x %d %s\n", (unsigned)checksum(g->frame, SCREEN_PIXELS), (int)g->steps,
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
    } else if (SDL_strcmp(verb, "blocks") == 0) {
        if (blocks) SDL_CloseIO(blocks);
        blocks = SDL_IOFromFile(rest, "w");
        return blocks != NULL;
    } else if (SDL_strcmp(verb, "frames") == 0) {
        return SDL_sscanf(rest, "%d %d %d %1023[^\n]", &pictures.from, &pictures.to, &pictures.every, pictures.folder) == 4 &&
               pictures.every > 0;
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
    if (blocks) SDL_CloseIO(blocks);
    record = blocks = NULL;
    SDL_free(text);
    return ok;
}
