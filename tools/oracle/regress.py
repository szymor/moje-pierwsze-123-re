#!/usr/bin/env python3
"""Regression against the original: the same clicks in both programs, every shot looked up in the port's frames.

  tools/oracle/regress.py capture [RUN...]      play the runs on the original (needs `orig.sh setup`)
  tools/oracle/regress.py accept ISO [RUN...]   compare the shots taken, and write what is equal to shots.tsv
  tools/oracle/regress.py check ISO [RUN...]    play the runs on the port; fail if a shot that was equal is not
  tools/oracle/regress.py report ISO RUN        for shots that are not equal: the nearest frame, and a picture

A run is tests/original/RUN.txt: a script of the port (src/player/script.h) whose first line says where it
starts, "#! task 17 seed 5". On the original only wait, until phase=/step=/screen=, click, rclick, move, press,
release and escape work. The shots are taken by themselves, after every wait and once a second in between.

tests/original/shots.tsv has a line per shot: run, number, CRC-32 of the pixels in RGB565, and "equal" or how many of
the screen's 400 blocks of 32 x 24 pixels are equal to that block in some frame of the port. Objects that move by
themselves are seldom all at the same frame in both programs, so most of these shots are right too.
The pictures stay in work/regress/, which is not committed; the blocks are only checked where they are. The port's
frames must come in the order of the shots.
"""
import argparse
import bisect
import concurrent.futures
import os
import pathlib
import re
import struct
import subprocess
import sys
import time
import zlib

ROOT = pathlib.Path(__file__).resolve().parents[2]
RUNS, SHOTS, WORK = ROOT / 'tests/original', ROOT / 'tests/original/shots.tsv', ROOT / 'work/regress'
ORIG = ROOT / 'tools/oracle/orig.sh'
PLAYER = os.environ.get('MP123', str(ROOT / 'build/mp123'))
FPS = 60
# Where to click: the suitcase's tasks 1-8 on the road, 9-24 as points of the tree's whole picture.
ROAD = {1: (300, 200), 2: (425, 284), 3: (238, 68), 4: (479, 270), 5: (522, 298), 6: (506, 192), 7: (411, 156), 8: (407, 113)}
TREE = dict(enumerate([(121, 728), (132, 416), (189, 258), (652, 638), (666, 458), (437, 226), (639, 216), (598, 97),
                       (336, 196), (108, 709), (460, 660), (115, 457), (116, 255), (429, 142), (976, 249), (1254, 158)], 9))


def head(run):
    m = re.match(r'#! task (\d+) seed (\d+)', (RUNS / f'{run}.txt').read_text())
    return int(m[1]), int(m[2])


def all_runs():
    return sorted(p.stem for p in RUNS.glob('*.txt'))


