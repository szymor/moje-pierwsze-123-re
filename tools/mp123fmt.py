#!/usr/bin/env python3
"""Reference reader for the disc's image formats (docs/formats/img.md).

Usage: python3 -I tools/mp123fmt.py img-dump DATA [--raw FILE]

DATA is an extracted copy of the disc. Writes one line per image found in *.IMG
and *.GFX files and in the IMAGE resources of SETUP/MP123.EXE, in the same form
as "mp123tool img-dump". --raw also writes all decoded pixels, one after another.
Standard library only.
"""
import argparse
import os
import struct
import sys
import zlib


class FormatError(Exception):
    pass


def lzw(data, codes):
    """Return (output, bytes used). 'codes' counts every code, clear codes included."""
    out = bytearray()
    table = [bytes([i]) for i in range(256)] + [b'']  # 256 is the clear code
    width, acc, bits, pos, prev = 9, 0, 0, 0, b'\0'
    fresh = False  # a clear code came just before
    for _ in range(codes):
        while bits < width:
            if pos >= len(data):
                raise FormatError('LZW data ends early')
            acc |= data[pos] << bits
            pos += 1
            bits += 8
        code = acc & ((1 << width) - 1)
        acc >>= width
        bits -= width
        if fresh:
            if code > 255:
                raise FormatError('LZW clear code not followed by a literal')
            prev = table[code]
            out += prev
            fresh = False
            continue
        if code == 256:
            del table[257:]
            width, fresh = 9, True
            continue
        if code < len(table):
            entry = table[code]
            out += entry
        elif code == len(table):
            entry = prev + prev[:1]
            # Quirk of the original: straight after a clear, the last byte comes out as 0.
            out += prev + b'\0' if len(table) == 257 else entry
        else:
            raise FormatError('LZW code out of range')
        if len(table) < 0x10000:
            table.append(prev + entry[:1])
        prev = entry
        if width < 16 and len(table) >> width:
            width += 1
    return bytes(out), pos


def rle16(data):
    """Runs of 16-bit pixels; the whole input is used."""
    out, o = bytearray(), 0
    while o < len(data):
        n = (data[o] & 0x7F) + 1
        size = 2 if data[o] & 0x80 else 2 * n
        chunk = data[o + 1:o + 1 + size]
        if len(chunk) != size:
            raise FormatError('RLE data ends early')
        out += chunk * n if data[o] & 0x80 else chunk
        o += 1 + size
    return bytes(out)


class Image:
    HEADER = 28

    def __init__(self, data, o):
        if len(data) - o < self.HEADER or data[o:o + 4] != b'IMG ':
            raise FormatError('not an IMG chunk')
        (self.payload, self.raw, self.width, self.height, self.bpp, self.method,
         self.field24, self.field26) = struct.unpack_from('<IIIIHHHH', data, o + 4)
        self.size = self.HEADER + self.payload
        if o + self.size > len(data):
            raise FormatError('IMG payload ends early')
        if self.bpp not in (8, 16) or self.raw != self.width * self.height * self.bpp // 8:
            raise FormatError('IMG size fields disagree')
        body = data[o + self.HEADER:o + self.size]
        if self.method & 0xF == 3:
            if len(body) < 12:
                raise FormatError('IMG payload ends early')
            raw, packed, codes = struct.unpack_from('<III', body)
            if raw != self.raw or packed != len(body) - 12:
                raise FormatError('LZW size fields disagree')
            self.pixels, used = lzw(body[12:], codes)
            if used != packed:
                raise FormatError(f'LZW left {packed - used} bytes unused')
        elif self.method == 2 and self.bpp == 16:
            self.pixels = rle16(body)
        else:
            raise FormatError(f'unknown IMG method {self.method:#x}')
        if len(self.pixels) != self.raw:
            raise FormatError(f'decoded {len(self.pixels)} bytes, expected {self.raw}')


def sprite_size(data, o):
    """Size of an ASPR, ACSP or SPRT chunk, from its frame headers."""
    start = o
    if len(data) - o < 16:
        raise FormatError('sprite header ends early')
    frames = struct.unpack_from('<I', data, o + 4)[0]
    o += 16
    for _ in range(frames):
        if len(data) - o < 20:
            raise FormatError('sprite frame header ends early')
        n = struct.unpack_from('<i', data, o + 16)[0]
        o += 20 + max(n, 0)
        if o > len(data):
            raise FormatError('sprite frame ends early')
    return o - start


