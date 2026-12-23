#!/bin/zsh
set -euo pipefail
cd "$(dirname "$0")"
temp=$(mktemp -d)
trap 'rm -rf "$temp"' EXIT
args=(-arch arm64 -O2 -Wall -Werror -mmacosx-version-min=14.0 -framework CoreAudio -framework CoreFoundation)
xcrun clang "${args[@]}" test.c -o "$temp/test"
"$temp/test"
bundle="$temp/root/TabBridgeAudio.driver"
mkdir -p "$bundle/Contents/MacOS"
cp Info.plist "$bundle/Contents/"
xcrun clang "${args[@]}" -fvisibility=hidden -bundle Audio.c -o "$bundle/Contents/MacOS/TabBridgeAudio"
codesign --force --sign - "$bundle"
codesign --verify --strict "$bundle"
xcrun clang "${args[@]}" load.c -o "$temp/load"
"$temp/load" "$bundle"
[[ "$#" != 0 ]] || exit 0
pkgbuild --root "$temp/root" --ownership recommended --identifier local.tabbridge.audio.driver --version 1.0 --install-location /Library/Audio/Plug-Ins/HAL "$1"
