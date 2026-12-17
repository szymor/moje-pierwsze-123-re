#!/usr/bin/env python3
"""Check a package: exactly the expected files, nothing from the disc, no library missing.

Usage: python3 -I tools/check_package.py linux|windows PACKAGE
Files of the disc are recognised by size and SHA-256 in docs/manifest.tsv.
"""
import hashlib
import pathlib
import re
import subprocess
import sys
import tarfile
import tempfile
import zipfile

ROOT = pathlib.Path(__file__).resolve().parents[1]
BOTH = [r'README\.txt', r'LICENSE\.txt', r'licenses/(NOTICES\.txt|SDL-LICENSE\.txt|ffmpeg\.txt|COPYING\.LGPLv2\.1)']
EXPECTED = {
    'linux': BOTH + ['mp123', r'mp123\.(desktop|svg)', r'lib/lib(avcodec|avutil)\.so\.\d+', r'lib/libSDL3\.so\.0'],
    'windows': BOTH + [r'mp123\.exe', r'(avcodec|avutil)-\d+\.dll', r'SDL3\.dll'],
}
OPTIONAL = ('lib/libSDL3.so.0', 'SDL3.dll')  # absent when SDL is linked statically
# What every system has. A package may not ask for anything else that is not in it.
SYSTEM = {
    'linux': r'(libc|libm|libdl|libpthread|librt)\.so\.\d|ld-linux-x86-64\.so\.2',
    'windows': r'(api-ms-win-crt-[\w-]+|kernel32|user32|gdi32|winmm|imm32|ole32|oleaut32|version|advapi32|setupapi'
               r'|shell32|bcrypt|msvcrt|ucrtbase|comdlg32|uuid|hid|cfgmgr32|rpcrt4)\.dll',
}


def read(path):
    if path.endswith('.zip'):
        with zipfile.ZipFile(path) as z:
            return {n: z.read(n) for n in z.namelist() if not n.endswith('/')}
    with tarfile.open(path) as t:
        return {m.name: t.extractfile(m).read() for m in t.getmembers() if not m.isdir()}


def imports(system, data):
    with tempfile.NamedTemporaryFile() as f:
        f.write(data)
        f.flush()
        tool, pattern = (['readelf', '-d'], r'NEEDED.*\[(.+)\]') if system == 'linux' else (['objdump', '-p'], r'DLL Name: (\S+)')
        return re.findall(pattern, subprocess.run([*tool, f.name], capture_output=True, text=True, check=True).stdout)


def main():
    system, path = sys.argv[1:]
    files = {n.split('/', 1)[1]: d for n, d in read(path).items()}
    wrong = [f'{n}: not expected' for n in files if not any(re.fullmatch(p, n) for p in EXPECTED[system])]
    for p in EXPECTED[system]:
        if not any(re.fullmatch(p, n) for n in files) and not any(re.fullmatch(p, n) for n in OPTIONAL):
            wrong.append(f'missing: {p}')
    disc = set(re.findall(r'\b[0-9a-f]{64}\b', (ROOT / 'docs/manifest.tsv').read_text()))
    if len(disc) < 1000:
        sys.exit('docs/manifest.tsv has no checksums')
    here = {n.rsplit('/', 1)[-1].lower() for n in files}
    glibc = (0,)
    for n, d in files.items():
        if hashlib.sha256(d).hexdigest() in disc:
            wrong.append(f'{n}: a file of the disc')
        if re.search(rb'/home/|/Users/|C:\\Users', d):
            wrong.append(f'{n}: has a path of the computer it was built on')
        if d[:4] == b'\x7fELF' or d[:2] == b'MZ':
            wrong += [f'{n}: needs {i}' for i in imports(system, d)
                      if i.lower() not in here and not re.fullmatch(SYSTEM[system], i, re.I)]
            glibc = max([glibc] + [tuple(map(int, v.split(b'.'))) for v in re.findall(rb'GLIBC_(\d+\.\d+)', d)])
    for w in wrong:
        print(w)
    print(f'{path}: {len(files)} files, {sum(map(len, files.values())) // 1024} KB unpacked' +
          (f', glibc {".".join(map(str, glibc))}' if system == 'linux' else '') + (': NOT GOOD' if wrong else ': good'))
    return bool(wrong)


if __name__ == '__main__':
    sys.exit(main())
