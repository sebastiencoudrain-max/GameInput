#!/bin/sh
# Integration tests under Wine, x64 and x86, with a scripted pad.
#   tests/wine/run.sh <build tree made by tools/build.sh>
# Needs MinGW-w64 (x86_64 and i686), wine with 32-bit support, xvfb.
# Everything is written in a new temporary folder. No real pad or game is used.
set -eu
here=$(cd "$(dirname "$0")" && pwd)
dist=$(cd "$1" && pwd)
work=$(mktemp -d); echo "work folder: $work"
export HOME="$work" WINEPREFIX="$work/prefix" WINEDEBUG=-all
unset DISPLAY MALLOC_TRIM_THRESHOLD_ MALLOC_MMAP_THRESHOLD_ || true
fake='xinput1_3,xinput1_4,xinput9_1_0'
for arch in x64 x86; do
    [ $arch = x64 ] && cc=x86_64-w64-mingw32-gcc def=fake64.def || { cc=i686-w64-mingw32-gcc; def=fake32.def; }
    mkdir -p "$work/$arch"
    $cc -O1 -shared -static "$here/fake.c" "$here/$def" -o "$work/$arch/fake.dll"
    $cc -w -O1 -static "$here/game.c" -o "$work/$arch/dynamic.exe" -luser32 -lgdi32 -lversion
    $cc -w -O1 -static -DT_LATE "$here/game.c" -o "$work/$arch/late.exe" -luser32 -lgdi32
    for lib in xinput1_3 xinput1_4 xinput9_1_0; do $cc -w -O1 -static -DT_STATIC "$here/game.c" -o "$work/$arch/$lib.exe" -luser32 -lgdi32 -lversion -l$lib; done
done
timeout 300 xvfb-run -a wine wineboot -i >/dev/null 2>&1 || true
[ -d "$WINEPREFIX/drive_c/windows/syswow64" ] || { echo "no 32-bit Wine support"; exit 1; }
for x in xinput1_3 xinput1_4 xinput9_1_0; do     # the "system" pad of the tests
    cp -f "$work/x64/fake.dll" "$WINEPREFIX/drive_c/windows/system32/$x.dll"
    cp -f "$work/x86/fake.dll" "$WINEPREFIX/drive_c/windows/syswow64/$x.dll"
done
failed=0; total=0
# play <label> <program> <name of the copy> <overrides> <files...>: sets $seen and $log
play() {
    label=$arch-$1; exe=$2; as=$3; over=$4; shift 4
    dir="$work/run/$label"; mkdir -p "$dir"; cp "$work/$arch/$exe.exe" "$dir/$as.exe"; cp "$dist/$arch/version.dll" "$dir/"
    for f in "$@"; do cp "$here/$f" "$dir/"; done
    seen=$(cd "$dir" && WINEDLLOVERRIDES="$over" timeout 60 xvfb-run -a wine "$as.exe" 2>/dev/null | tr -d '\r') || true
    log=$(cat "$dir"/keyb-mapping-*.log 2>/dev/null | tr -d '\r') || true
    bad=
}
want() { case "$seen$log" in *"$1"*) ;; *) bad="$bad missing:$1" ;; esac; }
never() { case "$seen$log" in *"$1"*) bad="$bad unexpected:$1" ;; esac; }
verdict() {
    total=$((total + 1)); want 'relay=1/1'
    if [ -z "$bad" ]; then echo "PASS $label"; else echo "FAIL $label:$bad"; echo "  $seen"; echo "$log" | sed 's/^/  /'; failed=$((failed + 1)); fi
}
both="version,$fake=n,b"
for arch in x64 x86; do
    for exe in dynamic xinput1_3 xinput1_4 xinput9_1_0; do
        play "$exe-remapped" $exe game "$both" mix.vdf
        want 'game_pad=virtual'; want '[key 47]'; want '[click]'; want 'b=2000'; never 'b=1000'; never 'b=4000'; want 'lt=128'; want 'lx=-20000'; verdict
        play "$exe-hidden" $exe game "$both" keys.vdf
        want 'game_pad=hidden'; want '[key 47]'; want '[click]'; never '{pad on}'; verdict
    done
    play shown dynamic game "$both" keys.vdf keyb-mapping.ini
    want 'game_pad=real'; want '[key 47]'; want 'b=1000'; verdict
    play native dynamic game "$both" native.vdf native-actions.ini
    want '[key 47]'; never '[click]'; want 'native-actions.template.ini written'
    grep -q '^fire =' "$dir/native-actions.template.ini" && ! grep -q jump "$dir/native-actions.template.ini" || bad="$bad template"
    verdict
    play menu dynamic game "$both" menu.vdf menu-labels.ini   # layer held by LB, menu on the right stick
    want '{menus 1}'; want '[key 32]'; want '{menus 0}'; want 'names=4 refused=0'; never 'menu-labels.template.ini'; never 'menu_failures=1'; verdict
    play menu-names dynamic game "$both" menu.vdf native.vdf menu-game/native-actions.ini   # names without any label file
    want '{menus 1}'; want 'menu names: given=0 profile=1 game_actions=3 other_profiles=0 keys_only=0'; never 'menu-labels.template.ini'; verdict
    play menu-off dynamic game "$both" menu.vdf no-menu/keyb-mapping.ini
    never '{menus'; want '[key 32]'; never 'menu names'; verdict
    play menu-still dynamic game "$both" menu.vdf still-menu/keyb-mapping.ini
    want '{menus 1}'; want '[key 32]'; want '{menus 0}'; want 'MenuColor refused'; verdict
    play no-profile dynamic game "$both"
    want 'idle'; never '{menus'; want 'b=1000'; never '[key'; never '[click]'; verdict
    play late late game "$both" keys.vdf                  # documented limit: this game keeps the real pad
    want '[key 47]'; want '[click]'; want 'b=1000'; verdict
    play crash-handler dynamic UnityCrashHandler "$both" keys.vdf
    never 'keyB-mapping'; never '[key'; want 'b=1000'; verdict
    play wine-xinput dynamic game "version=n,b" keys.vdf  # Wine's own XInput, no pad
    want 'game_pad=hidden'; never 'xinput_hooks=0'; verdict
    play no-override dynamic game "$fake=n,b" keys.vdf    # Wine then uses its own version.dll
    never 'keyB-mapping'; want 'b=1000'; verdict
done
wineserver -k 2>/dev/null || true
echo "scenarios: $total, failures: $failed"
[ "$failed" -eq 0 ]
