#!/bin/bash
# Build the PortMaster package of Gridrunner++ Enhanced on SDL2.
#
#   ports/portmaster/build.sh
#
# Run it on the target architecture (an aarch64 Linux machine, chroot or
# container) with a C++17 compiler, CMake 3.22+, zip and SDL2 (2.24+)
# development files. Build on an old distribution so the binary runs on old
# firmware: the glibc version of the build machine is the minimum on device.
# For example, from the repository root:
#
#   docker run --rm -it --platform linux/arm64 -v "$PWD":/src -w /src debian:bullseye bash
#   apt update && apt install -y build-essential python3-pip libsdl2-dev zip
#   pip3 install cmake && ports/portmaster/build.sh
#
# Extra CMake arguments can be passed in CMAKE_ARGS (e.g. SDL2_INCLUDE_DIR and
# SDL2_LIBRARY when SDL2 has no CMake or pkg-config files).
#
# Output: dist/portmaster/gridrunnerpp.zip, laid out as a PortMaster port.
set -euo pipefail

HERE=$(cd "$(dirname "$0")" && pwd)
ROOT=$(cd "$HERE/../.." && pwd)
ARCH=$(uname -m)
BUILD=${BUILD_DIR:-$ROOT/build/portmaster-$ARCH}
OUT=${OUT_DIR:-$ROOT/dist/portmaster}
PORT=gridrunnerpp
TITLE="Gridrunner++ Enhanced"
VERSION=$(sed -n 's/^project(GridrunnerPlusPlusEnhanced VERSION \([0-9.]*\).*/\1/p' "$ROOT/CMakeLists.txt")

cmake -S "$ROOT" -B "$BUILD" \
  -DCMAKE_BUILD_TYPE=Release \
  -DGRPP_SDL2=ON \
  -DGRPP_HANDHELD=ON \
  -DBUILD_TESTING=OFF \
  -DCMAKE_EXE_LINKER_FLAGS="-static-libstdc++ -static-libgcc" \
  ${CMAKE_ARGS:-}
cmake --build "$BUILD" --target grpp_app -j"$(nproc)"

stage="$OUT/stage"
rm -rf "$stage"
mkdir -p "$stage/$PORT/licenses"
install -m 755 "$BUILD/grpp_enhanced" "$stage/$PORT/grpp_enhanced.$ARCH"
strip "$stage/$PORT/grpp_enhanced.$ARCH" || true
cp -r "$ROOT/assets" "$stage/$PORT/assets"
cp "$HERE/README.md" "$stage/$PORT/"
cp "$ROOT/LICENSE.txt" "$ROOT/THIRD-PARTY-NOTICES.txt" "$stage/$PORT/licenses/"
cp -r "$ROOT/LICENSES/." "$stage/$PORT/licenses/"
install -m 755 "$HERE/launcher.sh" "$stage/$TITLE.sh"

cat > "$stage/$PORT/port.json" <<EOF
{
    "version": 3,
    "name": "$PORT.zip",
    "items": [
        "$TITLE.sh",
        "$PORT"
    ],
    "items_opt": [],
    "attr": {
        "title": "$TITLE",
        "porter": [],
        "desc": "Native C++ rebuild of Llamasoft's 2002 PC game Gridrunner++, with the Arse on Fire edition, endurance mode, replays and an optional vector-beam renderer. Version $VERSION. Original game and assets copyright Llamasoft.",
        "inst": "Ready to run. No extra files needed. Requires an OpenGL ES 3.0 GPU.",
        "genres": ["arcade", "action"],
        "image": {},
        "rtr": true,
        "exp": false,
        "runtime": null,
        "reqs": [],
        "arch": ["$ARCH"]
    }
}
EOF

mkdir -p "$OUT"
rm -f "$OUT/$PORT.zip"
(cd "$stage" && zip -qr "$OUT/$PORT.zip" .)
rm -rf "$stage"
echo "Wrote $OUT/$PORT.zip"
