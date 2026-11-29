#!/usr/bin/env bash
# Draws Light Kick TV's screens on a PC as PNGs in ps5/build/preview, with the
# same drawing code the console runs. No console, no controller, no network.
#
#   ps5/tools/preview.sh
set -euo pipefail

here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd) # ps5/
make -s -C "$here" preview

work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
mkdir -p "$work/app0/sce_sys" "$work/app0/assets" "$here/build/preview"
cp "$here/sce_sys/icon0.png" "$work/app0/sce_sys/" 2>/dev/null || true
cp -r "$here/assets/." "$work/app0/assets/"

rm -f "$here"/build/preview/*.ppm "$here"/build/preview/*.png
(cd "$work" && "$here/build/preview/preview" "$here/assets/fonts/" "$here/build/preview")
python3 "$here/tools/ppm2png.py" "$here/build/preview"
