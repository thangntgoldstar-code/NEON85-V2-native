#!/bin/bash
set -euo pipefail

BIN_PATH="${1:-build/neon85}"
OUT_DIR="${2:-dist}"
STAGE_DIR="$OUT_DIR/stage"

rm -rf "$STAGE_DIR" "$OUT_DIR/NEON85-X55-PortMaster.zip"
mkdir -p "$STAGE_DIR/NEON85/audio/music" "$STAGE_DIR/NEON85/audio/alarms" "$STAGE_DIR/NEON85/fonts" "$STAGE_DIR/NEON85/data"

cp "$BIN_PATH" "$STAGE_DIR/NEON85/neon85"
aarch64-linux-gnu-strip "$STAGE_DIR/NEON85/neon85" || true
chmod +x "$STAGE_DIR/NEON85/neon85"

cp portmaster/NEON85.sh "$STAGE_DIR/NEON85.sh"
chmod +x "$STAGE_DIR/NEON85.sh"
cp portmaster/port.json "$STAGE_DIR/NEON85/port.json"

cp -r audio/* "$STAGE_DIR/NEON85/audio/"
cp -r fonts/* "$STAGE_DIR/NEON85/fonts/"
cp README.md "$STAGE_DIR/NEON85/README.md"

(
  cd "$STAGE_DIR"
  zip -r "../NEON85-X55-PortMaster.zip" NEON85.sh NEON85
)
rm -rf "$STAGE_DIR"
echo "Packaged: $OUT_DIR/NEON85-X55-PortMaster.zip"
