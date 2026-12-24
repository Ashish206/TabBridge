#!/bin/zsh
set -euo pipefail
cd "$(dirname "$0")"
root="$PWD"
temporary=$(mktemp -d)
trap 'rm -rf "$temporary"' EXIT
codesign --verify --strict --verbose TabBridge.app
cmp Android/TabBridgeViewer.apk TabBridge.app/Contents/Resources/TabBridgeViewer.apk
cmp Source/viewer.html TabBridge.app/Contents/Resources/viewer.html
cmp Android/Guide.txt TabBridge.app/Contents/Resources/Guide.txt
sips -g pixelWidth TabBridge.app/Contents/Resources/TabBridge.icns |grep 'pixelWidth: 1024'
python3 -B Android/verify.py
xcrun clang -fobjc-arc -O2 -mmacosx-version-min=14 -framework Cocoa -framework CoreVideo -lz pixel_test.m -o "$temporary/pixel_test"
xcrun clang -fobjc-arc -O2 -framework Cocoa -framework CoreVideo -lz region_test.m -o "$temporary/region_test"
xcrun clang -fobjc-arc -O2 -framework Foundation -framework Accelerate crop_test.m -o "$temporary/crop_test"
xcrun clang -fobjc-arc -O2 -framework Foundation -framework CoreGraphics click_test.m -o "$temporary/click_test"
xcrun clang -fobjc-arc -O2 -mmacosx-version-min=14.0 opening_test.m -o "$temporary/opening_test" -framework QuartzCore -framework VideoToolbox -framework Cocoa -framework Accelerate -framework CoreImage -framework CoreMedia -framework CoreVideo -framework ScreenCaptureKit -framework ImageIO -framework Security -framework ApplicationServices -framework ServiceManagement -framework CoreAudio -framework IOKit -Wno-deprecated-declarations -lz
xcrun clang -fobjc-arc -O2 -mmacosx-version-min=14.0 mic_relay_test.m -o "$temporary/mic_relay_test" -framework QuartzCore -framework VideoToolbox -framework Cocoa -framework Accelerate -framework CoreImage -framework CoreMedia -framework CoreVideo -framework ScreenCaptureKit -framework ImageIO -framework Security -framework ApplicationServices -framework ServiceManagement -framework CoreAudio -framework IOKit -Wno-deprecated-declarations -lz
xcrun clang -fobjc-arc -O2 -mmacosx-version-min=14.0 handoff_test.m -o "$temporary/handoff_test" -framework QuartzCore -framework VideoToolbox -framework Cocoa -framework Accelerate -framework CoreImage -framework CoreMedia -framework CoreVideo -framework ScreenCaptureKit -framework ImageIO -framework Security -framework ApplicationServices -framework ServiceManagement -framework CoreAudio -framework IOKit -Wno-deprecated-declarations -lz
xcrun clang -fobjc-arc -O2 -framework Cocoa device_test.m -o "$temporary/device_test"
xcrun clang -fobjc-arc -O2 -Wno-deprecated-declarations -framework Cocoa -framework Security wifi_test.m -o "$temporary/wifi_test"
xcrun clang -fobjc-arc -O2 -Wno-deprecated-declarations -framework Cocoa -framework Security touch_test.m -o "$temporary/touch_test"
if [[ -n "${JAVA_HOME:-}" ]]; then
    "$JAVA_HOME/bin/javac" -d "$temporary" Android/NativeCanvas.java NativeCanvasTest.java Android/Route.java RouteTest.java Android/Swipe.java Android/Scroll.java Android/MicPolicy.java MicPolicyTest.java SwipeTest.java ScrollTest.java Android/SessionPolicy.java SessionPolicyTest.java
    "$JAVA_HOME/bin/java" -ea -cp "$temporary" local.tabbridge.viewer.NativeCanvasTest
    "$JAVA_HOME/bin/java" -ea -cp "$temporary" local.tabbridge.viewer.RouteTest
    "$JAVA_HOME/bin/java" -ea -cp "$temporary" local.tabbridge.viewer.SwipeTest
    "$JAVA_HOME/bin/java" -ea -cp "$temporary" local.tabbridge.viewer.ScrollTest
    "$JAVA_HOME/bin/java" -ea -cp "$temporary" local.tabbridge.viewer.MicPolicyTest
    "$JAVA_HOME/bin/java" -ea -cp "$temporary" local.tabbridge.viewer.SessionPolicyTest
fi
xcrun clang -O2 -fobjc-arc -framework Cocoa -framework CoreVideo -framework CoreImage -framework VideoToolbox fit_test.m -o "$temporary/fit_test"
xcrun clang -O2 -fobjc-arc -framework Cocoa -framework CoreAudio sound_test.m -o "$temporary/sound_test"
./Driver/build.sh
xcrun clang -fobjc-arc -O2 -framework Cocoa -framework IOKit power_test.m -o "$temporary/power_test"
cd "$temporary"
./power_test
./sound_test
./mic_relay_test
./handoff_test
./fit_test
./touch_test
./wifi_test
./device_test
./click_test
./opening_test
./crop_test
./region_test
if [[ -n "${JAVA_HOME:-}" ]]; then
    "$JAVA_HOME/bin/java" -ea -cp "$temporary" local.tabbridge.viewer.NativeCanvasTest trail.bin
fi
ln -s "$root/Source" Source
./pixel_test
node "$root/pixel_test.js"
node "$root/mock.js"
node "$root/motion_test.js"
