#!/usr/bin/env python3
"""Inventory of the "Moje pierwsze 1 2 3" disc, read straight from the ISO image.

Usage: python3 -I tools/manifest.py IMAGE.iso docs/manifest.tsv
       python3 -I tools/manifest.py IMAGE.iso docs/manifest.tsv --check

Writes one tab-separated row per file: path, size, class, kind, info, SHA-256.
Only metadata is written, so the output is safe to commit. With --check nothing
is written; the exit status is 1 if the existing file differs.
Standard library only.
"""
import argparse
import hashlib
import struct
import sys
from collections import Counter, defaultdict

SECTOR = 2048

# First matching prefix/name wins. Classes:
#   content    read by the game, needed by the port
#   game-exe   the game program (the port reads its resources)
#   state      settings and saved progress, shipped blank
#   marker     CD presence marker
#   installer  autorun, installer and its help
#   redist     third-party redistributable
#   leftover   suspected development leftover, no use found so far
RULES = [
    ('/REDIST/', 'redist'),
    ('/IMAGEHLP.DLL', 'redist'),
    ('/AUTORUN.', 'installer'),
    ('/INSTALUJ.EXE', 'installer'),
    ('/INF_123.', 'installer'),
    ('/MP123.ICO', 'installer'),
    ('/MP123.CD', 'marker'),
    ('/SETUP/MP123.EXE', 'game-exe'),
    ('/SETUP/MP123.CFG', 'state'),
    ('/SETUP/ZADANIA.CFG', 'state'),
    ('/SETUP/WALIZKA.SET', 'state'),
    ('/SEQ/TEST', 'leftover'),
    ('/SETUP/IMG/', 'content'),
    ('/SETUP/SEQ/', 'content'),
    ('/SETUP/WALIZKA/', 'content'),
    ('/SETUP/WAV/', 'content'),
    ('/SETUP/MUZYKA/', 'content'),
    ('/MENUA/', 'content'),
    ('/ZADANIA/', 'content'),
    ('/SEQ/', 'content'),
    ('/WAV/', 'content'),
    ('/MUZYKA/', 'content'),
    ('/WSTEP/', 'content'),
]


def classify(path):
    for prefix, cls in RULES:
        if path.startswith(prefix):
            return cls
    return 'UNCLASSIFIED'


