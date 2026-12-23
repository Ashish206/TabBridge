#!/bin/zsh
set -euo pipefail
cd "$(dirname "$0")"
d=$(mktemp -d)
trap 'rm -rf "$d"' EXIT
icons="$d/TabBridge.iconset";mkdir -p "$icons"
for n in 16 32 128 256 512; do
    sips -z "$n" "$n" TabBridge.png --out "$icons/icon_${n}x${n}.png" >/dev/null
    sips -z "$((n*2))" "$((n*2))" TabBridge.png --out "$icons/icon_${n}x${n}@2x.png" >/dev/null
done
xcrun swift -module-cache-path "$d/swift" Icons.swift "$icons" "$1"
