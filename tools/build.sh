#!/bin/sh
# Build version.dll for x64 and x86 with MinGW-w64, and the release tree.
#   tools/build.sh [output directory, default: dist]
set -eu
root=$(cd "$(dirname "$0")/.." && pwd)
out=${1:-$root/dist}
version=$(tr -d ' \r\n' < "$root/VERSION")
python3 -I "$root/tools/generate_exports.py"
for pair in x86_64:x64 i686:x86; do
    cc=${pair%%:*}; dir=$out/${pair##*:}
    mkdir -p "$dir"
    # 32-bit: SSE2 as on x64, with the stack realigned for the calls coming from Windows
    fast=-fno-math-errno; [ "$cc" = x86_64 ] || fast="$fast -msse2 -mfpmath=sse -mstackrealign"
    "$cc-w64-mingw32-g++" -std=c++17 -O2 $fast -Wall -Wextra -Werror -Wno-cast-function-type \
        -DNOMINMAX -DKEYB_VERSION="\"$version\"" -shared -static -s \
        "$root/src/proxy.cpp" "$root/src/version.def" -o "$dir/version.dll" -luser32 -lgdi32
    echo "$dir/version.dll"
done
cp "$root/LICENSE" "$root/README.md" "$root/CHANGELOG.md" "$root/tools/check-game.sh" "$out/"
cp -R "$root/docs" "$root/examples" "$out/"
