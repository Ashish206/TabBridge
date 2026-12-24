# TabBridge release notes

## 1.1.0 · 24 December 2026

[Downloads](downloads/README.md) · [Upgrade instructions](README.md#updating-from-100) · [Troubleshooting](README.md#troubleshooting)

Install both apps together. Mac build 41 includes Android Viewer version code 20. Update the Viewer in place to keep your paired Macs.

### Everyday controls

- **Mac window** — Home brings together connection guidance, My Devices, performance and clipboard controls. Display, Audio & Touch, Setup and Support group the remaining settings by task.
- **Menu bar** — Reopen the window or manage a connection from the display icon. Closing the window keeps the session running by default. Change this in Setup.
- **Android and TV** — Tap ••• or press OK on the remote to control a session. Hide the icon when you need the entire screen. With the keyboard closed, press Android Back and choose Show floating icon.
- **Saved devices** — Rename a paired device on either platform. Labels are local. Check the last connection before forgetting a device.

### Connection and performance

- **Switch and recover** — Switch from the Viewer or the Mac. A detected USB cable offers a switch. After a short Wi-Fi interruption, the foreground Viewer can retry the same paired Mac for up to 42 seconds. You can cancel the retry. Restart microphone sharing after a switch or recovery.
- **Adaptive quality** — The Mac can lower motion bitrate and frame rate during sustained congestion and restore them as conditions improve. This option starts enabled.
- **Performance** — Check drawn FPS, stream throughput and acknowledgement time on either device. A still picture can show zero draws. Skipped captures count superseded frames before encoding.

### Sharing and support

- **Shared clipboard** — Allow text transfers for one session on Mac Home. On Android, choose From Mac or To Mac. The limit is 16 KB per transfer. Sharing starts off.
- **Troubleshooting** — Check permissions, network or device setup and copy details for a bug report. Review the details before posting to GitHub.
- **Update checks** — Check for new builds manually or opt into weekly checks. Installation remains manual on both devices.

### Compatibility

The Mac download requires Apple silicon and macOS 14 or later. The app is ad-hoc signed without Apple notarization. The signed Android APK requires Android 8 or later. See [hardware coverage](README.md#tested-hardware) and [limitations](README.md#known-limitations) before relying on a single screen. This release supports one landscape display at a time.

## 1.0.0

The initial public version included USB and local Wi-Fi display sessions, Android TV setup, WebView and experimental Native rendering, touch and optional audio routing. [Archived files and checksums](https://github.com/Ashish206/TabBridge/tree/6f7299ba811ee5ff936e4ac00e194bda93964d07/downloads).
