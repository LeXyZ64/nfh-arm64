#!/bin/bash
# Assemble the PortMaster zip (WITHOUT game data) in dist/.
#   BIN=nfh.aarch64 LIBS=libs.aarch64 tools/package_port.sh
set -euo pipefail
cd "$(dirname "$0")/.."
BIN="${BIN:-nfh.aarch64}"
LIBS="${LIBS:-libs.aarch64}"
NAME=neighboursfromhell
SCRIPT="Neighbours From Hell.sh"
OUT=dist/pkg

[ -f "$BIN" ] || { echo "missing $BIN - run tools/docker_build.sh first" >&2; exit 1; }

rm -rf dist && mkdir -p "$OUT/$NAME/licenses" "$OUT/$NAME/tools"
cp "portmaster/$SCRIPT" "$OUT/"
cp "$BIN" "$OUT/$NAME/nfh.aarch64"
[ -d "$LIBS" ] && cp -r "$LIBS" "$OUT/$NAME/libs.aarch64"
cp LICENSE "$OUT/$NAME/licenses/LICENSE-neighbours-from-hell-psp"
cp tools/prepare_assets.py tools/convert_audio.py "$OUT/$NAME/tools/"
for f in port.json README.md gameinfo.xml screenshot.png cover.png; do
    [ -f "portmaster/$f" ] && cp "portmaster/$f" "$OUT/"
done
[ -f portmaster/cover.png ] && cp portmaster/cover.png "$OUT/$NAME/cover.png"
chmod +x "$OUT/$SCRIPT" "$OUT/$NAME/nfh.aarch64"

( cd "$OUT" && zip -qr "../$NAME.zip" . -x '*.DS_Store' )
echo "created dist/$NAME.zip"
unzip -l "dist/$NAME.zip" | tail -n +4 | head -40
