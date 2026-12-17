#!/usr/bin/env python3
"""Reference reader for the disc's formats (docs/formats/).

Usage: python3 -I tools/mp123fmt.py img-dump DATA [--raw FILE]
       python3 -I tools/mp123fmt.py sprite-dump DATA
       python3 -I tools/mp123fmt.py res-dump DATA
       python3 -I tools/mp123fmt.py avi-dump DATA

DATA is an extracted copy of the disc. The output has the same form as that of
the same "mp123tool" command, so the two can be compared byte by byte.
img-dump: one line per image in *.IMG and *.GFX files and in the IMAGE resources
of SETUP/MP123.EXE; --raw also writes all decoded pixels, one after another.
sprite-dump: every animation in *.SEQ, *.GFX and the ANISPRITE resources, with
checksums of each frame's rows and of the screen after drawing it.
res-dump: every resource, with the font and the cursors decoded.
avi-dump: streams of the videos, with checksums of their undecoded contents.
Standard library only.
"""
import argparse
import array
import multiprocessing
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


SCREEN_W, SCREEN_H = 640, 480


def blend(dst, src, alpha):
    """One RGB565 pixel: src over dst. Both lose the lowest bit of green first."""
    r, g, b = ((8 * d * (255 - alpha) + 8 * s * alpha) // 255 for d, s in (
        (dst >> 11, src >> 11), (dst >> 6 & 31, src >> 6 & 31), (dst & 31, src & 31)))
    return r >> 3 << 11 | g >> 2 << 5 | b >> 3


def from555(p):
    """The original's conversion: the top bit of blue doubles as the lowest bit of green."""
    return p << 1 & 0xFFC0 | p << 1 & 0x20 | p & 0x1F


class Sprite:
    """ASPR, ACSP or SPRT. 'frames' holds (x, y, w, h, data); it can be shorter than
    'declared' if the file is cut off."""

    def __init__(self, data):
        if len(data) < 16 or data[:4] not in (b'ASPR', b'ACSP', b'SPRT'):
            raise FormatError('not a sprite')
        self.kind = data[:4].decode('ascii')
        self.declared, self.width, self.height = struct.unpack_from('<III', data, 4)
        self.frames, o = [], 16
        while len(self.frames) < self.declared and len(data) - o >= 20:
            x, y, w, h, n = struct.unpack_from('<iiiii', data, o)
            n = max(n, 0)
            if n > len(data) - o - 20:
                break
            self.frames.append((x, y, w, h, data[o + 20:o + 20 + n]))
            o += 20 + n

    def rows(self, number):
        """Return (row data, rows); a row is a list of (x, count, alpha, pixels).
        alpha 0 is a copy of the background, 1-255 the weight of the pixels."""
        _, _, _, h, data = self.frames[number]
        if not data:
            return b'', []
        if self.kind == 'ACSP':
            if len(data) < 12:
                raise FormatError('frame ends early')
            raw, packed, codes = struct.unpack_from('<III', data)
            if packed != len(data) - 12:
                raise FormatError('LZW size fields disagree')
            data, used = lzw(data[12:], codes)
            if used != packed or len(data) != raw:
                raise FormatError('LZW size fields disagree')
        if len(data) % 2:
            raise FormatError('odd frame size')
        v = struct.unpack(f'<{len(data) // 2}H', data)
        out, o = [], 0
        for _ in range(h):
            if o >= len(v):
                raise FormatError('rows end early')
            size = v[o]
            if size == 0:
                out.append([])
                o += 1
                continue
            end = o + size // 2
            if size % 2 or size < 6 or end > len(v):
                raise FormatError('bad row size')
            x, left, o, row = v[o + 1] // 2, v[o + 2] // 2, o + 3, []
            while left:
                if o >= end:
                    raise FormatError('row ends early')
                t = v[o]
                o += 1
                if t == 0:
                    if o >= end:
                        raise FormatError('row ends early')
                    t, run = v[o], True
                    o += 1
                    n, alpha = (t, 0) if self.kind == 'SPRT' else (t & 0xFF, t >> 8)
                    stored, skip = int(alpha != 0), False
                elif self.kind == 'SPRT':
                    run, n, alpha, skip = not t & 0x8000, t & 0x7FFF, 255, False
                    stored = 1 if run else n
                else:
                    run, n, alpha = False, t & 0xFF, t >> 8
                    skip = alpha == 0
                    stored = 0 if skip else n
                if not 0 < n <= left or stored > end - o:
                    raise FormatError('bad run')
                if not skip:
                    pixels = v[o:o + stored]
                    if self.kind != 'SPRT':
                        pixels = [from555(p) for p in pixels]
                    row.append((x, n, alpha, list(pixels) * n if run else list(pixels)))
                o += stored
                x += n
                left -= n
            if o != end:
                raise FormatError('row has extra data')
            out.append(row)
        if o != len(v):
            raise FormatError('frame has extra data')
        return data, out

    def draw(self, number, rows, screen, background):
        """Draw a frame at the sprite's own position, clipped to the screen."""
        x0, y0 = self.frames[number][:2]
        for y, row in enumerate(rows, y0):
            if not 0 <= y < SCREEN_H:
                continue
            for x, n, alpha, pixels in row:
                a, b = max(x0 + x, 0), min(x0 + x + n, SCREEN_W)
                if a >= b:
                    continue
                at, first = y * SCREEN_W + a, a - x0 - x
                under = background[at:at + b - a]
                if alpha:
                    pixels = pixels[first:first + b - a]
                    if alpha != 255:
                        pixels = [blend(d, s, alpha) for d, s in zip(under, pixels)]
                    under = array.array('H', pixels)
                screen[at:at + b - a] = under

    def erase(self, number, rows, screen, background):
        """Put the background back under a frame."""
        x0, y0 = self.frames[number][:2]
        for y, row in enumerate(rows, y0):
            if 0 <= y < SCREEN_H:
                for x, n, _, _ in row:
                    a, b = y * SCREEN_W + max(x0 + x, 0), y * SCREEN_W + min(x0 + x + n, SCREEN_W)
                    if a < b:
                        screen[a:b] = background[a:b]


