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

`ADDRESS=VALUE` writes a word, in hexadecimal. With these the original does the same each time: the state of `rand()` is at
0x475ef8, the measured drawing rate, a double, at 0x5128a0. To open a task with a known seed and 60 drawings a second, stop the
rate from changing (it is measured again only after 100 flips) and set the seed on the map before the click:

```bash
tools/oracle/orig.sh peek 475ef8=5 5128a0=0 5128a4=404E0000
```

The first `rand()` after that chooses the number, so the port's `--goto 40 --seed 5` gives the same round of task 4, all
random places included.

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

Videos can therefore not be compared with this set-up. Even when they play, their window is black in the screenshots.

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

## Compared for M5, part 1: the shell (2026-12-15)

Maps 3–5, train, suitcase and credits: 56 of 66 shots equal. The others are walking frames, arrivals one pixel off (R12), a train position
that was not replayed, and the stale column at the train's far end.

## Compared for M5, part 2: tasks 2–8 (2026-12-16)

Same method, with seed and drawing rate set. A shot that is not equal shows a loop (a large number, an animal) at a frame that
the port's script did not reach at that moment, or the map.

| Task | Equal shots | Notes |
|---|---|---|
| 2 | 28 of 55 | Layouts, mode choice, end |
| 3 | 62 of 64 | |
| 4 | 32 of 58 | Flying balls looked up by nearest frame: equal but for one pixel of a ball. Found: a hang, soft edges drawn twice, 66 stale pixels ([Z04](../tasks/Z04.md)) |
| 5 | 15 of 20 (A), 18 of 23 (B) | |
| 6 | 3 of 3 (A), 5 of 5 (B) before the first click | Later by places in memory and side by side: each object stops at the frame it is clicked at |
| 7 | 43 of 45 (A), 47 of 48 (B) | With carrying and the changes of places |
| 8 | 24 of 27 (A), 24 of 25 (B) | |

Not compared: the reminders, and buttons 3 and 4 (repeat, again) in tasks 2–8.

## Compared for M5, part 3: tasks 9–16 (2026-12-16)

Opened from the tree: with the tasks of `WALIZKA.SET` set and stop 0x475c30 poked, then a click on the stop. Seed 5 in tasks
9–14, 3340 in 15 and 16. Parts that move independently were compared as separate parts of the picture.

| Task | Equal shots | Notes |
|---|---|---|
| 9 | All from phase 2 to the end | Before: the figure loses its body on a redraw (plan, R13), equal outside it |
| 10 | 62 of 72 | |
| 11 | 129 of 135 (A, then B), 65 of 67 (B, then A) | |
| 12 | 57 of 59 (A), 57 of 59 (B) | With a missed drop and two mistakes |
| 13 | 75 of 76 (A), 75 of 76 (B) | |
| 14 | 32 of 33 (A), 49 of 55 (B) | Three animals apart |
| 15 | 110 of 115 (A), 106 of 115 (B) | Figure, stage and one tile apart; the walker leaves traces in the original |
| 16 | 78 of 79 (A), 73 of 74 (B) | Found: the pose after two speeches in a row. The last five shots of B were not saved |

Not compared: the reminders, and repeat, again and new in these tasks.

## Compared for M5, part 4: tasks 17–24 (2026-12-17)

Same method. Shots that match no whole frame were looked up in parts.

| Task | Equal shots | Notes |
|---|---|---|
| 17 | 46 of 49 (A), 76 of 79 (B) | |
| 18 | 44 of 66 (A), 76 of 100 (B) | The rest has the figure without its body on a redraw (plan, R13), or parts at other frames |
| 19 | 75 of 81 (A), 102 of 115 (B) | |
| 20 | 61 of 77 (A, seed 1), 67 of 113 (B, seed 1), 72 of 109 (B, seed 3) | Overlapping parts; six leftover dark pixels under two places (R13) |
| 21 | 47 of 52 (A), 47 of 50 (B) | |
| 22 | 54 of 56 (A), 46 of 50 (B) | |
| 23 | 59 of 61 (A), 53 of 54 (B) | Found: a missing animation leaves the figure in its last pose |
| 24 | 112 of 118 (A), 44 of 50 (B) | Found: a third way of mixing colours, for the curtain ([sprite.md](../formats/sprite.md)) |

The rest in 21–24 is the map, number tiles turning at another frame, and the figure without its body.

The original crashes on the damaged `DZ22L1D.SEQ` (task 22 A). To get past it, the installed game in `work/` has `SEQ/DZ22L1D.SEQ` (a copy of
`DZ22L1C.SEQ`) and `SEQ/DZ25L5.SEQ` (a copy of `DZ25L4B.SEQ`); it looks there before the disc. During these two speeches the figure
cannot be compared. Delete both files to see the original as it is.

Not compared: the reminders, and repeat, again and new in these tasks.

## Compared for M6: start-up (2026-12-17)

With `LOGO.AVI` in place of all three videos, its header corrected to 71 frames, in `work/cd/WSTEP`; put back afterwards. Read from
memory (part: `**474bc0+688+30`, the intro's switch: `475c28`) and with clicks:

| What | Seen |
|---|---|
| Order, with the switch on | Logo, song, intro, title, road; the switch is 0 afterwards |
| Click beside the logo | Song |
| Click on the logo | Nothing |
| Click beside the (small) intro | Road, no title |
| Click beside the song, switch off | Title |

Not compared: the pictures of the videos, their colours, and sound against picture. The port's decoded pictures were compared with those of the
`ffmpeg` program instead: the expected frame number, and equal but for the bits that 16-bit colour cuts off and small differences in how Indeo's colour planes are scaled up.

## The regression runs, M7 (2026-12-17)

`tests/original/*.txt` are 43 scripts, every task and mode, that both programs can play. [regress.py](../../tools/oracle/regress.py) plays
them on the original, each from a fresh launch, takes a shot after every wait and once a second, and looks the shots up in the port's frames, in order.

```bash
python3 tools/oracle/regress.py capture z01a
```

```bash
python3 tools/oracle/regress.py accept "Moje pierwsze 1 2 3.iso" z01a
```

`capture` without a run takes about two hours. `accept` writes [shots.tsv](../../tests/original/shots.tsv); `check`, part of `tools/check`, fails if
anything in it gets worse; `report` shows where a shot differs. Only checksums are committed, so `check` needs the disc but not Wine.

3812 shots: 2988 equal on every pixel, 412 equal in each of 400 blocks looked up by itself, 412 in 388 to 399 blocks. The last two kinds are
objects that move or stop independently (counted animals stop at the frame at which they were clicked), the figure without its body, and
the leftovers listed in the plan (R13). Looked at one by one in M5; here only a few again, in tasks 5, 10, 19, 21, 22 and 24.
The runs do not cover the maps, the train, the suitcase and the credits, nor reminders, repeat, again and new.
