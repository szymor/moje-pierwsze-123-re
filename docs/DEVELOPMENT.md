# Developing mp123

[![Build](https://github.com/szymor/moje-pierwsze-123-re/actions/workflows/build.yml/badge.svg)](https://github.com/szymor/moje-pierwsze-123-re/actions/workflows/build.yml)

The technical side of the project: a reimplementation in C17 with SDL3, which aims to match the original pixel for
pixel at 640×480.

## Building

Requirements: a C17 compiler, CMake ≥ 3.20, Ninja, SDL ≥ 3.4. FFmpeg (libavcodec, libavutil) is optional. Without
it, the build leaves out the intro videos.

```bash
cmake -S . -B build -G Ninja
cmake --build build
./build/mp123 --data "Moje pierwsze 1 2 3.iso"
```

To cross-compile for Windows with MinGW-w64:

```bash
tools/build-ffmpeg.sh windows
cmake -S . -B build-win -G Ninja -DCMAKE_TOOLCHAIN_FILE=cmake/mingw-w64.cmake
cmake --build build-win
```

To build the self-contained packages: `tools/build-ffmpeg.sh linux && tools/package linux` (or `windows`).

CMake options: `MP123_VIDEO` (default `ON`), `MP123_SANITIZE` (ASan + UBSan), `MP123_FUZZ` (libFuzzer targets,
needs Clang), `MP123_PACKAGE`.

## Testing

```bash
tools/check                              # format readers and unit tests, no disc needed
tools/check "Moje pierwsze 1 2 3.iso"    # also checks against the disc
tools/fuzz 60                            # fuzz the format readers for 60 seconds
python3 tools/oracle/regress.py check "Moje pierwsze 1 2 3.iso" z01a   # compare with the original running under Wine
```

Scripted play-throughs live in `tests/scripts/` and need the disc:

```bash
./build/mp123 --data "Moje pierwsze 1 2 3.iso" --goto 10 --seed 4000 --script tests/scripts/z01-mode-a.txt
```

Developer options: `--goto`, `--seed`, `--script`, `--save`, `--no-save`, `--view`, `--background`, `--shot`, `--at`.
Run `mp123 --help` for details.

## Port additions

Every difference from the original can be switched on or off, and each one is recorded in
[PORTING_PLAN.md](PORTING_PLAN.md#port-additions). For example, the port starts in a window, while the original
always ran full screen.

## How it was made

The behaviour of the original was worked out from its disassembly and from running it under Wine. The rules were
written down first, and then fresh code was written from them. No decompiled code was translated. The documentation
covers all of this:

- [formats/](formats/): the file formats on the disc (IMG pictures, sprites, resources, AVI)
- [re/](re/): how the original's shell, display and sound work, and how to run it as a reference
- [tasks/](tasks/): the rules of each of the 24 tasks
- [PORTING_PLAN.md](PORTING_PLAN.md) and [PORTING_GUIDELINES.md](PORTING_GUIDELINES.md): decisions, milestones and project rules

### Layout

| Path | Contents |
|---|---|
| `src/vfs/` | Disc and ISO access |
| `src/formats/` | One reader per file format |
| `src/engine/` | The game core, which steps one frame at a time with no clock and no window |
| `src/screens/` | One file per screen or task |
| `src/player/` | `mp123`: the window, viewer and script runner |
| `src/tool/` | `mp123tool`, a command-line tool that runs without a window |
| `tools/` | Reference Python readers, packaging, fuzzing, the Wine oracle and Ghidra setup |
| `tests/` | Unit tests, fuzz targets and scripted play-throughs |

## Contributing

Please read [PORTING_GUIDELINES.md](PORTING_GUIDELINES.md) first. Most importantly, **never commit anything taken
from the disc or derived from it**: assets, screenshots, extracted resources, Ghidra databases or decompiled code.
The only exception, made by the project owner, is the README screenshots in [screenshots/](screenshots/).

## Licence

The code, scripts and documentation in this repository are under the [MIT License](../LICENSE). *Moje pierwsze
1 2 3* and all of its content belong to their owners. This project is an independent reimplementation and is not
affiliated with them. SDL and FFmpeg, which are bundled in the packages, keep their own licences; see
[packaging/NOTICES.txt](../packaging/NOTICES.txt).
