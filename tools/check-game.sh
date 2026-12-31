#!/bin/sh
# Tell which version.dll a game needs (x64 or x86) and whether it can load it.
#   sh check-game.sh "/userdata/roms/windows/My Game.pc"
# Reads the game files only; nothing is executed or changed.
set -u
dir=${1:-.}
[ -d "$dir" ] || { echo "Not a folder / Pas un dossier : $dir" >&2; exit 2; }
bits() {   # PE machine type
    at=$(od -An -tu4 -j60 -N4 "$1" 2>/dev/null | tr -d ' ')
    [ -n "$at" ] || return
    case $(od -An -tx1 -j$((at + 4)) -N2 "$1" 2>/dev/null | tr -d ' ') in
        6486) echo x64 ;; 4c01) echo x86 ;; *) echo '?' ;;
    esac
}
echo "== Executables / Exécutables"
find "$dir" -type f -iname '*.exe' | while IFS= read -r f; do printf '%-4s %s\n' "$(bits "$f")" "$f"; done
echo "== Files using version.dll / Fichiers qui utilisent version.dll"
found=$(find "$dir" -type f \( -iname '*.exe' -o -iname '*.dll' \) ! -iname 'version.dll' ! -iname '*crashhandler*' ! -iname 'unins*' ! -iname '*redist*' | while IFS= read -r f; do
    LC_ALL=C tr -d '\000' < "$f" | LC_ALL=C grep -a -q -i -F 'version.dll' && printf '%-4s %s\n' "$(bits "$f")" "$f"
done)
if [ -n "$found" ]; then echo "$found"; else echo "none found: the game may not load it / aucun trouvé : le jeu ne la charge peut-être pas"; fi
present=$(find "$dir" -type f -iname 'version.dll')
if [ -n "$present" ]; then
    echo "== version.dll already present: keep a copy, do not overwrite another mod"
    echo "== version.dll déjà présente : gardez une copie, n'écrasez pas un autre mod"
    echo "$present"
fi
exit 0
