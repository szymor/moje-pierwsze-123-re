# Running the original under Wine

```bash
tools/oracle/orig.sh setup "Moje pierwsze 1 2 3.iso"
```

```bash
tools/oracle/orig.sh start
```

```bash
mkdir -p shots; tools/oracle/orig.sh shot shots/menu.png
```

```bash
python3 -I tools/oracle/compare.py shots/menu.png build/mp123tool extracted 'MENUA/DROGA.GFX#0' 'MENUA/DROGA.GFX#1' MENUA/M100.SEQ:4 --mask 0,420,640,60
```

```bash
tools/oracle/orig.sh stop
```

The menu appears about 20 s after `start`. Its monkey moves and the tree changes between visits, so another shot
needs other frames. Works with Wine 11.23. Everything lives in `work/`, and sound goes to a
silent ALSA device, not to the speakers.

`peek` prints 32-bit words of the running game's memory. `*` follows a pointer, `+` adds an offset after it. Current
screen, then phase and step of a task:

```bash
tools/oracle/orig.sh peek 472ff0:2 '**474bc0+688+38:2'
```

Click on a button for at least one frame: the map arrows only act while held.

## What the set-up changes, and why

Only scratch copies in `work/` are changed, never the image or `extracted/`.

| Change | Reason |
|---|---|
| CD on drive `B:` | The game takes the first CD-ROM drive (0x404170). Wine maps discs mounted on the host to `D:` and up, and replaced our mapping |
| `renderer=gdi` | DirectDraw without OpenGL, for predictable pixels under Xvfb |
| All three videos replaced by a one-frame `LOGO.AVI` | The header of `LOGO.AVI` promises 79 frames, the file has 71. Wine reports 79 as the end and stops at 71, so the game waits forever. Wine also cannot open the Cinepak `PIOSENKA.AVI` |
| The rate is measured over 100 page flips, not 10 (0x457512, 0x457732) | Ten flips under Xvfb can take less than 1 ms; the game then computes an animation step of 0 and the map never reacts ([shell.md](shell.md)) |
| Byte at 0x4758d8 preset to 1 in the EXE copy | Signed memory comparison, see [display.md](display.md) |

Videos can therefore not be compared with this set-up.

## Compared so far (2026-12-15)

| Screen | Pictures | Result |
|---|---|---|
| Title | `IMAGE/338` | All 307,200 pixels equal |
| Song frame | `IMAGE/391` | Equal outside the 400×300 video area |
| Menu | `DROGA.GFX#0` + `#1`, `MENUA/M100.SEQ:4`, nine `ANISPRITE` buttons | All 307,200 pixels equal, 9,155 of them blended |
| Task 1 | `Z01.GFX#0`, `Z01_8K.SEQ` and `DZ1L1.SEQ` at (0, −20) | The talking monkey equals a decoded frame in all 60 shots of the task |
| Menu, low memory | `DROGA8M.GFX#1` stretched | 304 of 268,800 pixels differ, all in one 17×32 spot (probably a sprite) |

## Behaviour checked for M3 (2026-12-15)

Held against [shell.md](shell.md) and [tasks.md](tasks.md), by memory values and shots:

- Seen: walking by arrow on the road and up from screen 4 into 5; packing, showing and jumping from the suitcase, with
  two entries and the saved file; the train scrolling both ways, pointing, and going back; the credits turning by time and by
  click, and the return; tasks 2 and 20 opened; Esc and command 0x15e returning to the stop; a right click ending the speech;
  quitting; the contents of all three saved files.
- Only read, not seen: videos and first-run intro, music and everything audible, finishing a task, reminders, volume.
- Not working under Wine: Ctrl+S.

## Compared for M4 (2026-12-15)

Method: play the same clicks in both, take shots of the original all the time, log a checksum of every frame of the port
(script command `record`), and look each shot up in that log. So the frames need not be taken at the same moment, and every
pixel counts. The number of fruits is chosen in the port with `--seed` (4000 gives 12, 6000 gives 13).

```bash
python3 -I tools/oracle/match.py frames.txt shots/*.png
```

| Session | Shots | Result |
|---|---|---|
| Road, task 1 in mode B from start to finish | 117 | All equal, the dissolve included |
| Road, task 1 in mode A, mistakes, hover and pressed buttons, stopping speech, Esc | 136 | All equal |
| Road, back from each of the tasks 1–8 | 8 | All equal |
| Road, arriving on foot at stops 2–8 | 7 | 5 equal; stops 3 and 6 scrolled one pixel differently (R12) |

Also seen: the return to the map by itself after the end of a task. Not compared: reminders after 30 and 60 s, buttons 5
(new number) and 3 on the screen after their speech, and the falling fruits, which are too quick under Wine to catch.
