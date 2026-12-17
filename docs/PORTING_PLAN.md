# Porting plan: *Moje pierwsze 1 2 3* (Zabawy Matematyczne / Klasa 123)

*Status: accepted 2026-12-15 with the defaults in §0; M0 to M3 done, see §4. First written 2026-12-09, based on a
first inventory of the disc image and a static look at the main EXE (headers, imports, resources, strings).
What has been traced and observed since is in `docs/formats/` and `docs/re/`. Follows
[PORTING_GUIDELINES.md](PORTING_GUIDELINES.md) (version 2026-11-28); section
references (§n) point there.*

Evidence labels used below: **[data]** = read from file headers/bytes, **[strings]** = string or import seen
in the EXE (not traced to a function), **[hyp]** = hypothesis to confirm.

---

## 0. Decisions for the project owner

The owner accepted the plan's defaults on 2026-12-15.

| Decision | Status |
|---|---|
| Target platforms | **Decided:** Linux x86-64 and Windows x86-64 only. No web/mobile builds, but keep their cheap constraints (guidelines §6). |
| Fidelity bar | **Decided:** pixel-identical at 640×480; enhancements only as switchable port additions. |
| Language / libraries / build | **Decided:** C17 + SDL3 + CMake; FFmpeg (LGPL build) only for the three intro AVIs. |
| Quoted screenshots in RE docs (guidelines §1 rule 2 exception) | **Decided:** owner exception for six unscaled screenshots of the port in `docs/screenshots/`, shown in `README.md` and credited to the rights holder. Nowhere else, never in packages, tests or runtime data. |
| Intro videos | **Decided** (defaults accepted): link FFmpeg (libavcodec, LGPL, dynamic). See §6 risk R4. |
| Licence of new code, packaging, release | **Packaging decided** (default accepted): Linux tarball and Windows zip, no AppImage. **Licence decided** 2026-12-17: MIT ([LICENSE](../LICENSE)), for the new code only. **Release decided** 2026-12-17: CI replaces one release, `latest`, after every push to master for which all jobs pass. |

---

## 1. What is on the disc

### 1.1 Identification **[data]**

| Item | Value |
|---|---|
| Image | `Moje pierwsze 1 2 3.iso`, 424 128 512 bytes, SHA-256 `0c0ce7c9…9c6a8` |
| ISO 9660 | Volume `MP123`, system `WINDOWS95`, publisher `OPTIMUS-NEXUS`, preparer date `07.11.97`; no Joliet, no Rock Ridge; 206 946 sectors (the file has 148 extra trailing sectors, all zero) |
| Main program | `SETUP/MP123.EXE`, PE32 i386 GUI, linked 1997-11-12, VERSIONINFO "NEXUS mp123" 1.0.0.1, language 0x0415 (Polish), SHA-256 `8c8c1fa7…29d8e` |
| Title strings | "Zabawy Matematyczne", "Klasa 123" **[strings]** |
| Compiler | Microsoft Visual C++ (MSVC CRT messages, `R60xx` table) **[strings]**. **Incrementally linked**: `.text` starts with a jump-thunk table (`0x401000: jmp 0x44bc20`, `0x401005: jmp 0x43bcc0`, …) **[disasm]**, typical of a non-release build — code is likely lightly optimised, which helps decompilation. Randomness is the MSVC `rand()` (0x464900: seed × 0x343FD + 0x269EC3, bits 16–30) **[disasm]**; its seeding is still to be found (M3) |

Audio tracks: a plain `.iso` cannot show them. The EXE imports no CD-audio MCI calls (only `MCIWndCreateA`),
so Red Book audio is unlikely **[hyp]**; confirm from the physical disc's TOC if available.

### 1.2 Layout

