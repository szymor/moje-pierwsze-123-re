#!/usr/bin/env python3
"""Cross-check the media names in MP123.EXE against the disc manifest.

Usage: python3 -I tools/names.py extracted/SETUP/MP123.EXE docs/manifest.tsv

Takes the NUL-terminated strings of the .data section, drops directory and
extension, treats %d as a number, and reports
  - media files whose name never occurs (leftover, or a name built in code),
  - names that look like media but match no file.
A name match is a hint only: it does not prove that the code uses the file.
Standard library only.
"""
import re
import struct
import sys

EXTENSIONS = r'\.(SEQ|WAV|GFX|IMG|AVI)$'
MEDIA_LIKE = r'(DZ\d+L\d+\w*|Z\d+(_|DLS)\w+|(DEND|DLICZ|DLPG|DLS|DLZ|DS|KIKIG)\d+\w*)'


def data_section(exe):
    pe = struct.unpack_from('<I', exe, 0x3c)[0]
    count, opt = struct.unpack_from('<H', exe, pe + 6)[0], struct.unpack_from('<H', exe, pe + 20)[0]
    for i in range(count):
        o = pe + 24 + opt + 40 * i
        if exe[o:o + 8].rstrip(b'\0') == b'.data':
            size, start = struct.unpack_from('<II', exe, o + 16)
            return exe[start:start + size]
    raise ValueError('no .data section')


def main(exe_path, manifest_path):
    with open(exe_path, 'rb') as f:
        data = data_section(f.read())
    literal, patterns = set(), set()
    for raw in re.findall(rb'(?<![\x20-\x7e])[\x20-\x7e]+(?=\0)', data):
        full = raw.decode('ascii').strip().upper()
        stem = re.sub(EXTENSIONS, '', re.split(r'[\\/:]', full)[-1])
        if not re.fullmatch(r'[\w~%.-]+', stem):
            continue
        if '%' not in stem:
            literal.add(stem)
        elif re.fullmatch(r'(\w|%\.?\d*D)+', stem):
            rx = re.sub(r'%\.?\d*D', r'\\d+', stem)
            if rx != r'\d+' or '\\' in full:
                patterns.add(rx)
    print('patterns:', ' '.join(sorted(patterns)))

    unnamed, stems = {}, set()
    with open(manifest_path, encoding='utf-8') as f:
        next(f)
        for line in f:
            path, _, cls = line.split('\t')[:3]
            folder, _, name = path.rpartition('/')
            stem = name.rpartition('.')[0]
            stems.add(stem)
            if cls not in ('content', 'leftover') or stem in literal:
                continue
            if not any(re.fullmatch(p, stem) for p in patterns):
                unnamed.setdefault(folder, []).append(stem)
    for folder, names in sorted(unnamed.items()):
        print(f'not named in the EXE, {folder} ({len(names)}):', ' '.join(names))
    missing = sorted(n for n in literal if re.fullmatch(MEDIA_LIKE, n) and n not in stems)
    print(f'named in the EXE, not on the disc ({len(missing)}):', ' '.join(missing))


if __name__ == '__main__':
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    main(*sys.argv[1:])
