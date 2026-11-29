#!/usr/bin/env bash
# Builds Light Kick TV as a PlayStation 5 home screen app: build/ps5/<title ID>/
# and its ZIP, ready to copy to /data/homebrew on the console.
#
# It uses the ps5-native-app-boilerplate kit vendored in ps5/vendor/kit (which
# links the title, builds the runtime shim and packages the folder) and the
# public PS5 payload SDK.
#
#   ps5/build.sh                    -> build/ps5/<title ID>/ and .zip
#   ps5/build.sh deploy <PS5 IP>    -> also copies it to /data/homebrew over FTP
#
# Needs: clang-18 (or another LLVM clang), make, ninja, python3, curl, unzip.
set -euo pipefail

usage() { echo "usage: ps5/build.sh [deploy <PS5 IP>]" >&2; exit 2; }
deploy_host=
case ${1:-} in
    "") [[ $# -eq 0 ]] || usage ;;
    deploy) [[ $# -eq 2 && -n $2 ]] || usage; deploy_host=$2 ;;
    *) usage ;;
esac

here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)
repo=$(dirname -- "$here")
work=$here/build/kit-work
sdk=${PS5_PAYLOAD_SDK:-$HOME/ps5-payload-sdk}

if [[ ! -x $sdk/bin/prospero-lld ]]; then
    echo "The PS5 payload SDK isn't at $sdk." >&2
    echo "Get it from https://github.com/ps5-payload-dev/sdk/releases (ps5-payload-sdk.zip)," >&2
    echo "unzip it and point PS5_PAYLOAD_SDK at it." >&2
    exit 1
fi
if ! command -v clang-18 >/dev/null && ! command -v clang >/dev/null; then
    echo "No clang found: install clang-18 (and lld-18) from your package manager." >&2
    exit 1
fi

# 1. The kit, copied to the work folder whenever it changes. What it downloads
#    on its first build (zlib, and the runtime's sources) is kept.
stamp=$(cd "$here/vendor/kit" && find . -type f -print0 | sort -z | xargs -0 sha256sum | sha256sum | cut -c1-16)
if [[ ! -f $work/.kit-stamp || $(cat "$work/.kit-stamp") != "$stamp" ]]; then
    echo "Preparing the kit..."
    mkdir -p "$work"
    find "$work" -mindepth 1 -maxdepth 1 ! -name .deps -exec rm -rf {} +
    cp -r "$here/vendor/kit/." "$work/"
    echo "$stamp" > "$work/.kit-stamp"
fi
kit_sdk=$work/.deps/native/ps5-payload-sdk
if [[ ! -L $kit_sdk || -e $kit_sdk ]]; then :; else rm -f "$kit_sdk"; fi
if [[ ! -e $kit_sdk ]]; then
    mkdir -p "$work/.deps/native"
    ln -s "$sdk" "$kit_sdk"
fi

# 2. This app's files beside the kit's own.
rm -rf "$work/lightkick"
mkdir -p "$work/lightkick/assets"
cp -r "$here/src" "$here/sce_sys" "$work/lightkick/"
cp -r "$here/assets/." "$work/lightkick/assets/"

# 3. The system keyboard's dialog function, which the SDK has no stub for.
mkdir -p "$work/lightkick/stubs"
PS5_PAYLOAD_SDK=$sdk sh "$work/tooling/prospero-clang18" -O2 -Wall -Wextra -fPIC \
    -c "$here/stubs/common_dialog.c" -o "$work/lightkick/stubs/common_dialog.o"
"$sdk/bin/prospero-lld" --shared -soname libSceCommonDialog.sprx \
    -o "$work/lightkick/stubs/libSceCommonDialog.so" "$work/lightkick/stubs/common_dialog.o"

# 4. Build.
vars=(APP_SOURCE_DIR=lightkick/src APP_PARAM=lightkick/sce_sys/param.json
      APP_SCE_SYS=lightkick/sce_sys APP_ASSETS=lightkick/assets
      APP_IMPORT_STUBS=lightkick/stubs/libSceCommonDialog.so
      APP_DEFINITIONS=-DLKT_PS5)
if [[ -n $deploy_host ]]; then
    make -C "$work" "${vars[@]}" deploy PS5_HOST="$deploy_host"
else
    make -C "$work" "${vars[@]}"
fi

# 5. The result, next to the sources.
title=$(python3 -c 'import json,sys; print(json.load(open(sys.argv[1]))["titleId"])' \
    "$here/sce_sys/param.json")
rm -rf "$here/build/ps5"
mkdir -p "$here/build/ps5"
cp -r "$work/dist/$title" "$work/dist/$title.zip" "$here/build/ps5/"
echo
echo "App folder: ps5/build/ps5/$title"
echo "ZIP:        ps5/build/ps5/$title.zip"
echo "Install:    extract it to /data/homebrew on the console (ShadowMountPlus shows it on the home screen)."
