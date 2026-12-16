# Animations: ASPR, ACSP and SPRT

Evidence labels as in [img.md](img.md). Loaders: 0x45a3e0 (file), 0x45a700 (open file), 0x45a9d0 (EXE resource
type `ANISPRITE`). Readers: `tools/mp123fmt.py` (reference), `src/formats/sprite.c`. All values are little-endian.

## Container

16-byte header: magic, u32 frames, u32 width, u32 height. Then for each frame a 20-byte header and its data:

| Offset | Type | Meaning |
|---|---|---|
| 0, 4 | s32 | Position, added to the sprite's own position when drawing (0x45cb10) |
| 8, 12 | s32 | Width and number of rows. Some `ASPR` frames reach outside the sprite's nominal size |
| 16 | s32 | Size of the data; 0 or less means no data |

`ACSP` frame data are packed: u32 unpacked size, u32 packed size, u32 number of codes, then LZW as in img.md
(0x45e180). The other kinds store the rows directly. Nearly all `ACSP` files are 640×480;
the other kinds are in `SEQ`, `GFX` and the EXE **[data]**.

## Rows

Each row starts with u16 **size in bytes**, this field included; 0 is an empty row and nothing else follows.
Otherwise u16 start and u16 length, both in bytes (two per pixel), and then runs until the length is covered.
Rows and runs use up the data exactly **[data]**.

Runs of `ASPR` and `ACSP` start with a u16: pixel count in the low byte, **weight** in the high byte.

| First word | Then | Meaning |
|---|---|---|
| 0x00nn | nothing | Leave n pixels of the screen as they are |
| 0xAAnn | n pixels | Draw them with weight AA |
| 0 | u16 0x00nn | Copy n pixels from the background |
| 0 | u16 0xAAnn, one pixel | Draw that pixel n times with weight AA |

Runs of `SPRT` (0x458ad0):

| First word | Then | Meaning |
|---|---|---|
| 0x8000 + n | n pixels | Draw them |
| n | one pixel | Draw it n times |
| 0 | u16 n | Copy n pixels from the background |

## Colours

- `SPRT` pixels are RGB565 **[disasm]**.
- **`ASPR` and `ACSP` pixels are RGB555.** On a 565 display the game converts them (0x45de60) with
  `(p << 1 & 0xFFE0) | (p & 0x1F)`: the top bit of blue also becomes the lowest bit of green **[disasm, oracle]**.

Weight 255 replaces the pixel. Lower weights mix it with the **background** picture, not with what is on the
screen (0x4591e0). The disc uses 31, 63, 95, 127, 159, 191 and 223 **[data]**. Per channel, with the top five bits
`u` of the background, `s` of the sprite and weight `a` (table at 0x513258, made by 0x458e50):

    v = (8·u·(255 − a) + 8·s·a) / 255, rounded down

Red and blue take the top five bits of v, green the top six **[disasm, oracle]**.

Two other routines of the original matter:

- **Half weight**, for counted things and those in motion (0x45d210). Plain sprites, `a` sprite and `b` background:
  `((a & 0xF7DE) + (b & 0xF7DE)) >> 1` (0x459070). Mixed ones use half of each weight (0x459b10) **[disasm, oracle]**.
- The routine for the clouds' foreground (0x4452c0) mixes runs of one colour as if both pixels were RGB555, although they are
  RGB565. The colours are visibly off and the port does the same **[disasm, oracle]**.
- The routine for the curtain of task 24 (0x424c60) does that for all soft pixels, and where the colours differ from pixel to pixel it
  takes the background's red from bits 6 to 10 (0x424e42). One pixel at the curtain's edge shows it; the port does the same **[disasm, oracle]**.

On a full redraw a sprite is mixed with whatever was just drawn beneath it, so drawing one twice makes its soft edges darker
([Z04](../tasks/Z04.md)).

## Playing

- `ACSP` frames hold only changes: each is drawn over the one before, without erasing. The other kinds are whole
  frames; the previous one is erased with the background first (0x45bbd0, 0x45b510).
- Position in the animation is 16.16 fixed point and grows with every page flip (0x45ca30) by `rate / fps`, at most
  one frame (0x45b3b0). `fps` is measured over ten flips (0x457440).
- The rate is **9 frames per second** for speech (0x470400) and for most objects; some use 3, 6 or a random
  fraction. An animation played once returns to frame 0 at its end.
- `SEQ\name.SEQ` belongs to `WAV\name.WAV`. The original starts both together and does not adjust one to the
  other (0x43cc70, 0x4240b0); speech is over when both have ended (0x43d2f0). Of the 184 pairs, 90 % have between
  9.1 and 9.8 frames per second of sound.
- The port does the same: both start in the same step and run on the port's 60 steps per second. If drawing is late, steps are
  made up for, so the mouth stays with the sound. The viewer uses the sound position as its clock.

## Which copy is used

Both file openers first try the folder of the installed program (`SEQ\…`, `WAV\…`), then the CD. So files under
`SETUP\` win over those in the root of the disc **[disasm]** (0x43cc70, 0x4240b0).

## Damaged files in our disc image

| File | Frames that do not decode | Used by the game |
|---|---|---|
| `SEQ\DZ3L1`, `DZ5L1`, `DZ16L1` | 65–67; 9; 3, 4, 30 | No: the copies under `SETUP\` are sound and win |
| `SEQ\DZ22L1D` | 73, 74, 76, 77 | Yes, only copy (0x40a070) |
| `SEQ\DZ25L5` | 4, 5 | Yes, only copy (0x426b90) |
| `SEQ\Z16DLS5` | 4, 5 | Yes, only copy (0x42ece0) |
| `SEQ\DZ25L4` | 81, 82, 96–98, and cut off after 99 of 171 | Not named in the EXE |
| `SEQ\Z23_8B` | Empty file | Yes (0x452210) |

Where a sound copy exists, the differences are scattered bytes that stay within single 2048-byte sectors. All
damaged places lie in sectors 89396–89910, 97548–97651 and 109900–110776 of the image. This looks like read errors
made when the disc was copied **[hyp]**; a new copy would settle it. Damage in `WAV` files would go unnoticed.

**Port rule:** a frame that does not decode is left out, and the picture before it stays. The original has no
check; on `DZ22L1D.SEQ` it crashes **[oracle]**.
