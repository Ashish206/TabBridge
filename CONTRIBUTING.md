# Contributing to TabBridge

A device report is useful even if you cannot build the project. Please share the smallest steps that reproduce the issue and say whether it happens on USB, Wi-Fi or both.

## Before you start

- Search [issues](https://github.com/Ashish206/TabBridge/issues) for the same hardware and symptom. Add your results to a matching thread.
- For a new problem, use the [bug report form](https://github.com/Ashish206/TabBridge/issues/new/choose).
- Discuss changes to the transport, pairing or audio driver before writing a large patch.
- For sensitive issues, read [SECURITY.md](SECURITY.md). Never include private session data in a public report.
- There is no project license yet. Contact [the maintainer](mailto:findashish6@gmail.com) about permissions before redistributing the project or submitting work with third-party dependencies.

## Project map

| Directory | Responsibility |
| --- | --- |
| [Source](Source) | AppKit controls, virtual display, screen capture, VideoToolbox, USB, Wi-Fi and TV discovery |
| [Android](Android) | Viewer activity, WebView and Native rendering, device pairing, audio and gestures |
| [Driver](Driver) | Optional Core Audio device, installer build script and tests |
| [encoder-tests](encoder-tests) | Video format, frame timing and sample decoding checks |
| [downloads](downloads) | Maintainer-prepared binaries and SHA-256 checksums |

## Build from source

Use an Apple silicon Mac with Xcode Command Line Tools, a recent macOS SDK, Python 3, OpenSSL, JDK 17, Android SDK platform API 31 or later and Android Build Tools with D8. Set `JAVA_HOME` and `ANDROID_HOME`. Custom toolchains can use `ANDROID_JAR` and either `D8` or `R8_JAR`.

```sh
git clone https://github.com/Ashish206/TabBridge.git
cd TabBridge
./Source/build.command
open TabBridge.app
```

The script builds the Viewer if missing, verifies its signature, packages the optional driver and signs the Mac app locally. It does not install the driver. Local builds generate an Android signing identity in `.signing/` unless you specify `TABBRIDGE_SIGNING_DIR`. Keep that directory private and backed up. A locally generated key cannot update an APK signed with the project's release key.

After editing Android code, rebuild the APK first. The tests use synthetic frames and simulated devices. Use Node.js 20 or newer for the main suite. The optional codec suite needs FFmpeg with libx264 and ffprobe.

```sh
REBUILD=1 python3 -B Android/build.py
./Source/build.command
./Tests.command
./encoder-tests/verify.sh
```

## Making a change

1. Follow the [build instructions](#build-from-source) on a Mac. Keep the Android signing directory outside version control.
2. Fork TabBridge on GitHub. Create a focused branch on your fork from the latest upstream `main`. Explain the user-visible problem in the issue or pull request.
3. Change the smallest relevant component. When you change the wire format, check how an older Viewer or Mac behaves.
4. Run `./Tests.command` after building. Run `./encoder-tests/verify.sh` for rendering or codec changes. Record skipped tests and why.
5. Document any permission or setup changes. Update the offline instructions if an action moves or changes name.
6. Open a pull request from your branch against `Ashish206/TabBridge:main` for maintainer review and merge. Include the related issue, a short reproduction, before and after results and any known regressions. Leave release binaries and checksums to the maintainer.

## Manual checks

Choose the rows that match your change. State what you actually tested.

| Area | Useful checks |
| --- | --- |
| Connection | First pair, reject mismatched codes, reconnect, forget one device, keep another saved, and try switching transports. |
| Display | Move a window across both edges. Open and close a menu over textured wallpaper. Compare motion and still detail. |
| Rendering | Record renderer, workspace, output size, target FPS and distinct Viewer FPS separately. Test both renderers when possible. |
| Input | Try right-click, momentum scroll, a text field, the manual keyboard, Spaces and view-only mode. |
| Audio | Check routing and cleanup on disconnect. Test mic permission allowed and denied. Do not record anyone without consent. |
| Session menu | Hide the floating icon. With the keyboard closed, press Back and restore it. Test TV OK and view-only mode. |
| Sharing | Use disposable text only. Test both directions, the 16 KB limit and disabled access after a switch or lock. |
| Recovery | Try a short Wi-Fi interruption, cancel the retry, reconnect after a timeout and confirm the mic stays off after recovery. |
| Support | Check offline troubleshooting, manual update checks and redaction of copied diagnostics. |
| TV | Choose by name, confirm the model, install, disable debugging and reconnect with the remote. Check a TV that cannot install over the network if available. |

Do not commit APK signing keys, Mac identities, downloaded SDKs, arbitrary device logs, screenshots of personal desktops or new binary builds.