def sprite_lines(item):
    """Canonical dump of one sprite. The frames are drawn in order on a fixed pattern."""
    label, data = item
    s = Sprite(data)
    lines = [f'{label} {s.kind} {s.width}x{s.height} frames={len(s.frames)}/{s.declared}']
    background = array.array('H', ((x * 3 + y * 1237) & 0xFFFF for y in range(SCREEN_H) for x in range(SCREEN_W)))
    screen, shown = background[:], None
    for i, (x, y, w, h, frame) in enumerate(s.frames):
        head = f'  {i} {x},{y} {w}x{h} size={len(frame)}'
        try:
            data, rows = s.rows(i)
        except FormatError:
            lines.append(f'{head} damaged')
            continue
        if shown and s.kind != 'ACSP':
            s.erase(*shown, screen, background)
        s.draw(i, rows, screen, background)
        shown = i, rows
        image = screen[:]
        if sys.byteorder == 'big':
            image.byteswap()
        lines.append(f'{head} rows={zlib.crc32(data):08x} screen={zlib.crc32(image):08x}')
    return lines


def font(data):
    """(height, first character, glyph bytes): one byte per row, 8 pixels wide."""
    if len(data) < 10 or data[:4] != b'FONT':
        raise FormatError('not a font')
    height, first, count = struct.unpack_from('<HHH', data, 4)
    if len(data) != 10 + height * count or first + count > 256:
        raise FormatError('font size fields disagree')
    return height, first, data[10:]


