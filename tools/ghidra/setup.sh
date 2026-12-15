#!/bin/sh
# Create the Ghidra project for MP123.EXE from the disc image and export it as text.
# Usage: tools/ghidra/setup.sh IMAGE.iso
# Output: ghidra/mp123.gpr and ghidra/export/ (both ignored by git).
# Refuses to touch an existing project, because that may hold manual annotations.
set -eu
[ $# -eq 1 ] || { echo "usage: $0 IMAGE.iso" >&2; exit 2; }
iso=$(realpath "$1")
root=$(cd "$(dirname "$0")/../.." && pwd)
headless=${GHIDRA_HEADLESS:-/opt/ghidra/support/analyzeHeadless}
expected=8c8c1fa7
if [ -e "$root/ghidra/mp123.gpr" ]; then
    echo "ghidra/mp123.gpr already exists; move it away to rebuild" >&2
    exit 1
fi
mkdir -p "$root/ghidra/export" "$root/extracted"
7z x -y -o"$root/extracted" "$iso" SETUP/MP123.EXE >/dev/null
exe=$root/extracted/SETUP/MP123.EXE
case $(sha256sum "$exe") in
    "$expected"*) ;;
    *) echo "warning: MP123.EXE is not the version the notes describe" >&2 ;;
esac
timeout 3600 "$headless" "$root/ghidra" mp123 -import "$exe" \
    -scriptPath "$root/tools/ghidra" -postScript JumpTableFunctions.java -postScript ExportText.java "$root/ghidra/export"