class Iso:
    """Minimal ISO 9660 reader (primary descriptor only)."""

    def __init__(self, f):
        self.f = f
        pvd = self.read(16, SECTOR)
        if pvd[:6] != b'\x01CD001':
            raise ValueError('no ISO 9660 primary volume descriptor')
        self.volume = pvd[40:72].decode('ascii', 'replace').strip()
        self.sectors = struct.unpack_from('<I', pvd, 80)[0]
        self.root = struct.unpack_from('<I', pvd, 158)[0], struct.unpack_from('<I', pvd, 166)[0]

    def read(self, lba, size):
        self.f.seek(lba * SECTOR)
        data = self.f.read(size)
        if len(data) != size:
            raise ValueError(f'image truncated at sector {lba}')
        return data

    def walk(self, where=None, prefix='/'):
        lba, size = where or self.root
        data, o = self.read(lba, size), 0
        while o < size:
            n = data[o]
            if n == 0:  # records never cross a sector
                o = (o // SECTOR + 1) * SECTOR
                continue
            rec = data[o:o + n]
            o += n
            name = rec[33:33 + rec[32]]
            if name in (b'\0', b'\1'):
                continue
            ext, length = struct.unpack_from('<I', rec, 2)[0], struct.unpack_from('<I', rec, 10)[0]
            path = prefix + name.decode('ascii').split(';')[0].rstrip('.')
            if rec[25] & 2:
                yield from self.walk((ext, length), path + '/')
            else:
                yield path, ext, length


def describe(d):
    """(kind, info) from the first bytes; header fields only."""
    m = d[:4]
    if m == b'IMG ' and len(d) >= 32:
        w, h, bpp, method = struct.unpack_from('<IIHH', d, 12)
        # The size field excludes the first 28 bytes. A GFX bundle starts with the same
        # magic but goes on after its first image.
        if struct.unpack_from('<I', d, 4)[0] + 28 == len(d):
            return 'IMG', f'{w}x{h} bpp={bpp} method=0x{method:02x}'
        return 'GFX', f'first=IMG {w}x{h} bpp={bpp} method=0x{method:02x}'
    if m in (b'ASPR', b'ACSP', b'SPRT') and len(d) >= 16:
        n, w, h = struct.unpack_from('<III', d, 4)
        return m.decode(), f'frames={n} {w}x{h}'
    if m == b'RIFF' and d[8:12] == b'WAVE':
        o, fmt, data = 12, None, None
        while o + 8 <= len(d):
            size = struct.unpack_from('<I', d, o + 4)[0]
            if d[o:o + 4] == b'fmt ':
                fmt = struct.unpack_from('<HHIIHH', d, o + 8)
            elif d[o:o + 4] == b'data':
                data = min(size, len(d) - o - 8)
            o += 8 + size + (size & 1)
        if fmt and data is not None:
            return 'WAV', f'tag={fmt[0]} ch={fmt[1]} rate={fmt[2]} bits={fmt[5]} seconds={data / fmt[3]:.2f}'
        return 'WAV', 'incomplete'
    if m == b'RIFF' and d[8:12] == b'AVI ':
        return 'AVI', ''
    if d[:2] == b'MZ' and len(d) >= 64:
        o = struct.unpack_from('<I', d, 0x3c)[0]
        return {b'PE': 'PE', b'NE': 'NE', b'LE': 'LE'}.get(d[o:o + 2], 'MZ'), ''
    if m == b'MSCF':
        return 'CAB', ''
    if m == b'\x3f\x5f\x03\x00':
        return 'HLP', ''
    if not d:
        return 'empty', ''
    if not d.strip(b'\0'):
        return 'zeros', ''
    return 'other', ''


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('image')
    ap.add_argument('out')
    ap.add_argument('--check', action='store_true')
    a = ap.parse_args()

    rows, count, size, kinds, hashes = [], Counter(), Counter(), Counter(), defaultdict(list)
    with open(a.image, 'rb') as f:
        iso = Iso(f)
        for path, lba, n in sorted(iso.walk()):
            d = iso.read(lba, n) if n else b''
            cls, (kind, info), sha = classify(path), describe(d), hashlib.sha256(d).hexdigest()
            rows.append('\t'.join((path, str(n), cls, kind, info, sha)))
            count[cls] += 1
            size[cls] += n
            if cls != 'redist':
                kinds[cls, kind] += 1
                hashes[sha].append(path)
    text = '\n'.join(['path\tsize\tclass\tkind\tinfo\tsha256'] + rows) + '\n'

    print(f'volume {iso.volume}, {iso.sectors} sectors, {len(rows)} files')
    for c in sorted(count):
        print(f'  {c:13}{count[c]:6} files {size[c]:12} bytes')
    for (c, k), n in sorted(kinds.items()):
        print(f'    {c:13}{k:6}{n:5}')
    # SETUP\\X is the installed copy of \\X: report how the two sets relate.
    sha_of = {p: sha for sha, paths in hashes.items() for p in paths}
    pairs = [(p, p[6:]) for p in sha_of if p.startswith('/SETUP/') and p[6:] in sha_of]
    differ = [p for p, q in pairs if sha_of[p] != sha_of[q]]
    print(f'  {len(pairs)} files exist both under /SETUP and on the disc root, {len(differ)} differ', *differ)
    if count['UNCLASSIFIED']:
        sys.exit('some files are unclassified')
    if a.check:
        with open(a.out, encoding='utf-8', newline='') as f:
            if f.read() != text:
                sys.exit(f'{a.out} differs')
        print(f'{a.out} is up to date')
    else:
        with open(a.out, 'w', encoding='utf-8', newline='') as f:
            f.write(text)
        print(f'wrote {a.out}')


if __name__ == '__main__':
    main()
