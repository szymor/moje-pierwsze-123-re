#!/usr/bin/env bash
# Run the original MP123.EXE headlessly: Wine inside Xvfb, with xdotool for input.
#
#   tools/oracle/orig.sh setup IMAGE.iso   build the Wine prefix in work/ (repeatable)
#   tools/oracle/orig.sh start             start Xvfb and the game
#   tools/oracle/orig.sh shot FILE.png     save the 640x480 game picture
#   tools/oracle/orig.sh move X Y          move the pointer, in game coordinates
#   tools/oracle/orig.sh click X Y         left click
#   tools/oracle/orig.sh key KEYS...       send keys, xdotool syntax
#   tools/oracle/orig.sh peek ADDRESS:N..  print N 32-bit words of its memory, see peek.c
#   tools/oracle/orig.sh stop              end the game, its Wine server and its Xvfb
#
# Environment: ORIG_DISPLAY (default :78), ORIG_DEPTH (default 24), ORIG_LOW_MEMORY,
# WINEDEBUG.
set -euo pipefail

root=$(cd "$(dirname "$0")/../.." && pwd)
work=$root/work
cd_dir=$work/cd
export WINEPREFIX=$work/wineprefix
export WINEDEBUG=${WINEDEBUG:--all}
export WINEDLLOVERRIDES="mscoree=;mshtml=;winemenubuilder.exe="
export DISPLAY=${ORIG_DISPLAY:-:78}
# Keep the game off the host's speakers: no PulseAudio, and a silent ALSA device.
export PULSE_SERVER=none
export ALSA_CONFIG_PATH=$root/tools/oracle/silent-alsa.conf
depth=${ORIG_DEPTH:-24}
game="$WINEPREFIX/drive_c/Program Files/Optimus Nexus/Zabawy Matematyczne"

start_x() {
    [ -e "/tmp/.X11-unix/X${DISPLAY#:}" ] && return 0
    Xvfb "$DISPLAY" -screen 0 "640x480x$depth" -nolisten tcp >"$work/xvfb.log" 2>&1 &
    echo $! >"$work/xvfb.pid"
    timeout 10 bash -c "until [ -e /tmp/.X11-unix/X${DISPLAY#:} ]; do sleep 0.1; done"
}

stop_all() {
    timeout 20 wineserver -k 2>/dev/null || true
    timeout 20 wineserver -w 2>/dev/null || true
    if [ -f "$work/xvfb.pid" ]; then
        kill "$(cat "$work/xvfb.pid")" 2>/dev/null || true
        # Otherwise the next start may find the dying server's socket.
        timeout 10 bash -c "while [ -e /tmp/.X11-unix/X${DISPLAY#:} ]; do sleep 0.1; done" || true
        rm -f "$work/xvfb.pid"
    fi
}

case "${1:-}" in
setup)
    iso=$(realpath "${2:?IMAGE.iso}")
    mkdir -p "$work"
    [ -f "$cd_dir/SETUP/MP123.EXE" ] || 7z x -y -o"$cd_dir" "$iso" '-x!REDIST' >/dev/null
    printf 'MP123' >"$cd_dir/.windows-label"
    # LOGO.AVI's header promises 79 frames but the file has 71. Wine reports the end as 79, so the
    # game (0x42f5de) waits for it forever. Wine also cannot open the Cinepak PIOSENKA.AVI. In this
    # scratch copy, replace all three videos with a one-frame LOGO.AVI, which skips the intro.
    # Videos cannot be compared with this set-up.
    chmod -R u+w "$cd_dir/WSTEP"
    printf '\1\0\0\0' | dd of="$cd_dir/WSTEP/LOGO.AVI" bs=1 seek=48 conv=notrunc status=none
    cp "$cd_dir/WSTEP/LOGO.AVI" "$cd_dir/WSTEP/WSTEP.AVI"
    cp "$cd_dir/WSTEP/LOGO.AVI" "$cd_dir/WSTEP/PIOSENKA.AVI"
    start_x
    trap stop_all EXIT
    [ -d "$WINEPREFIX/drive_c" ] || timeout 180 wineboot -i >"$work/wineboot.log" 2>&1
    # The game takes the first drive of type CD-ROM and looks for mp123.cd there (0x404170).
    # Use B:, because Wine hands out D: and up to discs mounted on the host.
    ln -sfn "$cd_dir" "$WINEPREFIX/dosdevices/b:"
    timeout 60 wine reg add 'HKLM\Software\Wine\Drives' /v 'b:' /t REG_SZ /d cdrom /f >/dev/null
    # Plain GDI output for DirectDraw, so that the pixels do not depend on an OpenGL driver.
    timeout 60 wine reg add 'HKCU\Software\Wine\Direct3D' /v renderer /t REG_SZ /d gdi /f >/dev/null
    timeout 60 wine reg add 'HKCU\Software\Wine\Drivers' /v Audio /t REG_SZ /d alsa /f >/dev/null
    # What the installer does: copy SETUP to Program Files.
    rm -rf "$game"
    mkdir -p "$game"
    cp -r "$cd_dir/SETUP/." "$game/"
    chmod -R u+w "$game"
    # The game uses full-quality menus with more than 12 MB of RAM, but compares the size as a signed
    # number (0x456d00), so today's 2 GB and more count as too little. Preset the flag it would have
    # set on a PC of the time (0x4758d8, in .data). Set ORIG_LOW_MEMORY=1 to keep the half-width menus.
    if [ -z "${ORIG_LOW_MEMORY:-}" ]; then
        printf '\1' | dd of="$game/MP123.EXE" bs=1 seek=473816 conv=notrunc status=none
    fi
    # The game times ten page flips (0x457440). Under Xvfb they can fit in one millisecond; the rate is
    # then infinite, the animation step 0, and the map waits forever. Time 100 flips instead.
    for at in $((0x56912)) $((0x56b32)); do
        printf '\x64' | dd of="$game/MP123.EXE" bs=1 seek=$at conv=notrunc status=none
    done
    i686-w64-mingw32-gcc -O1 -o "$work/peek.exe" "$root/tools/oracle/peek.c" ||
        echo "no 32-bit MinGW: 'peek' will not work"
    echo "prefix ready: $WINEPREFIX"
    ;;
start)
    start_x
    cd "$game"
    nohup wine MP123.EXE >"$work/wine.log" 2>&1 &
    echo "started on $DISPLAY"
    ;;
shot)  timeout 20 import -window root "${2:?FILE.png}" ;;
move)  xdotool mousemove "${2:?X}" "${3:?Y}" ;;
click) xdotool mousemove "${2:?X}" "${3:?Y}" sleep 0.1 click 1 ;;
key)   shift; xdotool key "$@" ;;
peek)  shift; timeout 20 wine "$work/peek.exe" "$@" 2>/dev/null | tr -d "\r" ;;
stop)  stop_all ;;
*)     sed -n '2,16p' "$0"; exit 2 ;;
esac
