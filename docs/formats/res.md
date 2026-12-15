# Resources, settings and progress files

## EXE resources **[data]**

`mp123tool res-dump` lists all of them.

- `ANISPRITE` (33): `ASPR` sprites, mostly tool bar buttons with four states. See [sprite.md](sprite.md).
- `IMAGE` (3): see [img.md](img.md).
- `RASTERFONT` 337 (loader 0x43dcb0): `FONT`, u16 height (10), u16 first character (0), u16 number of characters
  (256), then one byte per row of each character, 8 pixels wide. Leftmost pixel in the top bit **[hyp]**: not
  checked against a screen yet.
- Cursors (5, group resources 122–126): ordinary Windows cursors, 32×32 with 1 or 4 bits per pixel.
- Menu 101: Plik (Exit), Opcje (Dźwięk Ctrl+D, Muzyka Ctrl+M, Pełen Ekran Alt+Enter), Pomoc (O programie).
- Dialog 360, accelerators 101, three icons, version information: standard Windows formats, not needed by the port.

## Files in the program's folder **[disasm]**

Plain memory images without magic or checksum. Their readers come with the code that uses them (M4–M6).

| File | Size | Contents |
|---|---|---|
| `MP123.CFG` (0x45e200, 0x45e270) | 44 | 11 values of 32 bits from 0x475c10: +0 CD drive letter, +16 music volume (shipped: 95), +20 sound volume (90), +28 and +32 reset to 1 and 0 when loaded. The others: M3 |
| `ZADANIA.CFG` (0x45e2c0, 0x45e310) | 96 | 24 values of 32 bits from 0x475c40, shipped as 0. Probably one per task **[hyp]** |
| `WALIZKA.SET` (0x444310, 0x4443d0) | 80 | 5 records of four 32-bit values. Reading stops at the first record whose first value is not 2–5 or whose second is below 1. Meaning: M3 |
