#!/bin/zsh
set -eu
cd "$(dirname "$0")"
app=${1:-../TabBridge.app}
if [[ ! -f ../Android/TabBridgeViewer.apk ]]; then
    python3 -B ../Android/build.py
fi
python3 -B ../Android/verify.py
mkdir -p "$app/Contents/"{MacOS,Resources}
cp Info.plist "$app/Contents/"
./icons.sh "$app/Contents/Resources/TabBridge.icns"
../Driver/build.sh "$app/Contents/Resources/TabBridgeAudio.pkg"
cp ../Android/lesson*.png viewer.html ../Android/Guide.txt ../Android/TabBridgeViewer.apk "$app/Contents/Resources/"
xcrun clang -fobjc-arc -arch arm64 -O2 -Wall -mmacosx-version-min=14.0 main.m -o "$app/Contents/MacOS/TabBridge" -framework QuartzCore -framework VideoToolbox -framework Cocoa -framework Accelerate -framework CoreImage -framework CoreMedia -framework CoreVideo -framework ScreenCaptureKit -framework ImageIO -framework Security -framework ApplicationServices -framework ServiceManagement -framework CoreAudio -framework IOKit -Wno-deprecated-declarations -lz
codesign --force --sign - "$app"
codesign --verify --strict "$app"
