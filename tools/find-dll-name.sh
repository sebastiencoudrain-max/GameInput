#!/bin/sh
# Find the names under which keyb-mapping.dll can be installed for a game.
#   sh find-dll-name.sh "/userdata/roms/windows/My Game.pc"
# Reads the game files only; nothing is executed or changed.
set -u
dir=${1:-.}
[ -d "$dir" ] || { echo "Not a folder / Pas un dossier : $dir" >&2; exit 2; }
names='xinput1_4 xinput1_3 xinput1_2 xinput1_1 xinput9_1_0 version winmm winhttp dinput8'
bits() {   # PE machine type
    at=$(od -An -tu4 -j60 -N4 "$1" 2>/dev/null | tr -d ' ')
    [ -n "$at" ] || return
    case $(od -An -tx1 -j$((at + 4)) -N2 "$1" 2>/dev/null | tr -d ' ') in
        6486) echo x64 ;; 4c01) echo x86 ;; *) echo '?' ;;
    esac
}
has() { LC_ALL=C tr -d '\000' < "$1" | LC_ALL=C grep -a -q -i -F "$2.dll"; }
echo "== Executables / Exécutables"
find "$dir" -type f -iname '*.exe' | while IFS= read -r f; do printf '%-4s %s\n' "$(bits "$f")" "$f"; done
echo "== DLL names used by the game files / Noms de DLL utilisés par les fichiers du jeu"
for n in $names; do
    where=$(find "$dir" -type f \( -iname '*.exe' -o -iname '*.dll' \) ! -iname '*crashhandler*' ! -iname 'unins*' ! -iname '*redist*' | while IFS= read -r f; do
        case $(basename "$f" | tr 'A-Z' 'a-z') in "$n.dll") continue ;; esac
        has "$f" "$n" && basename "$f"
    done | sort -u | head -4 | tr '\n' ' ')
    [ -n "$where" ] && printf '%-12s %s\n' "$n" "$where"
done
echo "== Already present / Déjà présents (do not overwrite / ne pas écraser)"
for n in $names; do find "$dir" -type f -iname "$n.dll"; done
exit 0
