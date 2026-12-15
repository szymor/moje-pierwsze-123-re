#!/usr/bin/env python3
"""Compare a screenshot of the original with decoded pictures, in RGB565.

Usage: python3 -I tools/oracle/compare.py SHOT.png TOOL DATA PICTURE[@X,Y] [PICTURE[@X,Y] ...]
       [--mask X,Y,W,H ...] [--diff OUT.png]

TOOL is the built mp123tool. The pictures are stacked back to front; X,Y is the
point of the picture that lands on the screen's top left corner. White (0xFFFF)
is transparent in every picture but the first, as in the original (0x40f1c0).
Exit status 0 only if every unmasked pixel is equal. Needs Pillow and NumPy.
"""
import argparse
import subprocess
import sys
import tempfile

import numpy as np
from PIL import Image

W, H = 640, 480


def load_pictures(tool, data):
    with tempfile.NamedTemporaryFile() as raw:
        text = subprocess.run([tool, 'img-dump', data, '--raw', raw.name], check=True,
                              capture_output=True, text=True).stdout
        pixels = raw.read()
    out, o = {}, 0
    for line in text.splitlines():
        label, size, bpp = line.split(' ')[:3]
        w, h = map(int, size.split('x'))
        n = w * h * int(bpp[4:]) // 8
        if bpp == 'bpp=16':
            out[label] = np.frombuffer(pixels, '<u2', w * h, o).reshape(h, w)
        o += n
    return out


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('shot')
    ap.add_argument('tool')
    ap.add_argument('data')
    ap.add_argument('pictures', nargs='+')
    ap.add_argument('--mask', action='append', default=[])
    ap.add_argument('--diff')
    a = ap.parse_args()

    rgb = np.asarray(Image.open(a.shot).convert('RGB')).astype(np.uint16)
    if rgb.shape != (H, W, 3):
        sys.exit(f'{a.shot} is not {W}x{H}')
    shot = (rgb[..., 0] >> 3) << 11 | (rgb[..., 1] >> 2) << 5 | rgb[..., 2] >> 3

    pictures = load_pictures(a.tool, a.data)
    want = np.zeros((H, W), np.uint16)
    for i, spec in enumerate(a.pictures):
        label, _, at = spec.partition('@')
        x, y = map(int, at.split(',')) if at else (0, 0)
        part = pictures[label][y:y + H, x:x + W]
        view = want[:part.shape[0], :part.shape[1]]
        view[...] = part if i == 0 else np.where(part == 0xFFFF, view, part)

    masked = np.zeros((H, W), bool)
    for m in a.mask:
        x, y, w, h = map(int, m.split(','))
        masked[y:y + h, x:x + w] = True
    diff = (shot != want) & ~masked
    n = int(diff.sum())
    print(f'{n} of {W * H - int(masked.sum())} compared pixels differ, {int(masked.sum())} masked')
    if n:
        ys, xs = np.nonzero(diff)
        print(f'differences lie in x {xs.min()}..{xs.max()}, y {ys.min()}..{ys.max()}')
    if a.diff:
        out = (rgb // 3).astype(np.uint8)
        out[masked] = (0, 0, 160)
        out[diff] = (255, 0, 0)
        Image.fromarray(out).save(a.diff)
    return n != 0


if __name__ == '__main__':
    sys.exit(main())