The disc is split into a part that the installer copies to the hard disk (`SETUP\`) and a part read from
the CD at run time **[hyp from directory structure + installer strings]**.

| Path | Count / size | Content |
|---|---|---|
| `AUTORUN.EXE`, `AUTORUN.INF`, `MP123.ICO` | | Launcher: reads `HKLM\Software\Optimus Nexus\Zabawy Matematyczne\ProgramExecutable`, else runs `instaluj.exe` **[strings]**. *Drop.* |
| `INSTALUJ.EXE` | 837 KB | Custom Polish installer/uninstaller (copies `SETUP\` to `C:\Program Files\Optimus Nexus\Zabawy Matematyczne`, Start-menu link, DirectX). *Drop.* |
| `INF_123.HLP`, `.GID` | 62 KB | WinHelp 3.1 file. The game EXE imports no `WinHelp`, while `INSTALUJ.EXE` imports `WinHelpA` and names `inf_123.hlp` **[imports, strings]**: it belongs to the installer. *Drop.* |
| `IMAGEHLP.DLL`, `REDIST\` (DirectX 5 redistributable, ~142 MB, ~3000 files) | | Redistributables. *Drop.* |
| `MP123.CD` | 0 bytes | CD marker; the EXE checks `X:\mp123.cd` over `GetLogicalDrives`/`GetDriveTypeA` and shows "Proszę włożyć płytę 'Zabawy Matematyczne' do napędu CD-ROM." **[strings]**. *Drop the check; use the file only to recognise a valid image.* |
| `SETUP\MP123.EXE` | 1.9 MB (1.4 MB resources) | The game. |
| `SETUP\MP123.CFG` (44 B), `ZADANIA.CFG` (96 B), `WALIZKA.SET` (80 B) | | Settings and saved progress. `ZADANIA.CFG` and `WALIZKA.SET` are all zeros on the disc; `MP123.CFG` holds non-zero defaults (first u32 = 0x58) **[data]**. `ZADANIA.CFG` = 24 × u32 per task, `WALIZKA.SET` = "suitcase" collectibles **[hyp]**. Port stores these under `SDL_GetPrefPath()`. |
| `SETUP\IMG\1..13.IMG` | 13 | Full-screen 8-bit images (`IMG\%d.IMG` **[strings]**). |
| `SETUP\SEQ\` | 72 | First speech animation of each task (`DZnL1`) + `Znn_8D`/`Znn_8M` animations per task. |
| `SETUP\WALIZKA\LZ1..24.SEQ`, `LZNA.SEQ` | 25 | Suitcase reward sprites (`walizka\lz%d.seq` **[strings]**). |
| `SETUP\WAV\` (189), `SETUP\MUZYKA\JEDEN.WAV`, `DWA.WAV` | | Commonly used sounds, two music loops. |
| `MENUA\` | 70 SEQ + 7 GFX, 29 MB | Main menu / map screens (`DROGA` = road, `DRZEWO` = tree, `CHMURY` = clouds, `WAGONY` = wagons, `AUTORZY` = credits) and their animations (`m%.2d`, `m%.2db`, `mn%.2d`, `8m1%.2d`…). |
| `ZADANIA\Z01..Z25.GFX` (no Z24) | 24, 20 MB | One background/sprite bundle per task (*zadanie* = task). |
| `SEQ\` | 530, 59 MB | Per-task animations: `DZnLm` (speech), `Znn_*` (task objects), `DL20L7..9`, `M2_1A/C/D`, `TEST1..4`. |
| `WAV\` | 431, 71 MB | Speech and effects: `DZ*` (speech, paired with `SEQ\DZ*.SEQ`), `DLICZn` (numbers 0–100, *liczba*), `DEND*`, `DLS*`, `DS*`, `DLP*`, `KLIK`, `CISZA`… |
| `MUZYKA\TRZY.WAV` | 5.7 MB | Third music piece (135 s). |
| `WSTEP\LOGO.AVI`, `WSTEP.AVI`, `PIOSENKA.AVI` | 47 MB | Logo, intro, song (*piosenka*) videos. |

Dev leftovers in the EXE: `X:\WOJNA\*.SEQ`, `X:\WOJNA\MENU.IMG`, `X:\NIEBO\*.spr`, `layer1.l`, `TLO.IMG`,
string `Mp123TestMap`, and `SEQ\TEST1..4.SEQ` on the disc **[strings/data]**. Probably dead code from the
studio's engine or another title. **Confirmed unreachable in M3 and dropped:** [re/shell.md](re/shell.md).

### 1.3 File formats (first look) **[data]**

All little-endian. Every count below is from a full scan of the extracted disc.

| Format | Where | Observations so far |
|---|---|---|
| `IMG ` | 52 pictures: 13 stand-alone, 36 in GFX bundles, 3 EXE `IMAGE` resources | **Solved, see [formats/img.md](formats/img.md).** LZW or RLE. The 8-bit files in `SETUP\IMG` are dissolve masks, not pictures. |
| `ASPR`, `ACSP`, `SPRT` | 100 + 596 `.SEQ` files (one more, `SEQ\Z23_8B.SEQ`, is **empty**), 33 `ANISPRITE` EXE resources, inside GFX | **Solved, see [formats/sprite.md](formats/sprite.md).** Run-length rows with transparency and weights; `ACSP` is LZW-packed and holds only changes between frames. |
| `GFX` | 31 files | Concatenation of `IMG `, `ASPR`, `ACSP` and `SPRT` chunks with **no directory or names**; the EXE reads them in a fixed order **[disasm]**. All 31 walk to the last byte. Names like `Z05_10b`, `Z5DLS4` in the EXE are WAV/SEQ names, not GFX entries. |
| WAV | 623 files | All RIFF PCM 16-bit mono, 22 050 Hz (one at 32 000 Hz). SDL loads them directly. |
| AVI | 3 | `LOGO`: MS Video 1 (CRAM) 400×300 15 fps, 555 RGB + PCM 44.1 kHz. `PIOSENKA`: Cinepak 400×300 15 fps + PCM 22 kHz. `WSTEP`: **Indeo 3** 640×480 9 fps + 8-bit PCM 22 kHz. Played by `MCIWndCreateA` **[strings]**. |
| `RASTERFONT` | 1 EXE resource | `FONT` header, 256 glyphs, 8×16 1-bpp (VGA-style): the program draws some text at run time **[hyp: find where — score, numbers, debug?]**. |
| Cursors | 5 `GROUP_CURSOR` | 32×32: three monochrome, two 4-bpp colour. Check for AND=1/XOR=1 inverted pixels (§6 cursors). |
| Menu / accelerators | `MENU 101` | Plik: Exit (Esc); Opcje: Dźwięk (Ctrl+D), Muzyka (Ctrl+M), Pełen Ekran (Alt+Enter); Pomoc: O programie. Plus one OK/Cancel dialog. Text is CP1250 Polish. |

Pixel format: the game renders in **16-bit colour** and stores its art as **RGB565**; it converts to 555 only for a
555 surface **[disasm, oracle]**. The port keeps a 640×480 RGB565 framebuffer (not indexed) and presents it as an
`SDL_PIXELFORMAT_RGB565` texture.

### 1.4 What the EXE does **[strings/imports]**

- **Graphics:** DirectDraw (`DirectDrawCreate`), window with menu, windowed or full-screen (Alt+Enter).
- **Sound:** DirectSound (`DirectSoundCreate`, "TimeFunc() could not lock DirectSoundBuffer"), plus
  `waveOut*` and `sndPlaySoundA` (`klik.wav`, `klik2.wav`), `mmio*` RIFF reading (and writing? `mmioWrite`,
  `mmioCreateChunk` — check whether anything is recorded or saved).
- **Timing:** `timeBeginPeriod` + `timeSetEvent` (multimedia timer, ~1 ms resolution) and `GetTickCount`; a
  DirectSound buffer is locked inside a timer function. Win95-era timing, not the 55 ms tick (§4).
- **Video:** `MCIWndCreateA` for the three AVIs.
- **Entry points found with radare2** (VA, `.text`; starting points only, nothing traced yet) **[disasm]**:
  `ASPR`/`ACSP` magic comparisons at `0x45a447`/`0x45a4a9`, `0x45a750`/`0x45a7a9`, `0x45aa65`/`0x45aad0`
  (three loaders: file, resource and GFX-embedded **[hyp]**); an **IMG writer** at `0x40fc4d` that builds an
  `IMG ` header with bpp 16 and opens a file with `"w+b"` (a screenshot/dump feature; it shows the
  uncompressed layout); `timeSetEvent` called at `0x443341`; `"RasterFont"` used at `0x43dcc8`;
  `SetCursor` at `0x43e8a1`, `0x43e8b2`, `0x43e8df`; `GetTickCount` used at `0x4112aa`, `0x42d441`,
  `0x4574f3`, `0x457713`. radare2's `aaa` mis-sizes functions because of the thunk table (sizes of
  ~360 KB); use Ghidra for the real analysis or tell r2 to follow the thunks.
- **Game logic is hard-coded in C, task by task.** The data section holds, for each task Z01–Z25, the GFX
  path and the list of speech/sound/animation names it uses (e.g. `ZADANIA\Z05.GFX`, `DZ5L1..5`,
  `Z05_10b`, `DLICZ%d`, `DEND%d`). There is no scene database on the disc. **This is the defining fact for
  the port:** the engine is small (images, sprites, animations, sound), but each of the 24 tasks plus the
  menus, map, suitcase and credits is its own piece of code whose rules must be recovered (§4, §7).

### 1.5 Existing work to check first (§1.1)

- Web search on 2026-12-15 (title, publisher, `ASPR`/`ACSP`/`AniSprite`): nothing found, neither an engine nor
  format notes. Not exhaustive; no list of ScummVM engines was checked game by game.
- The owner's `abc-sdl` port covers *Moje Pierwsze ABC* (Optimus Nexus, 1996), but that is a Win16 Delphi program
  with other formats. Its disc-image reader, audio clock, test harness and FFmpeg build scripts may be reusable.
- Other Optimus Nexus titles of 1996–1998 may share the `IMG `/`ASPR`/`ACSP` formats and engine code.
  If another reverse-engineering project of one of their titles exists (including the owner's own), reuse
  its format specs and readers.

---

## 2. Architecture of the port

Follows §6 with these title-specific choices:

- **Core (headless library):** `vfs/` (ISO 9660 + directory back ends; a *merged view* where a lookup of
  `WAV\X.WAV` tries `SETUP\WAV\X.WAV` then `\WAV\X.WAV`, mirroring "installed files first, then CD" — the
  real lookup order must come from the EXE's path-building code), `formats/` (`img`, `aspr`, `acsp`, `gfx`,
  `lzdecomp`, `wav` via SDL, `rasterfont`, `cursor`, PE resource reader), `text/` (CP1250 → UTF-8),
  `util/` (LE readers, bounds-checked).
- **PE resource reader in the port:** load `ANISPRITE`, `IMAGE`, `RASTERFONT`, cursors and menu strings from the
  user's `MP123.EXE` at run time (inside the image), never extracted into the repo.
- **Engine:** non-blocking state machine stepped once per frame (SDL3 main callbacks). One module per
  screen: intro (videos), main menu/map (`MENUA`), suitcase (`WALIZKA`), credits (`AUTORZY`), and
  `tasks/z01.c … z25.c`, each implementing its task from a written spec (`docs/tasks/Znn.md`), named
  after the original's function addresses.
- **Display:** 640×480 RGB565 framebuffer, logical presentation with integer/smooth scaling, F11/Alt+Enter
  full-screen (Alt+Enter is original; the window/full-screen switch itself is reproduced, not the DirectDraw
  mode change). Window client area and the Win95 menu bar: decide whether the port shows a menu bar
  (original has one in windowed mode) — reproduce its functions (sound/music toggles, exit, about) as an
  in-window overlay or native-looking strip, recorded as a decision.
- **Cursors:** drawn into the frame (handles scaling and inversion).
- **Audio:** SDL3 audio streams; mixer needed (DirectSound allowed simultaneous music + speech + effects
  **[hyp, verify channel count and priorities]**). Speech animations (`DZ*.SEQ` + `DZ*.WAV`) and any other
  sound-synced animation use the **audio clock as master** (§6). Separate music and sound volume/mute matching
  the original's Dźwięk/Muzyka toggles.
- **Video:** behind a `video_decoder` interface. Default: libavcodec (LGPL, dynamically linked) for
  msvideo1/cinepak/indeo3, decoded on the user's machine; never ship transcodes. Fallback if the owner
  rejects FFmpeg: vendored Cinepak and MS Video 1 decoders are small; Indeo 3 is the hard one (R4).
- **Settings & saves:** `MP123.CFG`, `ZADANIA.CFG`, `WALIZKA.SET` equivalents in the pref path, in the
  original binary layout if that costs nothing (lets a user import their old saves), plus the data path.
- **Tools:** CLI `mp123tool` (manifest, dump any format/resource as text/JSON, export frame hashes),
  viewer mode (show any IMG/ASPR/ACSP/GFX entry), `--goto <screen|task>`, input scripts, state dump, a
  deterministic mode (virtual clock, fixed seed, MSVC `rand()` if the original uses it), `tools/check`.

### Dropped on purpose (§6)

CD-drive detection and `mp123.cd` check, AUTORUN, installer/uninstaller, registry keys, DirectX setup,
`IMAGEHLP.DLL`, DirectDraw mode switching and 555/565 conversion (port is always 565 internally), the low-memory `*8M` menu variants, WinHelp
file (unless used), `X:\WOJNA` / `X:\NIEBO` dev paths and `TEST*.SEQ` (after proving them unreachable),
`OutputDebugStringA` diagnostics.

---

## 3. Analysis setup

1. **Repository hygiene first:** `.gitignore` for `*.iso`, `*.bin`, `*.cue`, `extracted/`, `ghidra/`,
   `*.gpr`, `*.rep`, `shots/`, `out/`. The ISO is currently untracked; keep it that way.
2. **Manifest script** `tools/manifest.py` (path, size, magic, SHA-256 from the ISO) and its committed
   output `docs/manifest.tsv`. Record the pressing (hashes in §1.1).
3. **Ghidra project** for `MP123.EXE` (PE32 — no Win16 set-up needed): auto-analysis, apply MSVC
   signatures (FID) to separate CRT from game code, resolve the incremental-link thunks, then start from
   strings and the addresses in §1.4: the per-task name tables, `IMG `/`ASPR`/`ACSP` magic comparisons,
   the IMG writer, `TimeFunc`, `walizka.set`, `zadania.cfg`. radare2 (installed) is good for quick
   scripted byte/immediate searches (`/x`, `/ad/`) and xrefs from the shell. Keep a text export
   (functions, strings, xrefs) outside the repo for `rg`. Use a separate Ghidra project from other titles.
4. **Running the original (oracle):** Wine on Linux under Xvfb with a dedicated prefix, image loop-mounted
   (or extracted folder) as a CD-ROM drive labelled `MP123`, `SETUP\` contents copied to a "Program Files"
   directory as the installer would. DirectDraw 16-bit modes under Wine work in windowed mode; force a
   virtual desktop for reproducible screenshots. Second oracle: Windows 98 SE in QEMU/86Box with DirectX 5.
   On modern Windows the EXE may run natively with a DirectDraw wrapper; useful for humans, not for the
   harness. Scripts under `tools/oracle/` with timeouts.

---

## 4. Milestones

Each ends with a check against the original (§9), not just a build.

| # | Milestone | Content | Done when |
|---|---|---|---|
| M0 | Inventory & scaffolding | §3 items 1–3; this plan reviewed; owner decisions in §0 answered; `CLAUDE.md` pointing to guidelines, plan and commands | Manifest committed; every file classified (content / redistributable / leftover) |
| M1 | Skeleton + VFS + IMG | CMake + SDL3 skeleton (Linux native, Windows via MinGW-w64 cross build in CI from day one); ISO and directory VFS with merged `SETUP\` view; Python reference reader for `IMG ` incl. the LZ decompressor (method 0x33/0x13) and method 2; C reader; viewer mode | Python and C dumps `cmp`-identical over all 44 IMG files + 3 EXE resources; decoded menu background matches an oracle screenshot pixel-exactly |
| M2 | All formats | `ASPR`, `ACSP`, `GFX` (chunk walk consuming every byte), PE resources (`ANISPRITE`, `IMAGE`, `RASTERFONT`, cursors, menu), 8-bit IMG palettes, settings/save files; animation player in the viewer with audio-master sync for `DZ*` pairs | Every SEQ/GFX/IMG on the disc parses to its last byte in both readers; frame hashes agree; a speech animation plays in sync with its WAV |
| M3 | Static analysis of the shell | Trace and write up: start-up sequence (videos, title), main menu/map navigation (`MENUA`), how a task is selected and finished, progress saving (`ZADANIA.CFG`), suitcase (`WALIZKA.SET`, `LZ*.SEQ`), credits, options menu, cursor rules, sound mixing/priorities, timer rates, how GFX entries are addressed | Specs in `docs/re/` with addresses; dead code (`WOJNA`, `NIEBO`) listed |
| M4 | Engine MVP: one screen end to end | Intro → menu → **one simple task** (Z01) playable to completion with speech, sounds, scoring and return to menu; first manual pixel comparisons | Z01 screens pixel-identical to Wine shots (cursor hidden, masks recorded) |
| M5 | All tasks | Z02–Z25 in batches of ~4, each from a per-task spec (`docs/tasks/Znn.md`: objects, hit areas, rules, number ranges, random choices, speech order, success/failure feedback, reward) | Each task completed in the port and compared against the oracle on its named screens |
| M6 | Video, options, polish | AVIs via the chosen decoder; Dźwięk/Muzyka/full-screen toggles; settings and saves persisted; keyboard handling as original + marked port additions; about dialog | Intro videos play with sound in sync; options behave like the original |
| M7 | Regression harness & packaging | Automated screen list (Wine shots vs port, masks, diff report, deliberate-failure test), `tools/check`, ASan/UBSan runs, fuzzing the format readers with disc files as seeds; CPack: Linux tarball/AppImage + `.desktop`, Windows zip with SDL static; CI builds both | `tools/check` green on both platforms; packages run with nothing installed and no game data inside |

Rough effort split: M1–M2 ≈ 20 %, M3 ≈ 15 %, M4 ≈ 10 %, **M5 ≈ 40 %** (24 hand-coded tasks), M6–M7 ≈ 15 %.

---

### Status

| # | State |
|---|---|
| M0 | Done 2026-12-15: manifest, classification, Ghidra project script, notes ([INVENTORY.md](INVENTORY.md)) |
| M1 | Done 2026-12-15: all 52 pictures equal in C and Python; title screen equal to the original on every pixel, menu background equal outside its sprites ([re/oracle.md](re/oracle.md)). The CI workflow has not run yet: the repository has no remote |
| M2 | Done 2026-12-15: all animations, resources, font and cursors equal in C and Python; the whole menu screen, sprites and tool bar included, and the talking monkey of task 1 equal to the original on every pixel; the viewer plays animations with the sound as clock. `MP123.CFG`, `ZADANIA.CFG` and `WALIZKA.SET` are described ([formats/res.md](formats/res.md)), their readers come with the code that uses them. Exceptions to "parses to its last byte": files with bad sectors ([formats/sprite.md](formats/sprite.md)) |
| M3 | Done 2026-12-15: [re/shell.md](re/shell.md), [re/tasks.md](re/tasks.md), [re/sound.md](re/sound.md), file contents in [formats/res.md](formats/res.md). Navigation, suitcase, train, credits and saving checked against the running original; what was only read from the code is listed in [re/oracle.md](re/oracle.md) |
| M4 | Done 2026-12-15: title, road map and task 1 ([tasks/Z01.md](tasks/Z01.md)) play from start to finish in both modes, with saving. Two sessions of the original, 253 shots from the road into task 1 and back, all equal a frame of the port on every pixel, no masks; so do the road's eight stops after coming back from a task ([re/oracle.md](re/oracle.md)). Left out until their milestones: videos (M6), the other screens and the suitcase (M5); the port says so in its log and returns to the road. Sound was compared by name and order only as far as the code goes, not by a trace of the original |
| M5 | Done 2026-12-17. Three more maps, train, suitcase, credits; compared with the original, 56 of 66 shots equal, the others are walking frames, one-pixel arrivals (R12), a train position not replayed, and a stale column at the train's far end (not reproduced). Shared task code in `src/screens/task.c`. Tasks 2–8, the rest of the road, are built and compared on 2026-12-16, in all modes to the end: every layout equal, and all shots but loops at other frames ([re/oracle.md](re/oracle.md)). The Windows build under Wine draws the same 21,000 frames as the Linux one in five scripts. Tasks 9–16, the tree, are built and compared the same day, in both modes to the end; every remaining difference is the map, a loop at another frame, a press moment, or a drawing defect under R13. The Windows build draws the same 15,504 frames in three of their scripts. Tasks 17–24, the clouds, are built and compared on 2026-12-17, in both modes to the end; what remains different is explained in their specs. The Windows build draws the same 18,445 frames in three of their scripts. Not compared in tasks 2–24: the reminders, and repeat, again and new |
| M6 | Done 2026-12-17: the three videos play with sound ([formats/avi.md](formats/avi.md)), the start-up sequence behaves like the original's, checked under Wine with stand-in videos; the videos' pictures cannot be compared there, only with the `ffmpeg` program. Ctrl+S, the only working option of the original, is in and saved in `MP123.CFG`; its menu with the other options and the about box is never shown and has no code, so there is none in the port. FFmpeg for Windows is built by `tools/build-ffmpeg.sh`: LGPL, two DLLs, the three decoders only. The Windows build under Wine draws the same 10,901 frames from the first video to the road |
| M7 | Done 2026-12-17, but for CI, which has never run (no remote). `tools/oracle/regress.py` plays 43 runs, every task and mode, on the original and on the port: 2988 of 3812 shots are equal on every pixel, 412 more in every part of the picture by itself, the rest in at least 388 of 400 parts ([re/oracle.md](re/oracle.md)). Parts instead of masks. `tools/check` repeats it without Wine. `tools/fuzz` fuzzes the readers with the disc's files as seeds. `tools/package` builds the Linux tarball and the Windows zip, and checks that nothing of the disc is in them. The first ran with glibc and the disc image only, the second in a fresh Wine, not on real Windows. The tarball built here needs glibc 2.44; the one from CI should need 2.35 |

## 5. Testing

As §8, with these specifics:

- Format layer: Python vs C canonical dumps over the whole disc; VFS ISO back end vs extracted directory;
  AVI frames vs `ffmpeg` decode (if FFmpeg is used, compare against a second decoder for MS Video 1/Cinepak).
- Self-test: every name in the EXE's per-task tables resolves to a file in the merged VFS; every GFX
  index the code uses exists.
- Determinism: virtual clock + seeded RNG. The game uses the MSVC `rand()`
  (0x464900): reproduce it and its seeding, so oracle and port can be driven to the same state, or steer them
  through `--goto task --seed`.
- Screen tests run the port with `SDL_VIDEO_DRIVER=offscreen`, `SDL_AUDIO_DRIVER=dummy`, compare the
  640×480 client area only.
- Audio is checked by event traces (which WAV started when, on which channel) against `WINEDEBUG=+dsound,+winmm`
  traces of the original, not by ear.

---

## 6. Risks and open questions

| # | Risk / question | Mitigation |
|---|---|---|
| R1 | **Game logic is code, not data.** 24 tasks + shell must be reverse-engineered individually; largest cost and the main source of fidelity bugs. | Per-task specs before code; start with the simplest task; record every rule with an address; oracle recordings of each task's success/failure paths. |
| R2 | ~~The LZ-like compression is unknown.~~ **Closed in M1:** LZW variant, [formats/img.md](formats/img.md). `ACSP` frames call the same decoder (0x45e180), not decoded yet. | Find the decompressor via xrefs from the magic checks; write it down as a rule set; Python reader first; acceptance = unpacked size matches header for every chunk on the disc. |
| R3 | ~~555 vs 565 handling, and 8-bit `SETUP\IMG` palettes.~~ **Closed in M1:** 565; the 8-bit files are masks without a palette. | Confirm from code which format the art is stored in; compare decoded pixels against oracle screenshots taken in a 16-bit mode. |
| R4 | `WSTEP.AVI` is Indeo 3 — needs FFmpeg (LGPL) or a custom decoder; licence/packaging implications. | Decided (§0): FFmpeg. libavcodec dynamic, built LGPL-only with just the three decoders, is the cheapest. |
| R5 | ~~Window/full-screen and the Win95 menu bar.~~ **Closed in M3:** always full screen, the menu bar is never shown and its commands have no code. | Any window, menu or music switch in the port is a port addition. |
| R6 | ~~Concurrent sound channels and their priorities.~~ **Closed in M3:** music plus one slot for everything else, DirectSound only ([re/sound.md](re/sound.md)). Read from the code, not heard. | Compare event traces of the original (`WINEDEBUG=+dsound`) with the port's in M5. |
| R7 | ~~Where runtime text is drawn with `RASTERFONT`.~~ **Closed in M3:** nowhere, its code is dead. | |
| R12 | ~~Some movements of the original go by drawn frame, not by time.~~ **Decided in M4:** the port draws 60 times a second, and everything that the original does per drawing happens at that rate (blinking, falling, the dissolve, later the train). | The speed on a PC of 1997 stays unknown. Where the map stops scrolling on arrival depends on the rate too, by one pixel at stops 3 and 6. |
| R13 | ~~Defects of the original that depend on the machine.~~ **Decided in M4:** not reproduced. The map cannot freeze, 15 fruits in task 1 (one chance in 32768, reads past a table) become 14, and from the train the way back goes to the last map (M5). Also in M5: "new number" before choosing a mode no longer hangs task 4 ([tasks/Z04.md](tasks/Z04.md)). | Drawing leftovers of the original (train, pressed numbers in task 4, the walker in [task 15](tasks/Z15.md), six dark pixels in [task 20](tasks/Z20.md)) are not reproduced either. Nor is the figure that loses its body when the screen is redrawn while it speaks, seen in [task 9](tasks/Z09.md) (0x43c240): the port draws it whole. |
| R8 | ~~Lookup order between installed `SETUP\` files and the CD.~~ **Closed in M2:** the installed copy wins (0x43cc70, 0x4240b0). | The three differing pairs are read errors in the root copies; the installed ones are sound. |
| R11 | Our disc image has bad sectors. Three animations that the game uses are damaged without a second copy; damage in WAV files would go unnoticed. | Make a new copy of the disc and compare ([formats/sprite.md](formats/sprite.md)). Until then damaged frames are left out; the original crashes on one of these files, in [task 22](tasks/Z21.md). |
| R9 | Wine artefacts with DirectDraw 16-bit and MCIWnd. Known ones and their workarounds: [re/oracle.md](re/oracle.md). Videos cannot be compared under Wine. | Second oracle (Win98 in an emulator) for disputed screens; record Wine-only effects. |
| R10 | Legal: content stays with the rights holders; RE for interoperability is the owner's call. | Never commit assets, shots, extracted data or the Ghidra database (§1, §9). |

### Port additions

| Addition | Off by default |
|---|---|
| F11: window or full screen. The port starts in a window, the original is always full screen | No |
| F10: smooth scaling | Yes |
| Alt+Enter: like F11. Ctrl+M: music on or off, kept in `MP123.CFG`. Both stand in the original's menu that is never shown | Only when pressed |
| Esc skips a video. In the original only a click beside it does | Only when pressed |
| Without `--data`: the image chosen last time, an image next to the program, a disc in a drive, or a file dialog. The original looks for a CD-ROM drive | Only without `--data` |
| `--goto`, `--seed`, `--script`, `--no-save`, `--view` | Yes |

## 7. Next steps

1. Owner: push to a remote, so that CI runs for the first time; try the Windows package on
   Windows; hear whether the song and its picture stay together.
2. Owner: copy the disc again if possible (R11).
