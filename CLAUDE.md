# mp123: working notes for AI agents

A C17/SDL3 reimplementation of the 1997 Win32 CD-ROM *Moje pierwsze 1 2 3* (Optimus Nexus).

Read first:
- `docs/PORTING_GUIDELINES.md`: rules for the whole project. Its "Rules that are not optional" always apply.
- `docs/PORTING_PLAN.md`: owner decisions, milestones and status, risks.
- `docs/INVENTORY.md` and `docs/manifest.tsv`: what is on the disc.

Hard rules:
- Never commit or package anything from the disc or derived from it: assets, screenshots, extracted resources,
  Ghidra databases, decompiled code. `extracted/`, `ghidra/`, `shots/`, `out/` and `work/` are ignored for this.
- Write rules down from the disassembly, then write fresh code. Never translate decompiled code.
- Label claims about the original with their evidence, using the plan's labels; cite function addresses.
- Every change from the original is a switchable port addition, recorded in the plan.
- Files from the disc are untrusted input: run Python that reads them with `-I`, bounds-check in C.

Commands:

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