def chunks(data):
    """Yield (offset, magic, size); they must cover the data exactly."""
    o = 0
    while o < len(data):
        magic = data[o:o + 4]
        if magic == b'IMG ':
            if len(data) - o < Image.HEADER:
                raise FormatError('IMG header ends early')
            size = Image.HEADER + struct.unpack_from('<I', data, o + 4)[0]
        elif magic in (b'ASPR', b'ACSP', b'SPRT'):
            size = sprite_size(data, o)
        else:
            raise FormatError(f'unknown chunk at {o}')
        if o + size > len(data):
            raise FormatError(f'chunk at {o} ends early')
        yield o, magic.decode('ascii'), size
        o += size


def pe_resources(exe):
    """Yield (type, name, language, data); types and names are str or int."""
    pe = struct.unpack_from('<I', exe, 0x3C)[0]
    if exe[:2] != b'MZ' or exe[pe:pe + 4] != b'PE\0\0':
        raise FormatError('not a PE file')
    nsec, optsize = struct.unpack_from('<H', exe, pe + 6)[0], struct.unpack_from('<H', exe, pe + 20)[0]
    sections = [struct.unpack_from('<IIII', exe, pe + 24 + optsize + 40 * i + 8) for i in range(nsec)]

    def offset(rva):
        for _, va, rawsize, raw in sections:
            if va <= rva < va + rawsize:
                return rva - va + raw
        raise FormatError('RVA outside every section')

    base = offset(struct.unpack_from('<I', exe, pe + 24 + 96 + 16)[0])

    def entries(o):
        named, ids = struct.unpack_from('<HH', exe, base + o + 12)
        for i in range(named + ids):
            name, child = struct.unpack_from('<II', exe, base + o + 16 + 8 * i)
            if name >> 31:
                at = base + (name & 0x7FFFFFFF)
                n = struct.unpack_from('<H', exe, at)[0]
                name = exe[at + 2:at + 2 + 2 * n].decode('utf-16-le')
            yield name, child

    for kind, types in entries(0):
        for name, names in entries(types & 0x7FFFFFFF):
            for lang, leaf in entries(names & 0x7FFFFFFF):
                rva, size = struct.unpack_from('<II', exe, base + leaf)
                at = offset(rva)
                yield kind, name, lang, exe[at:at + size]


def images(root):
    """Yield (label, Image) in canonical order: files by upper-case path, then resources."""
    files = {}
    for folder, _, names in os.walk(root):
        for name in names:
            if name.upper().endswith(('.IMG', '.GFX')):
                full = os.path.join(folder, name)
                files[os.path.relpath(full, root).replace(os.sep, '/').upper()] = full
    for path in sorted(files):
        with open(files[path], 'rb') as f:
            data = f.read()
        for i, (o, magic, _) in enumerate(chunks(data)):
            if magic == 'IMG ':
                yield f'{path}#{i}', Image(data, o)
    with open(os.path.join(root, 'SETUP', 'MP123.EXE'), 'rb') as f:
        exe = f.read()
    for kind, name, _, data in pe_resources(exe):
        if kind == 'IMAGE':
            image = Image(data, 0)
            if image.size != len(data):
                raise FormatError(f'IMAGE resource {name} has {len(data) - image.size} extra bytes')
            yield f'SETUP/MP123.EXE:IMAGE/{name}', image


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('command', choices=['img-dump'])
    ap.add_argument('data')
    ap.add_argument('--raw')
    a = ap.parse_args()
    sys.stdout.reconfigure(newline='\n')
    raw = open(a.raw, 'wb') if a.raw else None
    for label, m in images(a.data):
        print(f'{label} {m.width}x{m.height} bpp={m.bpp} method=0x{m.method:02x} payload={m.payload}'
              f' f24={m.field24} f26={m.field26} crc={zlib.crc32(m.pixels):08x}')
        if raw:
            raw.write(m.pixels)
    if raw:
        raw.close()


if __name__ == '__main__':
    main()
