# The shell: main loop, screens and menus

Addresses are in `SETUP\MP123.EXE`. Evidence labels as in [../PORTING_PLAN.md](../PORTING_PLAN.md); **[oracle]** here
also means a value read from the running original with `orig.sh peek`.
Tasks: [tasks.md](tasks.md). Sound: [sound.md](sound.md). Dissolve and start-up pictures: [display.md](display.md).

## Start and end (0x411290) **[disasm]**

1. `srand(GetTickCount())` (0x4648f0): the only seeding.
2. A second copy of the program ends at once (file mapping `Mp123TestMap`, 0x411250).
3. Read `ZADANIA.CFG`, then `MP123.CFG` (0x45e2c0, 0x45e200).
4. Take the **first** drive of type CD-ROM and look for `mp123.cd` on it; if it is missing, a Retry/Cancel box
   (0x404170). Further CD drives are not tried.
5. Window without frame or menu bar (class `Klasa 123`, title `Zabawy Matematyczne`), DirectDraw, cursors,
   `IMAGE` 390, then screen 7 (0x456d00).
6. After the main loop the two CFG files are written (0x45e270). They are **not** written when a task ends, so a
   crash loses progress.

## Main loop (0x43e8f0) **[disasm]**

If a message waits, handle one. Otherwise, if the program is active, draw one frame (0x457000 → 0x457440); if it
is not active, sleep until a message comes. There is **no frame limit**: the speed is that of the page flips.
`WM_TIMER`, mouse and keyboard go to the current screen.

Frame (0x457440): during a dissolve only the dissolve step runs. Otherwise the screen's draw method, then its
tool bar method, then flip. A global "draw everything" flag (0x5128cc) is set by command 109, by a window
message such as `WM_PAINT`, and by the screens; it makes the frame draw on both pages.

### Frame rate and animation steps

After ten flips, `fps = 10000 / milliseconds` goes to 0x5128a0. An animation of 9 fps advances by `9 / fps`
frames per drawing (16.16 fixed point, 0x45b3b0). Maps and tasks refresh the step on each drawing, but only if it is above 0.

**Defect of the original:** if ten flips take less than a millisecond, fps is infinite and the step 0, for good. The
map then waits forever for the monkey to arrive. Seen under Wine **[oracle]**: step 589 at 1000 fps, then 0. The
port uses a clock and cannot get there.

## Screens

Every screen is an object with the same method slots; 0x457860 closes the old one and opens the new one, with the
busy cursor meanwhile. Each opening ends in a dissolve. Numbers (previous in 0x472ff0, current in 0x472ff4):

| Number | Screen | Load | Files |
|---|---|---|---|
| −1 | Quit | | |
| 1 | Train with all tasks | 0x447f60 | `MENUA\WAGONY.GFX`, `MUZYKA\dwa.WAV` |
| 2 | Road | 0x45f3c0 | `MENUA\DROGA.GFX` |
| 3 | Tree | 0x41f950 | `MENUA\DRZEWO.GFX` |
| 4 | Upper tree | 0x414050 | `MENUA\DRZEWO2.GFX` |
| 5 | Clouds | 0x41ec80 | `MENUA\CHMURY.GFX` |
| 6 | Credits | 0x4248b0 | `MENUA\AUTORZY.GFX`, `MUZYKA\trzy.WAV` |
| 7 | Videos and title | 0x42f400 | `WSTEP\*.AVI` |
| 10…240 | Task number × 10 | | `ZADANIA\Znn.GFX`; **task 24 is `Z25`**, there is no `Z24` |

The four maps play `MUZYKA\Jeden.WAV`, which keeps playing from one map to the next. Reading the task numbers off the
load functions, all 24 match their files **[disasm]**; 2, 20 and 24 were also seen running **[oracle]**.

Method slots, by offset: 0 mouse, 4 command (returns the next screen or 0), 8 key down, 0xc character, 0x10 timer,
0x14 load, 0x18 say `DLICZn` (0x424060), 0x1c play a WAV, 0x20 say the task's name, 0x24 unload, 0x28 tool bar, 0x2c dissolve step, 0x30 draw,
0x34 start a `SEQ`.

## Input

Mouse codes given to a screen (0x457190): 1 move, 2 left pressed, 3 left released, 4 double click, 5 right pressed,
6 right released. For buttons a double click counts as a left press. The screen answers whether the pointer is over something active.

