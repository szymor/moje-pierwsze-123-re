#!/usr/bin/env python3
"""Find screenshots of the original among the frames of the port, by every pixel in RGB565.

Usage: python3 -I tools/oracle/match.py FRAMES.txt SHOT.png...

FRAMES.txt comes from the script command "record" (src/player/script.h). Prints the state of the port's
first equal frame for each screenshot, or "-". Exit status 0 only if all were found.
"""
import sys
import zlib

import numpy as np
from PIL import Image

frames = {}
with open(sys.argv[1]) as f:
    for line in f:
        crc, state = line.rstrip().split(' ', 1)
        frames.setdefault(int(crc, 16), state)
missing = 0
for path in sys.argv[2:]:
    r, g, b = np.moveaxis(np.asarray(Image.open(path).convert('RGB')).astype(np.uint16), 2, 0)
    crc = zlib.crc32((r >> 3 << 11 | g >> 2 << 5 | b >> 3).astype('<u2').tobytes())
    missing += crc not in frames
    print(path, frames.get(crc, '-'))
print(f'{len(sys.argv) - 2 - missing} of {len(sys.argv) - 2} equal')
sys.exit(missing > 0)
