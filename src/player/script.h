/* Play the game from a text file, without a window, a sound device or waiting. For tests and for
 * comparing frames with the original. One command per line, '#' starts a comment:
 *
 *   wait N               let N frames pass
 *   until TEXT           step until the state contains TEXT, at most a minute of game time
 *   expect TEXT          fail unless the state contains TEXT
 *   move X Y             pointer to X, Y
 *   click X Y            move, press, two frames, release; "rclick" with the right button
 *   press X Y / release X Y
 *   escape
 *   effects / music      switch them on or off
 *   shot FILE.bmp        save the frame, without the pointer
 *   pointer FILE.bmp     save the frame with the pointer
 *   record FILE          from here on, a line per frame: CRC-32 of its pixels, number, state
 *   blocks FILE          from here on, a line "BLOCK CRC-32" whenever one of the 20 x 20 blocks of 32 x 24 pixels,
 *                        numbered by rows, changes
 *   frames A B N DIR     from here on, save every Nth frame from number A to B as DIR/NUMBER.bmp
 *   state                print the state, see game_describe()
 */
#ifndef MP123_PLAYER_SCRIPT_H
#define MP123_PLAYER_SCRIPT_H

#include "engine/game.h"

bool script_run(Game *g, const char *path);

#endif
