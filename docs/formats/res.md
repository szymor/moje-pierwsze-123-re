# Resources, settings and progress files

## EXE resources **[data]**

`mp123tool res-dump` lists all of them.

- `ANISPRITE` (33): `ASPR` sprites, mostly tool bar buttons with four states. See [sprite.md](sprite.md).
- `IMAGE` (3): see [img.md](img.md).
- `RASTERFONT` 337 (loader 0x43dcb0): `FONT`, u16 height (10), u16 first character (0), u16 number of characters
  (256), then one byte per row of each character, 8 pixels wide. Leftmost pixel in the top bit **[hyp]**. Cannot
  be checked: the game never uses the font ([shell.md](../re/shell.md)).
- Cursors (5, group resources 122–126): ordinary Windows cursors, 32×32 with 1 or 4 bits per pixel.
- Menu 101: Plik (Exit), Opcje (Dźwięk Ctrl+D, Muzyka Ctrl+M, Pełen Ekran Alt+Enter), Pomoc (O programie). Never shown and without code, so the port has no such menu and no about box.
- Dialog 360, accelerators 101, three icons, version information: standard Windows formats, not needed by the port.

## Files in the program's folder **[disasm]**

Plain memory images without magic or checksum. The port reads and writes the first two in `src/engine/game.c`.

| File | Size | Contents |
|---|---|---|
| `MP123.CFG` (0x45e200, 0x45e270) | 44 | 11 values of 32 bits from 0x475c10, below |
| `ZADANIA.CFG` (0x45e2c0, 0x45e310) | 96 | 24 values of 32 bits from 0x475c40, one per task: 0 never opened, 1 opened, 2 finished |
| `WALIZKA.SET` (0x444310, 0x4443d0) | 80 | 5 records of four 32-bit values: map screen (2–5), task (1–24), map x, map y. Reading stops at the first record whose screen is not 2–5 or whose task is below 1 |

`MP123.CFG` (how the values are used: [shell.md](../re/shell.md), [sound.md](../re/sound.md)):

| Offset | Disc | Meaning |
|---|---|---|
| 0 | 88 (`X`) | CD drive letter, found again at each start |
| 4 | 1 | Speech and effects on |
| 8 | 1 | Music on |
| 12 | 1 | No code refers to it |
| 16, 20 | 95, 90 | Volume of the music and of buttons |
| 24 | 1 | Show `WSTEP.AVI`; cleared after the first run |
| 28, 32 | 0, 0 | Last menu screen and task; set to 1 and 0 on loading |
| 36, 40 | 0, 0 | Map position (the train's position is in 36) |
