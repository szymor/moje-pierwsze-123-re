# Sound

Labels and addresses as in [shell.md](shell.md). Everything goes through DirectSound, which mixes. Code for `waveOut` and
`sndPlaySound` exists (0x408540), but every sound is made with type 0, DirectSound **[disasm]**.

## Two voices **[disasm]**

| Voice | Held in | Rule |
|---|---|---|
| Music | 0x472d1c | One at a time, loops |
| Speech and effects | screen +4 and +8 | **One slot**: a new WAV stops the previous one (0x4240b0) |
| Clicks and button recordings | button +0xbc, 0x4758c8, 0x4758cc | Use the same slot +4, so they stop what it plays (0x424430) |

So there are no priorities and never more than one sound besides the music. Opening another screen stops the slot.

WAVs: `WAV\NAME.wav` in the program's folder first, then on the CD.

## Switches and volume

`MP123.CFG` +4 turns speech and effects off, +8 the music. Without sound, steps that wait for speech wait for the
animation only. Volume: 90 for buttons and clicks, 95 for music, of 100, through a table of 101 DirectSound values at
0x475a78, close to `1000·log10(v/100)`: 90 → −46, 95 → −22 hundredths of a decibel; 0 → −10000. (Half the
decibels that a linear scale would need.) Speech played
by 0x4240b0 gets no volume call, so it plays at full level.

The two clicks are loaded with volume code whose condition is reversed (it runs only if loading failed), so they
are at full level as well (0x456b50).

## Music (0x4431a0, 0x4439f0)

- Read from the file piece by piece: buffer of 1.2 s, refilled every 50 ms. At the end it starts again without a gap.
- Starting the piece that is already playing changes nothing: that is why it goes on between maps.
- Stopping fades out first: from 100 % to 0 in steps of 5 % every 25 ms, about half a second in which **the game stands
  still** (0x443100). Tasks have no music.
- `Jeden` on the maps, `dwa` in the train, `trzy` from the CD in the credits.
