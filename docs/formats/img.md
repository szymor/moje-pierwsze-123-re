# IMG pictures, and how files are put together

Evidence: **[data]** holds for every picture on the disc (52), **[disasm]** traced at the given address,
**[oracle]** compared with the original under Wine. Readers: `tools/mp123fmt.py` (reference), `src/formats/`.
All values are little-endian.

## Header (28 bytes)

| Offset | Type | Meaning |
|---|---|---|
| 0 | char[4] | `IMG ` |
| 4 | u32 | Payload size: bytes after the header |
| 8 | u32 | Decoded size = width × height × bpp / 8 |
| 12, 16 | u32 | Width, height |
| 20 | u16 | Bits per pixel: 16 or 8 |
| 22 | u16 | Method |
| 24, 26 | u16 | Unknown, always 0. The loader keeps both |

The loaders (0x40fd70 resource, 0x40fef0 file, 0x410090 open file, 0x417820 8-bit file) look only at the low
byte of the method: if its low four bits are 3 the payload is LZW, otherwise RLE **[disasm]**. The disc has 0x33
(16 bpp), 0x13 (8 bpp) and 0x02 (16 bpp, RLE) **[data]**.

## Pixels

- **16 bpp is RGB565.** The loaders convert to 555 only if the DirectDraw surface is 555 (flag 0x477bb4), by
  0x410220: `((p & 0xFFC1) >> 1) + (p & 0x1F)` **[disasm]**. Unconverted pixels match the original **[oracle]**.
- White (0xFFFF) is transparent where the game stacks pictures (0x40f1c0) **[disasm]**.
- **8 bpp pictures are dissolve masks**, not art: the 13 files `SETUP\IMG\n.IMG`. The loader reads a 256-entry
  palette after the payload, but the files end there, and the transition uses the raw values. See
  [../re/display.md](../re/display.md).

## RLE (0x40fb60)

Until the payload is used up: a control byte `c`, n = (c & 0x7F) + 1. Bit 7 set: one u16 follows, written n times.
Clear: n u16 values follow. There is no separate end mark.

## LZW (0x411350)

The payload starts with u32 decoded size, u32 packed size, u32 **number of codes**; the packed data follow.

- Codes are packed low bit first, 9 bits wide at the start and after a clear.
- 0–255 are literals, 256 clears the table, 257 is the first free entry. There is no end code: decoding stops after
  the given number of codes, and clear codes count.
- After a clear, the next code is a literal and defines no entry. Every later code defines one entry: the previous
  string plus the first byte of the current one.
- After defining an entry, if the next free index no longer fits the width, the width grows by one, up to 16.
  With 65536 entries the table is full and stays as it is.
- A code equal to the next free index means the previous string plus its own first byte.
- **Quirk, to be kept:** if that happens directly after a clear and its literal, the extra byte is written as 0
  (it is read from table slot 256, which is never filled). The entry itself is defined correctly. Ten of the 13
  masks contain this case **[data]**.

Every picture on the disc uses up its packed data and yields exactly the decoded size **[data]**. The port's
readers reject anything else, including codes beyond the next free index, which the original would not notice.

## Bundles (`.GFX`) and animations (`.SEQ`)

A file is a row of chunks without a directory; the code reads them in a fixed order. Chunk kinds: `IMG ` (size
28 + payload) and the sprites `ASPR`, `ACSP` and `SPRT`. A sprite has a 16-byte header (magic, u32 frames, u32
width, u32 height) and per frame five u32, the last being the size of the data that follows (0x45a700)
**[disasm]**. All 31 GFX files and all but two SEQ files end exactly at a chunk end **[data]**:

- `SEQ\Z23_8B.SEQ` is empty.
- `SEQ\DZ25L4.SEQ` is cut off inside a frame. The EXE does not name it.

The contents of sprite frames are for M2.
