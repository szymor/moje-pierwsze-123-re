#include "player/disc.h"

#include <SDL3/SDL.h>

/* Looks for the program of the game before opening a folder, which would list all of it. */
static Vfs *try_folder(const char *folder)
{
    static const char *const names[] = { "SETUP/MP123.EXE", "setup/mp123.exe" };
    for (size_t i = 0; i < SDL_arraysize(names); i++) {
        char *path = NULL;
        SDL_asprintf(&path, "%s/%s", folder, names[i]);
        bool there = path && SDL_GetPathInfo(path, NULL);
        SDL_free(path);
        if (there) return vfs_open(folder);
    }
    return NULL;
}

#ifndef SDL_PLATFORM_WINDOWS
static Vfs *try_folders_in(const char *parent, const char *pattern)
{
    int count = 0;
    Vfs *vfs = NULL;
    char **found = SDL_GlobDirectory(parent, pattern, 0, &count);
    for (int i = 0; found && i < count && !vfs; i++) {
        char *path = NULL;
        SDL_asprintf(&path, "%s/%s", parent, found[i]);
        if (path) vfs = try_folder(path);
        SDL_free(path);
    }
    SDL_free(found);
    return vfs;
}
#endif

static Vfs *try_images_in(const char *folder)
{
    int count = 0;
    Vfs *vfs = NULL;
    char **found = SDL_GlobDirectory(folder, "*.iso", SDL_GLOB_CASEINSENSITIVE, &count);
    for (int i = 0; found && i < count && !vfs; i++) {
        char *path = NULL;
        SDL_asprintf(&path, "%s%s", folder, found[i]);
        if (path) vfs = vfs_open(path);
        SDL_free(path);
    }
    SDL_free(found);
    return vfs;
}

static Vfs *try_drives(void)
{
#ifdef SDL_PLATFORM_WINDOWS
    for (char letter = 'D'; letter <= 'Z'; letter++) {
        char path[] = { letter, ':', 0 };
        Vfs *vfs = try_folder(path);
        if (vfs) return vfs;
    }
    return NULL;
#else
    static const char *const parents[] = { "/media", "/mnt", "/run/media" };
    const char *user = SDL_getenv("USER");
    Vfs *vfs = NULL;
    for (size_t i = 0; i < SDL_arraysize(parents) && !vfs; i++) {
        char *own = NULL;
        vfs = try_folders_in(parents[i], "*");
        if (!vfs && user && SDL_asprintf(&own, "%s/%s", parents[i], user) >= 0) vfs = try_folders_in(own, "*");
        SDL_free(own);
    }
    return vfs;
#endif
}

typedef struct {
    char *path, *error;
    SDL_AtomicInt done;
} Choice;

static void SDLCALL chosen(void *data, const char *const *files, int filter)
{
    (void)filter;
    Choice *c = data;
    if (!files) c->error = SDL_strdup(SDL_GetError()); /* errors belong to a thread, and this may be another */
    else if (files[0]) c->path = SDL_strdup(files[0]);
    SDL_SetAtomicInt(&c->done, 1);
}

/* NULL without an error when cancelled. */
static char *ask_for_image(void)
{
    static const SDL_DialogFileFilter filters[] = { { "Obraz płyty (*.iso)", "iso" }, { "Wszystkie pliki", "*" } };
    Choice c = { 0 };
    SDL_PropertiesID p = SDL_CreateProperties();
    SDL_SetStringProperty(p, SDL_PROP_FILE_DIALOG_TITLE_STRING, "Wskaż obraz płyty „Moje pierwsze 1 2 3” (.iso)");
    SDL_SetPointerProperty(p, SDL_PROP_FILE_DIALOG_FILTERS_POINTER, (void *)filters);
    SDL_SetNumberProperty(p, SDL_PROP_FILE_DIALOG_NFILTERS_NUMBER, SDL_arraysize(filters));
    SDL_ShowFileDialogWithProperties(SDL_FILEDIALOG_OPENFILE, chosen, &c, p);
    while (!SDL_GetAtomicInt(&c.done)) {
        SDL_PumpEvents();
        SDL_Delay(10);
    }
    SDL_DestroyProperties(p);
    SDL_ClearError();
    if (c.error) SDL_SetError("no file dialog (%s); use --data", c.error);
    SDL_free(c.error);
    return c.path;
}

Vfs *disc_find(bool ask, bool keep)
{
    char *folder = keep ? SDL_GetPrefPath("mp123", "mp123") : NULL, *note = NULL;
    if (folder) SDL_asprintf(&note, "%sdisc.txt", folder);
    SDL_free(folder);

    Vfs *vfs = NULL;
    char *last = note ? SDL_LoadFile(note, NULL) : NULL;
    if (last && *last) vfs = vfs_open(last);
    SDL_free(last);
    const char *here = SDL_GetBasePath();
    if (!vfs && here) vfs = try_images_in(here);
    if (!vfs && here) vfs = try_folder(here);
    if (!vfs) vfs = try_drives();
    if (!vfs && !ask) SDL_SetError("no disc found; use --data");
    while (!vfs && ask) {
        char *path = ask_for_image();
        if (!path) break;
        vfs = vfs_open(path);
        if (vfs && note) SDL_SaveFile(note, path, SDL_strlen(path));
        if (!vfs) SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_WARNING, "Moje pierwsze 1 2 3", SDL_GetError(), NULL);
        SDL_free(path);
    }
    SDL_free(note);
    return vfs;
}