def cursor(data):
    """(hot spot x, y, width, height, RGBA bytes) of a cursor resource with 1 or 4 bits per pixel."""
    if len(data) < 44:
        raise FormatError('cursor ends early')
    hot_x, hot_y, header, w, h2, _, bpp, packing = struct.unpack_from('<HHIiiHHI', data)
    h = h2 // 2
    if header != 40 or bpp not in (1, 4) or packing or not (0 < w <= 256 and 0 < h <= 256 and h2 % 2 == 0):
        raise FormatError('unknown cursor kind')
    colours, masks = 44, 44 + (4 << bpp)
    stride, mask_stride = (w * bpp + 31) // 32 * 4, (w + 31) // 32 * 4
    if len(data) < masks + h * (stride + mask_stride):
        raise FormatError('cursor ends early')
    out = bytearray()
    for y in range(h - 1, -1, -1):
        for x in range(w):
            i = data[masks + y * stride + x * bpp // 8] >> (8 - bpp - x * bpp % 8) & (1 << bpp) - 1
            clear = data[masks + h * stride + y * mask_stride + x // 8] >> (7 - x % 8) & 1
            b, g, r = data[colours + 4 * i:colours + 4 * i + 3]
            out += bytes((r, g, b, 0 if clear else 255))
    return hot_x, hot_y, w, h, bytes(out)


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


def files(root, *suffixes):
    """Yield (upper-case path, contents) in canonical order."""
    found = {}
    for folder, _, names in os.walk(root):
        for name in names:
            if name.upper().endswith(suffixes):
                full = os.path.join(folder, name)
                found[os.path.relpath(full, root).replace(os.sep, '/').upper()] = full
    for path in sorted(found):
        with open(found[path], 'rb') as f:
            yield path, f.read()


def images(root):
    """Yield (label, Image) in canonical order: files by upper-case path, then resources."""
    for path, data in files(root, '.IMG', '.GFX'):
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


def sprites(root):
    """Yield (label, data) in canonical order. A SEQ file is one sprite; an empty one has none."""
    for path, data in files(root, '.SEQ', '.GFX'):
        if path.endswith('.SEQ'):
            if data:
                yield path, data
            continue
        for i, (o, magic, size) in enumerate(chunks(data)):
            if magic != 'IMG ':
                yield f'{path}#{i}', data[o:o + size]
    with open(os.path.join(root, 'SETUP', 'MP123.EXE'), 'rb') as f:
        exe = f.read()
    for kind, name, _, data in pe_resources(exe):
        if kind == 'ANISPRITE':
            yield f'SETUP/MP123.EXE:ANISPRITE/{name}', data


def resource_lines(root):
    with open(os.path.join(root, 'SETUP', 'MP123.EXE'), 'rb') as f:
        exe = f.read()
    for kind, name, lang, data in pe_resources(exe):
        line = f'{kind}/{name} language={lang} size={len(data)} crc={zlib.crc32(data):08x}'
        if kind == 'RASTERFONT':
            height, first, glyphs = font(data)
            line += f' font height={height} first={first} glyphs={len(glyphs) // height}'
        elif kind == 1:
            x, y, w, h, rgba = cursor(data)
            line += f' cursor {w}x{h} hot={x},{y} rgba={zlib.crc32(rgba):08x}'
        yield line


def avi_chunks(data, at, end):
    """Every chunk but lists, which are entered, with the number of streams seen before it."""
    while end - at >= 8:
        name, size = data[at:at + 4], struct.unpack_from('<I', data, at + 4)[0]
        size = min(size, end - at - 8)
        if name == b'LIST':
            if data[at + 8:at + 12] in (b'hdrl', b'strl', b'movi', b'rec '):
                yield from avi_chunks(data, at + 12, at + 8 + size)
        else:
            yield name, data[at + 8:at + 8 + size]
        at += 8 + size + (size & 1)


def avi_lines(root):
    for path, data in files(root, '.AVI'):
        if data[:4] != b'RIFF' or data[8:12] != b'AVI ':
            raise FormatError(path)
        streams, pictures, sound = [], [], b''
        for name, body in avi_chunks(data, 12, len(data)):
            if name == b'avih':
                frames = struct.unpack_from('<I', body, 16)[0]
            elif name == b'strh':
                streams.append([body[:4], body, None])
            elif name == b'strf':
                streams[-1][2] = body
            elif name[:2].isdigit() and name[2:] in (b'db', b'dc', b'wb'):
                kind = streams[int(name[:2])][0]
                if kind == b'vids':
                    pictures.append(body)
                elif kind == b'auds':
                    sound += body
        (_, vh, vf), (_, _, af) = (next(s for s in streams if s[0] == k) for k in (b'vids', b'auds'))
        width, height, _, bits = struct.unpack_from('<iihh', vf, 4)
        scale, rate = struct.unpack_from('<II', vh, 20)
        joined = b''.join(pictures)
        yield (f'{path} {vf[16:20].decode()} {width}x{height} bits={bits} rate={rate}/{scale} '
               f'frames={max(frames, len(pictures))} pictures={len(pictures)} size={len(joined)} '
               f'crc={zlib.crc32(joined):08x}')
        _, channels, freq, _, _, depth = struct.unpack_from('<HHIIHH', af)
        yield f'  sound freq={freq} channels={channels} bits={depth} size={len(sound)} crc={zlib.crc32(sound):08x}'


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('command', choices=['img-dump', 'sprite-dump', 'res-dump', 'avi-dump'])
    ap.add_argument('data')
    ap.add_argument('--raw')
    a = ap.parse_args()
    sys.stdout.reconfigure(newline='\n')
    if a.command == 'sprite-dump':
        with multiprocessing.Pool() as pool:
            for lines in pool.imap(sprite_lines, sprites(a.data)):
                print('\n'.join(lines))
        return
    if a.command in ('res-dump', 'avi-dump'):
        for line in (resource_lines if a.command == 'res-dump' else avi_lines)(a.data):
            print(line)
        return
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
