# Videos (AVI)

Three ordinary RIFF AVI files in `WSTEP\`, one video and one mono PCM stream each. Readers: `src/formats/avi.c` and `avi-dump` in
`tools/mp123fmt.py`. Both take the chunks of `movi` in the order of the file and leave `idx1` aside **[data]**.

| File | Picture | Frames | Length | Sound |
|---|---|---|---|---|
| `LOGO` | Microsoft Video 1 (`CRAM`), 400×300, 16 bits (RGB555), 15 a second | 79 in the header, **71 in the file** | 5.27 s | 44100 Hz, 16 bits |
| `PIOSENKA` | Cinepak (`cvid`), 400×300, 24 bits, 15 a second | 1751, one of them empty | 116.7 s | 22050 Hz, 16 bits |
| `WSTEP` | Indeo 3 (`IV32`), 640×480, 9 a second | 495 | 55 s | 22050 Hz, 8 bits |

- The sound of `LOGO` lasts 79 frames, so the length in the main header (`avih`) counts and the last picture stays to the end **[data]**.
- An empty picture chunk means "no change".
- Pictures hold changes to the one before, so all must be decoded in order.

The port decodes with FFmpeg's libavcodec and converts to RGB565 itself (`src/engine/video.c`), so that every version of FFmpeg gives the same
colours: low bits cut off; Indeo's colour planes, a quarter of the size, scaled up bilinearly; BT.601, black at 16. How Windows 95's drivers rounded or
dithered to 16 bits is not known, and the original's videos cannot be captured under Wine ([oracle.md](../re/oracle.md)).
