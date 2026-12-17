#!/usr/bin/env bash
# Build the small FFmpeg that the Windows build uses for the intro videos: three decoders, as DLLs, so that
# anyone can replace them (LGPL 2.1, section 6). Needs mingw-w64, make, curl, tar, xz.
#
#   tools/build-ffmpeg-windows.sh
#
# The result goes to third_party/ffmpeg-windows, where cmake/mingw-w64.cmake looks. The source is downloaded
# once, about 11 MB. LGPL only: never add --enable-gpl, --enable-version3 or --enable-nonfree.
# After the script of the owner's abc-sdl project.
set -euo pipefail

version=7.1.5
sum=de668509caf9e35e3cd162473441fdb29538c6d96ed080292b3cf9e6fc5d558f
root=$(cd "$(dirname "$0")/.." && pwd)
source=$root/third_party/ffmpeg-source
prefix=$root/third_party/ffmpeg-windows
archive=$source/ffmpeg-$version.tar.xz

mkdir -p "$source"
[ -f "$archive" ] || curl -L --fail --retry 3 -o "$archive" "https://ffmpeg.org/releases/ffmpeg-$version.tar.xz"
echo "$sum  $archive" | sha256sum -c - >/dev/null
rm -rf "$source/ffmpeg-$version" "$prefix"
tar -xf "$archive" -C "$source"
cd "$source/ffmpeg-$version"

# The C code is fast enough for these videos, and without the assembly there is no need for nasm.
options=(--target-os=mingw32 --arch=x86_64 --enable-cross-compile --cross-prefix=x86_64-w64-mingw32-
    --enable-shared --disable-static --disable-x86asm --disable-everything --disable-autodetect --disable-programs
    --disable-doc --disable-network --disable-avdevice --disable-avformat --disable-avfilter --disable-postproc
    --disable-swresample --disable-swscale --enable-decoder=cinepak,msvideo1,indeo3 --extra-ldflags=-static-libgcc
    "--extra-libs=-Wl,-Bstatic -lwinpthread -Wl,-Bdynamic")
./configure --prefix="$prefix" "${options[@]}" >../build.log
{ make -j"$(nproc)" && make install; } >>../build.log 2>&1 || { tail -n 40 ../build.log; exit 1; }

# For the package's notices.
mkdir -p "$prefix/share"
cp COPYING.LGPLv2.1 "$prefix/share/"
printf 'FFmpeg %s, https://ffmpeg.org/releases/ffmpeg-%s.tar.xz\nconfigure %s\n' "$version" "$version" "${options[*]}" \
    >"$prefix/share/ffmpeg.txt"
grep '^License' ../build.log