class Original:
    """The game under Wine: pointer, memory, pictures."""

    def __init__(self, out):
        self.out, self.n = out, 0
        os.environ.setdefault('ORIG_DISPLAY', ':78')
        self.env = dict(os.environ, DISPLAY=os.environ['ORIG_DISPLAY'])
        self.orig('start')
        self.until(lambda: self.peek('472ff4') == [2], 60, 'the map')
        self.still()

    def orig(self, *args):
        return subprocess.run([ORIG, *args], check=False, stdout=subprocess.PIPE, text=True).stdout if args[0] != 'start' \
            else subprocess.run([ORIG, *args], check=True, stdout=subprocess.DEVNULL)

    def peek(self, *what):
        words = []
        for line in self.orig('peek', *what).splitlines():
            for w in line.split()[1:]:
                try:
                    words.append(int(w))
                except ValueError:
                    pass
        return words

    def mouse(self, *args):
        subprocess.run(['xdotool', *map(str, args)], check=True, env=self.env)

    def click(self, x, y, button=1):
        self.mouse('mousemove', x, y, 'sleep', .2, 'mousedown', button, 'sleep', .1, 'mouseup', button)

    def away(self):
        self.mouse('mousemove', 300, 478)

    @staticmethod
    def until(done, seconds, what):
        end = time.monotonic() + seconds
        while not done():
            if time.monotonic() > end:
                raise TimeoutError(f'waited {seconds} s for {what}')
            time.sleep(.05)

    def still(self, seconds=1.5):
        """Until the map has stopped scrolling."""
        self.until(lambda: self.peek('**474bc0+688+1cc') == [0], 30, 'the map to stand still')
        time.sleep(seconds)

    def screen(self, n):
        self.until(lambda: self.peek('472ff4') == [n], 30, f'screen {n}')

    def shot(self):
        self.n += 1
        self.orig('shot', str(self.out / f'{self.n:03}.png'))

    def open(self, task, seed):
        # The first task sets the animation's rate; 60 is what the port steps at.
        self.click(300, 200)
        self.screen(10)
        time.sleep(2)
        self.peek(f'475c30={task}', '5128a0=0', '5128a4=404E0000')
        self.orig('key', 'Escape')
        self.screen(2)
        time.sleep(2)
        self.still()
        x, y = ROAD.get(task, (0, 0))
        if task > 8:
            # Through the suitcase, which holds just this task.
            self.click(347, 457)
            self.away()
            time.sleep(1)
            self.click(64, 50)
            self.away()
            self.screen(3 if task < 18 else 4 if task < 21 else 5)
            time.sleep(2)
            self.still()
            view = self.peek('**474bc0+688+4c:2')
            x, y = TREE[task][0] - view[0], TREE[task][1] - view[1]
        self.peek(f'475ef8={seed:x}')
        self.click(x, y)
        self.away()
        self.screen(10 * task)

    def wait(self, seconds):
        end = time.monotonic() + seconds
        while end - time.monotonic() > 1:
            time.sleep(.6)
            self.shot()
        time.sleep(max(0, end - time.monotonic()))

    def until_state(self, text):
        want = {k: int(v) for k, v in re.findall(r'(phase|step|screen)=(-?\d+)(?!\S)', text)}
        if not want or len(want) != len(text.split()):
            raise ValueError(f'cannot wait for "{text}" on the original')
        last = time.monotonic()
        end = last + 120
        while True:
            state = dict(zip(('phase', 'step', 'screen'), self.peek('**474bc0+688+38:2', '472ff4')))
            if all(state.get(k) == v for k, v in want.items()):
                return
            now = time.monotonic()
            if now > end:
                raise TimeoutError(f'"{text}" did not happen, but {state}')
            if now - last > 1:
                self.shot()
                last = now

    def play(self, lines):
        for line in lines:
            verb, _, rest = line.partition('#')[0].strip().partition(' ')
            if verb == 'wait':
                self.wait(int(rest) / FPS)
                self.shot()
            elif verb == 'until':
                self.until_state(rest)
            elif verb in ('click', 'rclick'):
                self.click(*rest.split(), 3 if verb == 'rclick' else 1)
            elif verb in ('move', 'press', 'release'):
                self.mouse('mousemove', *rest.split(), 'sleep', .15,
                           *{'move': (), 'press': ('mousedown', 1, 'sleep', .15), 'release': ('mouseup', 1)}[verb])
            elif verb == 'escape':
                self.orig('key', 'Escape')
            elif verb and verb != 'expect':
                raise ValueError(f'"{verb}" does not work on the original')


def capture(runs):
    """Ends the game after every run, so each starts from a fresh launch."""
    game = next((ROOT / 'work/wineprefix/drive_c/Program Files').glob('Optimus*/Zabawy*'))
    failed = 0
    for run in runs:
        task, seed = head(run)
        out = WORK / run
        out.mkdir(parents=True, exist_ok=True)
        for old in out.glob('*.png'):
            old.unlink()
        if task > 8:
            chapter = 3 if task < 18 else 4 if task < 21 else 5
            (game / 'WALIZKA.SET').write_bytes(struct.pack('<4i', chapter, task, 0, 0).ljust(80, b'\0'))
        try:
            game_now = Original(out)
            game_now.open(task, seed)
            game_now.play((RUNS / f'{run}.txt').read_text().splitlines())
            print(f'{run}: {game_now.n} shots', flush=True)
        except (TimeoutError, ValueError, IndexError) as e:
            print(f'{run}: {e}', flush=True)
            failed += 1
        finally:
            subprocess.run([ORIG, 'stop'], check=False)
    return failed


