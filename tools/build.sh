#!/bin/sh
# Build keyb-mapping.dll for x64 and x86 with MinGW-w64, and the release tree.
#   tools/build.sh [output directory, default: dist]
set -eu
root=$(cd "$(dirname "$0")/.." && pwd)
out=${1:-$root/dist}
version=$(tr -d ' \r\n' < "$root/VERSION")
python3 -I "$root/tools/generate_exports.py"
for pair in x86_64:x64 i686:x86; do
    cc=${pair%%:*}; dir=$out/${pair##*:}
    mkdir -p "$dir"
    "$cc-w64-mingw32-g++" -std=c++17 -O2 -Wall -Wextra -Werror -Wno-cast-function-type \
        -DKEYB_VERSION="\"$version\"" -shared -static -s \
        "$root/src/proxy.cpp" "$root/src/keyb-mapping.def" -o "$dir/keyb-mapping.dll" -luser32
    echo "$dir/keyb-mapping.dll"
done
cp "$root/LICENSE" "$root/README.md" "$root/CHANGELOG.md" "$root/tools/find-dll-name.sh" "$out/"
cp -R "$root/docs" "$root/examples" "$out/"
