#!/bin/bash
# collect_libs.sh <binary> <outdir>
# Copy the shared libraries a binary needs into <outdir>, except those that must come from the
# device itself (libc, GPU/display stack, libSDL2, audio servers).
set -euo pipefail
BIN="$1"; OUT="$2"
mkdir -p "$OUT"
DENY='^(linux-vdso|ld-linux|libc\.|libm\.|libdl\.|libpthread|librt\.|libresolv|libutil|libgcc_s|libstdc\+\+|libSDL2-2\.0|libGL|libEGL|libGLES|libOpenGL|libgbm|libdrm|libmali|libwayland|libX|libxcb|libasound|libpulse|libudev|libsndio|libjack|libpipewire|libdbus|libsystemd)'
ldd "$BIN" | awk '/=>/ && $3 ~ /^\// {print $3}' | while read -r lib; do
    base=$(basename "$lib")
    if echo "$base" | grep -Eq "$DENY"; then continue; fi
    cp -L "$lib" "$OUT/$base"
    echo "bundled $base"
done