| Cursor | When |
|---|---|
| 122 | Over something active |
| 126 | Otherwise |
| 123 | While a screen loads |
| none | During a dissolve |
| The system's | Over a video, which is a window of its own **[hyp]**; the port shows 126 |
| 124, 125 | Never: 124 is loaded and not used, 125 not even loaded |

Keyboard: Esc in a task goes back to the last menu (0x457110); elsewhere it does nothing. The accelerator table has
one entry, **Ctrl+S**: effects and speech on or off (command 0x9c66 → 0x475c14). The EXE's menu with Ctrl+D, Ctrl+M,
Alt+Enter and About is never shown and its commands have no code. Music can only be turned off in
`MP123.CFG` **[disasm]**. The command only flips the switch: what is playing plays on (0x457040). It works when sent to the window; Ctrl+S itself did nothing under Wine, reason unknown **[oracle]**.

### Buttons (0x45e360, hit test 0x45da80)

Four frames: normal, under the pointer, pressed, off. Releasing the mouse over one plays `klik2.wav` and sends the
command, with the right mouse button too. A point hits a sprite if it lies
in that row between the first and last drawn pixel; holes in between count as hit. Buttons are tested against frame 1.

When the pointer arrives on a button, its recording plays (`DLPG*`, `DLPM*`, `DLPP*`), or `klik.wav` if it has none
(0x424430).

## Videos and title (screen 7)

Timer: 250 ms (0x42f5d0). `LOGO.AVI`, `PIOSENKA.AVI`, then `WSTEP.AVI` **only if `MP123.CFG` +24 is set**. It is set on the disc and
cleared when the screen closes (0x42f380), so the long intro plays on the first run only. Then the title picture 338, with a dissolve and
`WAV\tytul.wav`; when that ends, screen 2. `PIOSENKA` and `LOGO` at (120, 90), `WSTEP` at (0, 0) **[disasm, oracle]**.

- Opening this screen is the only change of screens without a dissolve. The videos follow each other without one too.
- The end of a part is only looked for on the timer. A video has ended when its position reaches its length.
- A left click goes on to the next part (0x42f550): logo, song, intro or title. **A click in the long intro goes to the road, without the
  title**, like one on the title **[disasm, oracle]**.
- The videos are `MCIWnd` child windows without menu or bar (style 0xA), which do not pass clicks on. **Only a click beside the video skips it**, so
  the long intro, which fills the screen, cannot be skipped **[oracle]**, with Wine's `MCIWnd`; Microsoft's **[hyp]**.
- They have their own sound, so `MP123.CFG` +4 does not silence them **[disasm]**.
- If a video does not open, nothing more happens until a click **[disasm]**. The port goes on to the next part.

## Maps (screens 2–5)

The view of the map is 640×420, the tool bar the 60 rows below. A monkey stands at one of several **stops**, one per task.

| Screen | Tasks | Path files in `MENUA` | Back |
|---|---|---|---|
| 2 | 1–8 | `M100`…`M108` | `M1nnB` |
| 3 | 9–17 | `M01`…`M10` | `MnnB` |
| 4 | 18–20 | `M11`…`M14` | `MnnB` |
| 5 | 21–24 | `MN01`…`MN04` | `MNnnB` |

Going forward to stop `s` (0-based) plays file number first + s; going back to stop `s` plays the `B` file number
first + s + 1 (0x45fab0, 0x41ff80, 0x4146f0, 0x41f2f0). One file beyond each end of the path: reaching
stop −1 or the one after the last opens the neighbouring screen. Screen 5 ends at its last stop.

Arrows are left, right, up, down. They act **while held** (pressed frame seen at drawing), so a click shorter than one
frame does nothing **[oracle]**. What they do per stop (+ forward, − back, else off):

| Screen | Table | Rule |
|---|---|---|
| 2 | 0x475d30 | right +, left − (stop 1 has no left) |
| 3 | 0x473588 | different at each stop, below |
| 4 | 0x473160 | up +, down −; stop 1: up +, right − |
| 5 | 0x473510 | right +, left −; last stop only left − |

Screen 3, as (left, right, up, down) for stops 1–9: (0,−,+,0) (0,0,+,−) (0,+,0,−) (−,0,+,0) (0,0,+,−) (0,+,0,−)
(−,0,+,0) (+,0,0,−) (+,−,0,0).

While walking, all nine buttons but Exit are off, and the map follows the path (0x45fbb0): with `p` the fraction of
the animation done, the centre goes in a straight line from the centre of the first frame's rectangle to that of the
last frame; the map's corner is that centre minus (320, 210), clamped to the picture. On arrival the game says the
task's name (below).