def play_port(iso, run, extra=''):
    """A dictionary from checksum to the numbers of the port's frames, their states, and its set of (block, checksum)."""
    WORK.mkdir(parents=True, exist_ok=True)
    frames, blocks, script = (WORK / f'{run}.{kind}' for kind in ('frames', 'blocks', 'script'))
    task, seed = head(run)
    script.write_text(f'record {frames}\nblocks {blocks}\n{extra}' + (RUNS / f'{run}.txt').read_text() + '\nwait 120\n')
    subprocess.run([PLAYER, '--data', iso, '--goto', str(10 * task), '--seed', str(seed), '--script', script], check=True,
                   stdout=subprocess.DEVNULL)
    where, states = {}, {}
    for line in frames.read_text().splitlines():
        crc, n, state = line.split(' ', 2)
        where.setdefault(int(crc, 16), []).append(int(n))
        states[int(n)] = state
    return where, states, {(int(i), int(c, 16)) for i, c in map(str.split, set(blocks.read_text().splitlines()))}


def play_all(iso, runs):
    """The runs with their frames, played side by side but returned in order."""
    with concurrent.futures.ThreadPoolExecutor(os.cpu_count()) as pool:
        yield from zip(runs, pool.map(lambda run: play_port(iso, run)[::2], runs))


def find(shots, where):
    """For every shot the number of its frame, or None: as many as possible, each no earlier than the one before."""
    best = [(0, None)]  # for every number of shots found: the earliest last frame, and the chain (shot, frame, before)
    for i, crc in enumerate(shots):
        frames = where.get(crc, ())
        for k in range(len(best) - 1, -1, -1) if frames else ():
            j = bisect.bisect_left(frames, best[k][0])
            if j < len(frames) and (k + 1 == len(best) or frames[j] < best[k + 1][0]):
                best[k + 1:k + 2] = [(frames[j], (i, frames[j], best[k][1]))]
    found, chain = [None] * len(shots), best[-1][1]
    while chain:
        found[chain[0]], chain = chain[1], chain[2]
    return found


def picture(path):
    import numpy as np
    from PIL import Image
    r, g, b = np.moveaxis(np.asarray(Image.open(path).convert('RGB')).astype(np.uint16), 2, 0)
    return (r >> 3 << 11 | g >> 2 << 5 | b >> 3).astype('<u2')


def taken(run):
    return [zlib.crc32(picture(p).tobytes()) for p in sorted((WORK / run).glob('*.png'))]


def equal_blocks(path, blocks):
    p = picture(path).reshape(20, 24, 20, 32).swapaxes(1, 2).reshape(400, -1)
    return sum((i, zlib.crc32(b.tobytes())) in blocks for i, b in enumerate(p))


def read_list():
    runs = {}
    for line in SHOTS.read_text().splitlines():
        if line[0] != '#':
            run, _, crc, result = line.split('\t')
            runs.setdefault(run, []).append((int(crc, 16), result))
    return runs


def accept(iso, runs):
    known = read_list() if SHOTS.exists() else {}
    for run, (where, blocks) in play_all(iso, runs):
        shots = taken(run)
        found = find(shots, where)
        parts = [None if n else equal_blocks(p, blocks) for p, n in zip(sorted((WORK / run).glob('*.png')), found)]
        known[run] = [(c, 'equal' if p is None else str(p)) for c, p in zip(shots, parts)]
        rest = [p for p in parts if p is not None]
        print(f'{run}: {len(shots) - len(rest)} of {len(shots)} equal, {rest.count(400)} more in blocks' +
              (f', the others {sorted(p for p in rest if p < 400)}' if min(rest, default=400) < 400 else ''))
    SHOTS.write_text('# Shots of the original, from tools/oracle/regress.py: run, number, CRC-32, against the port\n' + ''.join(
        f'{run}\t{i}\t{c:08x}\t{r}\n' for run in sorted(known) for i, (c, r) in enumerate(known[run], 1)))


