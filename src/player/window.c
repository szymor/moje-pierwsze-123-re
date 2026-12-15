#include "player/window.h"

bool window_open(Window *w, const char *title)
{
    if (!SDL_Init(SDL_INIT_VIDEO) ||
        !SDL_CreateWindowAndRenderer(title, SCREEN_W, SCREEN_H, SDL_WINDOW_RESIZABLE, &w->window, &w->renderer))
        return false;
    SDL_SetRenderVSync(w->renderer, 1);
    if (!SDL_SetRenderLogicalPresentation(w->renderer, SCREEN_W, SCREEN_H, SDL_LOGICAL_PRESENTATION_LETTERBOX))
        return false;
    w->texture = SDL_CreateTexture(w->renderer, SDL_PIXELFORMAT_RGB565, SDL_TEXTUREACCESS_STREAMING, SCREEN_W, SCREEN_H);
    return w->texture && SDL_SetTextureScaleMode(w->texture, SDL_SCALEMODE_NEAREST);
}

void window_show(Window *w, const Uint16 *frame)
{
    SDL_UpdateTexture(w->texture, NULL, frame, SCREEN_W * 2);
    SDL_SetRenderDrawColor(w->renderer, 0, 0, 0, 255);
    SDL_RenderClear(w->renderer);
    SDL_RenderTexture(w->renderer, w->texture, NULL, NULL);
    SDL_RenderPresent(w->renderer);
}

void window_smooth(Window *w)
{
    w->smooth = !w->smooth;
    SDL_SetTextureScaleMode(w->texture, w->smooth ? SDL_SCALEMODE_LINEAR : SDL_SCALEMODE_NEAREST);
}

void window_fullscreen(Window *w)
{
    SDL_SetWindowFullscreen(w->window, !(SDL_GetWindowFlags(w->window) & SDL_WINDOW_FULLSCREEN));
}

void window_close(Window *w)
{
    SDL_DestroyTexture(w->texture);
    SDL_DestroyRenderer(w->renderer);
    SDL_DestroyWindow(w->window);
    SDL_zerop(w);
}

bool window_save(Uint16 *frame, const char *path)
{
    SDL_Surface *s = SDL_CreateSurfaceFrom(SCREEN_W, SCREEN_H, SDL_PIXELFORMAT_RGB565, frame, SCREEN_W * 2);
    SDL_Surface *rgb = s ? SDL_ConvertSurface(s, SDL_PIXELFORMAT_BGR24) : NULL;
    bool ok = rgb && SDL_SaveBMP(rgb, path);
    SDL_DestroySurface(rgb);
    SDL_DestroySurface(s);
    return ok;
}
