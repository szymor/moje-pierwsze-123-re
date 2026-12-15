# Inventory notes (M0)

Every file on the disc is listed and classified in [manifest.tsv](manifest.tsv). Evidence labels are those of
[PORTING_PLAN.md](PORTING_PLAN.md).

```bash
python3 -I tools/manifest.py "Moje pierwsze 1 2 3.iso" docs/manifest.tsv --check
```

| Class | Files | Meaning |
|---|---|---|
| `content` | 1363 | Media in the game's own folders. Not proof that the game uses each file |
| `game-exe` | 1 | `SETUP/MP123.EXE`; the port reads its resources |
| `state` | 3 | Settings and saved progress |
| `marker` | 1 | `MP123.CD`, empty |
| `installer` | 6 | Autorun, installer, its help and icon |
| `redist` | 3037 | DirectX 5 and `IMAGEHLP.DLL` (imported by `INSTALUJ.EXE`, not by the game) |
| `leftover` | 4 | `SEQ/TEST1..4.SEQ`. Suspected only. `TEST1`/`TEST2` are copies of `MENUA/M01`/`M02` |

## Names in the EXE against files on the disc

```bash
python3 -I tools/names.py extracted/SETUP/MP123.EXE docs/manifest.tsv
```

This compares file names with strings in `.data` **[strings]**; no code was traced. Names may also be built at
run time, so each item below is a question for M3 and M5, not a conclusion.

- 137 of the 530 files in `SEQ/` are never named, most of them `Znn_8x`. Either unused, or the name is built in
  code.
- Some names exist in two spellings on the disc, e.g. `Z1_8M` and `Z01_8M`.
- 25 media-like names in the EXE have no file, e.g. `DZ14L7`, `Z14_13C`, `Z21DLS2`. The original must tolerate a
  missing file there, or never ask for it.
- `SEQ/Z23_8B.SEQ` is empty on the disc. The port must survive loading it.

## Analysis database

```bash
tools/ghidra/setup.sh "Moje pierwsze 1 2 3.iso"
```

Creates `ghidra/mp123.gpr` and the text export `ghidra/export/` (`functions.tsv`, `strings.tsv`,
`decompiled.c`). Both are ignored by git.

Result on 2026-12-15: 1396 functions, 488 of them link thunks that Ghidra resolved, none failed to decompile,
136 of the other 908 named (mostly by library signatures). Starting points, not traced yet **[disasm]**:

| Function | Why |
|---|---|
| `FUN_0045a3e0`, `FUN_0045a700`, `FUN_0045a9d0` | Compare the `ASPR`/`ACSP` magics |
| `FUN_0040fbe0` | Writes an `IMG ` header |
| `FUN_004432d0` | Calls `timeSetEvent` |
| `FUN_004439f0` | Holds the `TimeFunc()` DirectSound message |
| `FUN_0042f400`, `FUN_0042f5de` | Name the three AVI files |
| `FUN_00444310`, `FUN_004443d0` | Name `walizka.set` |
| `FUN_0045e2c0`, `FUN_0045e310` | Name `zadania.cfg` |
| `FUN_0043dcb0`, `FUN_004632c0` | Name the `RasterFont` resource type |
| `FUN_00437320` | Names the `X:\NIEBO` files; dead code ([re/shell.md](re/shell.md)) |
