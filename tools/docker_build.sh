#!/bin/bash
# Build nfh.aarch64 + libs.aarch64/ for PortMaster handhelds (R36S on dArkOS/ArkOS/etc.).
#
# Runs inside an arm64 Ubuntu 20.04 container (glibc 2.31, so the binary also runs on
# older ArkOS firmware). On an x86 PC you need Docker plus arm64 emulation once:
#     docker run --privileged --rm tonistiigi/binfmt --install arm64
#
# Output (in the project root):  nfh.aarch64   libs.aarch64/
#
# Why SDL2_image / SDL2_mixer are built from source: Ubuntu's SDL2_mixer is linked to
# fluidsynth, modplug, ... which a handheld may not have. A minimal build (PNG; OGG through
# the built-in stb_vorbis) has no such dependencies. libSDL2 itself is NOT bundled: the
# device's own SDL2 (with its KMSDRM/GLES driver) must be used.
set -euo pipefail
cd "$(dirname "$0")/.."

IMAGE="${IMAGE:-arm64v8/ubuntu:20.04}"
MIXER_VER="${MIXER_VER:-2.6.3}"
IMG_VER="${IMG_VER:-2.6.3}"

docker run --rm --platform linux/arm64 -v "$PWD":/src -w /src \
  -e MIXER_VER="$MIXER_VER" -e IMG_VER="$IMG_VER" \
  -e HOST_UID="$(id -u)" -e HOST_GID="$(id -g)" "$IMAGE" bash -euo pipefail -c '
export DEBIAN_FRONTEND=noninteractive
apt-get update
apt-get install -y --no-install-recommends build-essential pkg-config ca-certificates wget \
    libsdl2-dev libfreetype6-dev libpng-dev zlib1g-dev binutils

PREFIX=/opt/sdlextra
mkdir -p /tmp/b && cd /tmp/b

wget -q https://github.com/libsdl-org/SDL_mixer/releases/download/release-${MIXER_VER}/SDL2_mixer-${MIXER_VER}.tar.gz
tar xf SDL2_mixer-${MIXER_VER}.tar.gz && cd SDL2_mixer-${MIXER_VER}
./configure --prefix=$PREFIX \
    --disable-music-cmd --disable-music-midi --disable-music-mod --disable-music-flac \
    --disable-music-mp3 --disable-music-opus --disable-music-gme \
    --enable-music-wave --enable-music-ogg --enable-music-ogg-stb --disable-music-ogg-vorbis
make -j"$(nproc)" && make install
cd /tmp/b

wget -q https://github.com/libsdl-org/SDL_image/releases/download/release-${IMG_VER}/SDL2_image-${IMG_VER}.tar.gz
tar xf SDL2_image-${IMG_VER}.tar.gz && cd SDL2_image-${IMG_VER}
./configure --prefix=$PREFIX --disable-jpg --disable-tif --disable-webp --disable-avif \
    --disable-jxl --disable-png-shared
make -j"$(nproc)" && make install

cd /src
export PKG_CONFIG_PATH=$PREFIX/lib/pkgconfig
export LD_LIBRARY_PATH=$PREFIX/lib
make clean
make -j"$(nproc)" SDL_CFLAGS="$(sdl2-config --cflags) -I$PREFIX/include" \
     SDL_LIBS="$(sdl2-config --libs) -L$PREFIX/lib -lSDL2_image -lSDL2_mixer"
aarch64_strip=$(command -v strip); $aarch64_strip nfh.aarch64

rm -rf libs.aarch64 && mkdir libs.aarch64
tools/collect_libs.sh nfh.aarch64 libs.aarch64

# --- sanity checks on what we are about to ship ---
echo "--- DT_NEEDED of libSDL2_mixer (must be just SDL2/libc/libm/...) ---"
readelf -d libs.aarch64/libSDL2_mixer-2.0.so.0 | grep NEEDED
if readelf -d libs.aarch64/libSDL2_mixer-2.0.so.0 | grep -Eq "fluidsynth|modplug|mikmod|FLAC|mpg123|vorbis|opus"; then
    echo "ERROR: SDL2_mixer picked up optional codec libraries; check the configure flags above" >&2; exit 1
fi
if ! strings libs.aarch64/libSDL2_mixer-2.0.so.0 | grep -qi stb_vorbis; then
    echo "ERROR: this SDL2_mixer has no built-in OGG decoder (stb_vorbis); .ogg music would fail" >&2; exit 1
fi
chown -R "$HOST_UID:$HOST_GID" nfh.aarch64 libs.aarch64 build 2>/dev/null || true
'
echo
echo "Built: nfh.aarch64 and libs.aarch64/  - now run tools/package_port.sh"
