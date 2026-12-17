# mp123: working notes for AI agents

A C17/SDL3 reimplementation of the 1997 Win32 CD-ROM *Moje pierwsze 1 2 3* (Optimus Nexus).

Read first:
- `docs/PORTING_GUIDELINES.md`: rules for the whole project. Its "Rules that are not optional" always apply.
- `docs/PORTING_PLAN.md`: owner decisions, milestones and status, risks.
- `docs/INVENTORY.md` and `docs/manifest.tsv`: what is on the disc.
- `docs/formats/`: format specs. `docs/re/`: how the original behaves, and how to run it (`oracle.md`). `docs/tasks/`: the rules of each task.

Hard rules:
- Never commit or package anything from the disc or derived from it: assets, screenshots, extracted resources,
  Ghidra databases, decompiled code. `extracted/`, `ghidra/`, `shots/`, `out/` and `work/` are ignored for this.
  The only exception, by the owner: the README screenshots in `docs/screenshots/`. Add no others.
- Write rules down from the disassembly, then write fresh code. Never translate decompiled code.
- Label claims about the original with their evidence, using the plan's labels; cite function addresses.
- Every change from the original is a switchable port addition, recorded in the plan.
- Files from the disc are untrusted input: run Python that reads them with `-I`, bounds-check in C.

Commands:

```bash
cmake -S . -B build -G Ninja && cmake --build build
```

```bash
tools/check "Moje pierwsze 1 2 3.iso"
```

```bash
./build/mp123 --data "Moje pierwsze 1 2 3.iso"
```

```bash
./build/mp123 --data "Moje pierwsze 1 2 3.iso" --goto 10 --seed 4000 --script tests/scripts/z01-mode-a.txt
```

```bash
./build/mp123 --data "Moje pierwsze 1 2 3.iso" --view ZADANIA/Z01.GFX#0
```

```bash
./build/mp123 --data "Moje pierwsze 1 2 3.iso" --view SEQ/DZ1L1.SEQ --background ZADANIA/Z01.GFX#0
```

```bash
tools/build-ffmpeg.sh windows
```

```bash
cmake -S . -B build-win -G Ninja -DCMAKE_TOOLCHAIN_FILE=cmake/mingw-w64.cmake && cmake --build build-win
```

```bash
tools/build-ffmpeg.sh linux && tools/package linux
```

```bash
python3 tools/oracle/regress.py check "Moje pierwsze 1 2 3.iso" z01a
```

```bash
tools/fuzz 60
```

```bash
python3 -I tools/manifest.py "Moje pierwsze 1 2 3.iso" docs/manifest.tsv --check
```

```bash
7z x -y -oextracted "Moje pierwsze 1 2 3.iso" '-x!REDIST'
```

```bash
python3 -I tools/names.py extracted/SETUP/MP123.EXE docs/manifest.tsv
```

```bash
tools/ghidra/setup.sh "Moje pierwsze 1 2 3.iso"
```

`setup.sh` refuses to overwrite an existing Ghidra project. Search its text export with
`rg PATTERN ghidra/export/`.

Layout: `src/vfs/` (the disc), `src/formats/` (one reader per format), `src/tool/` (`mp123tool`, headless),
`src/engine/` (one step per frame, no clock, no window), `src/screens/` (a file per
screen or task; `task.c` is what tasks share, `carry.c` what 12 and 13 share), `src/player/` (`mp123`: window, viewer, script runner),
`tests/` (hand-made data; `tests/scripts/` play the game and need the disc; `tests/original/` runs on both programs), `tools/mp123fmt.py` (reference
reader), `tools/oracle/` (the original under Wine). Every format gets a Python and a C reader whose dumps must be
identical; add new dumps to `tools/check`.

SDL's `SDL_min`, `SDL_max` and `SDL_clamp` are macros that evaluate their arguments twice: never put a call with side
effects in them.
