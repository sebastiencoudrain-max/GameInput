#!/bin/sh
# Integration tests under Wine: every DLL name, x64 and x86, with a scripted pad.
#   tests/wine/run.sh <build tree made by tools/build.sh>
# Needs MinGW-w64 (x86_64 and i686), wine with 32-bit support, xvfb.
# Everything is written in a new temporary folder. No real pad or game is used.
set -eu
here=$(cd "$(dirname "$0")" && pwd)
dist=$(cd "$1" && pwd)
work=$(mktemp -d); echo "work folder: $work"
export HOME="$work" WINEPREFIX="$work/prefix" WINEDEBUG=-all
unset DISPLAY MALLOC_TRIM_THRESHOLD_ MALLOC_MMAP_THRESHOLD_ || true
all='xinput1_3,xinput1_4,xinput9_1_0'
for arch in x64 x86; do
    [ $arch = x64 ] && cc=x86_64-w64-mingw32-gcc def=fake64.def || { cc=i686-w64-mingw32-gcc; def=fake32.def; }
    mkdir -p "$work/$arch"
    $cc -O1 -shared -static "$here/fake.c" "$here/$def" -o "$work/$arch/fake.dll"
    for lib in version winmm winhttp dinput8; do $cc -w -O1 -static -DT_$lib "$here/game.c" -o "$work/$arch/$lib.exe" -luser32 -l$lib -ldxguid; done
    for lib in xinput1_3 xinput1_4 xinput9_1_0; do $cc -w -O1 -static -DT_xinput "$here/game.c" -o "$work/$arch/$lib.exe" -luser32 -l$lib; done
done
timeout 300 xvfb-run -a wine wineboot -i >/dev/null 2>&1 || true
[ -d "$WINEPREFIX/drive_c/windows/syswow64" ] || { echo "no 32-bit Wine support"; exit 1; }
for x in xinput1_3 xinput1_4 xinput9_1_0; do     # the "system" pad of the tests
    cp -f "$work/x64/fake.dll" "$WINEPREFIX/drive_c/windows/system32/$x.dll"
    cp -f "$work/x86/fake.dll" "$WINEPREFIX/drive_c/windows/syswow64/$x.dll"
done
failed=0
# play <label> <arch> <program> "<names>" <files...>: sets $seen and $log
play() {
    label=$1; arch=$2; exe=$3; names=$4; shift 4
    dir="$work/run/$label"; mkdir -p "$dir"; cp "$work/$arch/$exe.exe" "$dir/game.exe"
    list=$all
    for n in $names; do cp "$dist/$arch/keyb-mapping.dll" "$dir/$n.dll"; list="$n,$list"; done
    for f in "$@"; do cp "$here/$f" "$dir/"; done
    seen=$(cd "$dir" && WINEDLLOVERRIDES="$list=n,b" timeout 60 xvfb-run -a wine game.exe 2>/dev/null | tr -d '\r') || true
    log=$(cat "$dir"/keyb-mapping-*.log 2>/dev/null | tr -d '\r') || true
}
want() { case "$seen$log" in *"$1"*) ;; *) bad="$bad missing:$1" ;; esac; }
never() { case "$seen" in *"$1"*) bad="$bad unexpected:$1" ;; esac; }
verdict() {
    if [ -z "$bad" ]; then echo "PASS $label"; else echo "FAIL $label:$bad"; echo "  $seen"; echo "$log" | sed 's/^/  /'; failed=$((failed + 1)); fi
}
for arch in x64 x86; do
    for lib in version winmm winhttp dinput8 xinput1_3 xinput1_4 xinput9_1_0; do
        play "$arch-$lib" $arch $lib "$lib" mix.vdf; bad=
        want 'relay=1/1'; want '[key 47]'; want '[click]'
        case $lib in
            xinput*) want 'game_pad=virtual'; want 'b=2000'; never 'b=1000'; never 'b=4000'; want 'lt=128'; want 'lx=-20000' ;;
            *) want 'game_pad=real'; want 'b=1000' ;;
        esac
        verdict
    done
    play "$arch-two-copies" $arch version "version xinput1_4" mix.vdf; bad=
    want 'relay=1/1'; want 'game_pad=virtual'; want 'b=2000'; never 'b=1000'; verdict
    play "$arch-keys-only" $arch xinput1_4 "xinput1_4" keys.vdf; bad=
    want 'game_pad=hidden'; want '[key 47]'; want '[click]'; never '{pad on}'; verdict
    play "$arch-native" $arch version "version" native.vdf native-actions.ini; bad=
    want '[key 47]'; never '[click]'; want 'native-actions.template.ini written'
    grep -q '^fire =' "$dir/native-actions.template.ini" && ! grep -q jump "$dir/native-actions.template.ini" || bad="$bad template"
    verdict
    play "$arch-no-profile" $arch xinput1_4 "xinput1_4"; bad=
    want 'keyB-mapping'; want 'idle'; want 'b=1000'; never '[key'; never '[click]'; verdict
done
wineserver -k 2>/dev/null || true
echo "failures: $failed"
[ "$failed" -eq 0 ]
