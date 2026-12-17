/* Where the disc is, when nobody said. A port addition: the original only looks at CD-ROM drives. */
#ifndef MP123_PLAYER_DISC_H
#define MP123_PLAYER_DISC_H

#include "vfs/vfs.h"

/* Tries the image chosen last time, images (*.iso) and a copy of the disc next to the program, and discs in
 * drives. If that fails and "ask", shows a file dialog, and keeps the choice if "keep". NULL if there is none or the
 * user cancelled; SDL_GetError() is empty in the second case. Needs no window, but the video subsystem for the dialog. */
Vfs *disc_find(bool ask, bool keep);

#endif