def check(iso, runs):
    known, bad, total = read_list(), 0, 0
    if not set(runs) <= set(known):
        sys.exit(f'no shots in shots.tsv: {", ".join(sorted(set(runs) - set(known)))}')
    for run, (where, blocks) in play_all(iso, runs):
        shots = [(i, c) for i, (c, r) in enumerate(known[run], 1) if r == 'equal']
        lost = [i for (i, _), n in zip(shots, find([c for _, c in shots], where)) if n is None]
        # The check must be able to fail: a shot with one pixel changed is in no frame.
        wrong = zlib.crc32(b'one changed pixel', shots[0][1]) if shots else 0
        if find([wrong], where) != [None]:
            sys.exit(f'{run}: a wrong shot was found, so this check checks nothing')
        pictures = sorted((WORK / run).glob('*.png'))
        if [c for c, _ in known[run]] == taken(run):
            worse = [i for i, (_, r) in enumerate(known[run]) if r != 'equal' and equal_blocks(pictures[i], blocks) < int(r)]
            bad += len(worse)
            if worse:
                print(f'{run}: fewer blocks equal in shots {", ".join(str(i + 1) for i in worse)}')
        total += len(shots)
        bad += len(lost)
        if lost:
            print(f'{run}: shots {", ".join(map(str, lost))} are no longer equal')
    print(f'{bad} shots got worse' if bad else f'all {total} shots still equal')
    return bad


def report(iso, run):
    """The nearest frame between the neighbours that are equal."""
    import numpy as np
    from PIL import Image
    shots, (where, states, _) = sorted((WORK / run).glob('*.png')), play_port(iso, run)
    found = find(taken(run), where)
    frames = WORK / f'{run}.bmps'
    frames.mkdir(exist_ok=True)
    for i, n in enumerate(found):
        if n is not None:
            continue
        low = next((m for m in reversed(found[:i]) if m is not None), 1)
        high = next((m for m in found[i:] if m is not None), max(states))
        for old in frames.glob('*.bmp'):
            old.unlink()
        every = max(1, (high - low) // 400)
        play_port(iso, run, f'frames {low} {high} {every} {frames}\n')
        shot, best = picture(shots[i]), None
        for p in sorted(frames.glob('*.bmp')):
            d = picture(p) != shot
            if best is None or d.sum() < best[0].sum():
                best = d, p
        if best is None:
            print(f'{shots[i].name}: no frames between {low} and {high}')
            continue
        d, p = best
        ys, xs = np.nonzero(d)
        print(f'{shots[i].name}: {d.sum()} pixels differ from frame {int(p.stem)}, in x {xs.min()}..{xs.max()}, '
              f'y {ys.min()}..{ys.max()}; {states[int(p.stem)]}')
        out = np.asarray(Image.open(shots[i]).convert('RGB')) // 3
        out[d] = (255, 0, 0)
        Image.fromarray(out.astype(np.uint8)).save(WORK / f'{run}-{shots[i].stem}-differs.png')


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('what', choices=('capture', 'accept', 'check', 'report'))
    ap.add_argument('args', nargs='*')
    a = ap.parse_args()
    iso = None if a.what == 'capture' else a.args.pop(0)
    runs = a.args or all_runs()
    if a.what == 'capture':
        return capture(runs)
    if a.what == 'report':
        return report(iso, runs[0])
    return (accept if a.what == 'accept' else check)(iso, runs)


if __name__ == '__main__':
    sys.exit(bool(main()))
