#!/usr/bin/env bash
# PROPOSITION 0.2.0 — vérification portable de la proposition, sans toucher
# l'arbre de travail : crée une copie temporaire de HEAD, y applique la
# proposition 0.1.1 puis 0.2.0, et compile les suites portables (existantes +
# nouvelles) sous UBSan, ASan+UBSan et TSan. Usage, depuis la racine du dépôt :
#   bash reviews/proposals/unified-0.2.0/run-tests.sh
# Ne compile PAS gameinput_unified.cpp (MSVC + SDK GameInput v1 requis).
set -euo pipefail
root=$(git rev-parse --show-toplevel)
p1="$root/reviews/proposals/unified-0.1.1"
p2="$root/reviews/proposals/unified-0.2.0"
work=$(mktemp -d)
trap 'cd "$root"; git -C "$root" worktree remove --force "$work/tree" >/dev/null 2>&1 || true; rm -rf "$work"' EXIT
git -C "$root" worktree add -q --detach "$work/tree" HEAD
cd "$work/tree"
git apply "$p1/gameinput_unified.cpp.patch" "$p1/trace.hpp.patch"
git apply "$p2/gameinput_unified.cpp.patch" "$p2/correlation.hpp.patch"
cp "$p1/published_state.hpp" "$p1/trace_core.hpp" "$p2/api_gaps.hpp" unified/
cp "$p1"/tests/*.cpp "$p2"/tests/*.cpp tests/unified/
flags=(-std=c++17 -DNDEBUG -O1 -g -Wall -Wextra -Werror -pedantic -pthread -Iunified -I"$p2" -fno-sanitize-recover=all)
existing="xinput_backend selection hybrid_backend correlation callback_registry observation xinput_diagnostics held_rumble adjacent_history"
proposed="published_state trace_core owner_loop api_gaps compat_report correlation_rejections"
export ASAN_OPTIONS=halt_on_error=1:detect_leaks=1 UBSAN_OPTIONS=halt_on_error=1
for sanitizer in undefined address,undefined; do
  for t in $existing $proposed; do
    g++ "${flags[@]}" -fsanitize="$sanitizer" "tests/unified/${t}_tests.cpp" -o "$work/$t" && "$work/$t" >/dev/null
    echo "OK $t ($sanitizer)"
  done
done
for t in callback_registry $proposed; do
  g++ "${flags[@]}" -fsanitize=thread "tests/unified/${t}_tests.cpp" -o "$work/$t-tsan" && "$work/$t-tsan" >/dev/null
  echo "OK $t (thread)"
done
python3 -I "$p2/tests/test_api_coverage.py" -q
echo "Toutes les suites portables de la proposition passent."