At a stop: pointing at the stop's picture, the hot spot, says `DLZn`; clicking it opens the task. The hot spots are the
frames of sprite 2 in the container. Task 24 says `DLZ25`.

On opening (state in `MP123.CFG` +28 to +40: screen, task, map x, map y): the same screen puts the monkey back where it was;
coming from the next screen it enters from the far end; otherwise from the start.

Arrival, by the task's progress (0x423f40): 0 → `DLZn`; 1 → `Kikig3_p` for tasks 1–20, else `Kikig2_p`; 2 → `Kikig2_p`.

### Containers

| File | Pictures | Sprites |
|---|---|---|
| `DROGA` | #0 tool bar, #1 map | #2 hot spots (frame per stop), #3–10 picture per stop |
| `DRZEWO` | #0, #1 | #2 hot spots, #3–11 |
| `DRZEWO2` | #0, #1 | #2 hot spots, #3–5 (#5 animated, 3 fps) |
| `CHMURY` | #0, #1 | #2 hot spots, #3 foreground (1352×420) while walking **[hyp]**, #4–7 foreground per stop, all drawn over #1 |
| `WAGONY` | #0 background | #1 fixed foreground (640×480), #2 train, #3–26 a window per task: hit test and highlight |
| `AUTORZY` | #0 | #1, a frame per page |

Containers are always read from start to end; there is no addressing by name or number.

### Tool bar

| Command | Button | Action (0x444e70) |
|---|---|---|
| 0x16d | Monkey, left | Screen 1 |
| 0x16e, 0x16f, 0x170, 0x175 | Arrows left, right, up, down | None; read while held |
| 0x172 | Closed suitcase | Open the suitcase |
| 0x173 | Monkey with suitcase | Pack: store this stop |
| 0x174 | Monkey, right | Credits |
| 0x171 | Door | Quit, without asking |

### Details found while building (M5)

- Clouds: the foreground scrolls at half the speed of the map.
- After a jump from the suitcase no music plays until the next map or screen starts some **[oracle]**.

## Suitcase

Five bookmarks to stops, not a reward. The plan's first guess was wrong.

- Packing appends (screen, task, map x, map y). With five full, the oldest goes and the others move up.
- Open, it covers the top 111 rows of the map: pictures `WALIZKA\LZn.SEQ`, or `LZNA.SEQ` for an empty place, at
  x = 4 + 128·i, y = 4; active area 120 wide, y 5 to 108 (0x444960). Pointing says `DLZn`. Releasing the button jumps to
  the stop. A press below y = 111 closes it.
- `WALIZKA.SET` is read when a map opens and written when it closes (0x4443d0, 0x444310). Checked with two entries,
  on screen and in the file **[oracle]**.

## Train (screen 1)

- The train is 2064×193 at y = 175, in front of a still background. The buttons 0x162 (arrow left) and 0x163 (right)
  move the **train** in their direction: speed ±0.2 px per frame² up to 8 px per frame; released, it slows by 0.5 per
  frame. Position 0…1425 (0x448350). **Per frame, not per second**, so on today's computers it races.
- Pointing at a window says `DLZn`, clicking opens the task.
- 0x161 goes to the map with the task last pointed at; 0x164 credits; 0x165 quit. The position is kept for the next visit.
- **Defect of the original:** if no window was pointed at since the train opened from a map, 0x161 uses an uninitialised
  value. Seen: about 4.4 million, which led to the clouds **[oracle]**.

- At the far end a stale column of pixels stays on the screen **[oracle]**. Not reproduced.

## Credits (screen 6)

A page for 10 s (ten timer ticks of 1 s), or until a left click outside a dissolve. Then back to the screen before.

## Dead code **[disasm]**

No call or pointer in the file leads to these (searched for every relative call and every absolute address):

- 0x437320 and neighbours (`X:\NIEBO\*`), 0x42fc00 (`X:\WOJNA\*`): another game. Their files are not on the disc.
- 0x43db50, 0x43dcb0, 0x4632c0: the `RASTERFONT` code. **The game never draws text**; all text is in pictures.
- 0x4433b0, 0x4435b0: other music controls. `waveOut` and `sndPlaySound`, see [sound.md](sound.md).
- `SEQ\TEST1..4.SEQ` are never named. `DROGA8M` and `8M1nn` are for computers with little memory and not needed.

Other files that are never named: run `tools/names.py`. For tasks this stays a suspicion until M5.
