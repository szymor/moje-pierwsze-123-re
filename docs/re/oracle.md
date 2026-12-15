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
python3 -I tools/oracle/compare.py shots/menu.png build/mp123tool extracted 'MENUA/DROGA.GFX#0' 'MENUA/DROGA.GFX#1' --mask 0,420,640,60 --mask 31,223,74,120
```

```bash
tools/oracle/orig.sh stop
```

The menu appears about 20 s after `start`. Works with Wine 11.23. Everything lives in `work/`, and sound goes to a
silent ALSA device, not to the speakers.

## What the set-up changes, and why

Only scratch copies in `work/` are changed, never the image or `extracted/`.

| Change | Reason |
|---|---|
| CD on drive `B:` | The game takes the first CD-ROM drive (0x404170). Wine maps discs mounted on the host to `D:` and up, and replaced our mapping |
| `renderer=gdi` | DirectDraw without OpenGL, for predictable pixels under Xvfb |
| All three videos replaced by a one-frame `LOGO.AVI` | The header of `LOGO.AVI` promises 79 frames, the file has 71. Wine reports 79 as the end and stops at 71, so the game waits forever. Wine also cannot open the Cinepak `PIOSENKA.AVI` |
| Byte at 0x4758d8 preset to 1 in the EXE copy | Signed memory comparison, see [display.md](display.md) |

Videos can therefore not be compared with this set-up.

## Compared so far (2026-12-15)

| Screen | Pictures | Result |
|---|---|---|
| Title | `IMAGE/338` | All 307,200 pixels equal |
| Song frame | `IMAGE/391` | Equal outside the 400×300 video area |
| Menu | `DROGA.GFX#0` + `#1` | Equal outside the sprites (monkey, tool bar) |
| Menu, low memory | `DROGA8M.GFX#1` stretched | 304 of 268,800 pixels differ, all in one 17×32 spot (probably a sprite) |
