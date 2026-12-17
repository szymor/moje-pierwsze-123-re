# Display

Addresses are in `SETUP\MP123.EXE`. Evidence labels as in [../PORTING_PLAN.md](../PORTING_PLAN.md).

- Full screen: cooperative level 0x11 (0x42c490) **[disasm]**; Wine's trace shows 640×480 with 16 bpp and an
  RGB565 surface **[oracle]**.
- All drawing is in memory, in 16-bit pixels; the picture object has width at +0, height at +4 and pixels at
  +0x20.

## Dissolve between screens (0x424740, 0x424600)

Masks `SETUP\IMG\1.IMG` to `13.IMG` are used in turn, one per transition; the counter is at 0x4737cc **[disasm]**.
With `t` starting at 0:

1. If t < 256, pixels whose mask value equals t become white (0x40e720).
2. If t ≥ 8, pixels whose mask value equals t − 8 take the new picture (0x40e890).
3. t += 4. The transition ends when t > 0x107; the pointer is hidden meanwhile.

Mask values are multiples of 4 from 0 to 252, so each pixel is white for two steps. One step per page flip, 67 in
all (0x457440) **[disasm]**: about a second at 60 Hz, faster where flips do not wait for the screen.

## Menu quality and memory (0x456d00)

The flag at 0x4758d8 is set if physical memory, rounded up to a megabyte, is over 12 MB. If set, the menu uses
`MENUA\DROGA.GFX` (3520 wide), otherwise `DROGA8M.GFX` (1760 wide), stretched by 0x40eb30 **[disasm]**:

    left  = ((previous & 0xF7DE) >> 1) + ((p & 0xF7DE) >> 1)      (previous = 0 at the left edge)
    right = p & 0xF7DE

Both variants match the original outside its sprites **[oracle]**. **The comparison is signed, so 2 GB of RAM and
more count as too little.** That is an accident of modern machines: the port always uses the full-quality files.

## Start-up (0x42f400, 0x42f5de)

`IMAGE` 390 (plain background) with `LOGO.AVI` at (120, 90), then `IMAGE` 391 (frame) with `PIOSENKA.AVI` at
(120, 90), then 390 again with `WSTEP.AVI`, on the first run only ([shell.md](shell.md)). Each lasts until the player's position
reaches its end **[disasm]**. `IMAGE` 338 is the title picture before the menu **[oracle]**.
