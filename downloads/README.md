# TabBridge 1.1.0 downloads

[Mac DMG](https://raw.githubusercontent.com/Ashish206/TabBridge/v1.1.0/downloads/TabBridge-1.1.0-Mac.dmg) · [Android APK](https://raw.githubusercontent.com/Ashish206/TabBridge/v1.1.0/downloads/TabBridgeViewer-1.1.0.apk) · [Alternative Mac ZIP](https://raw.githubusercontent.com/Ashish206/TabBridge/v1.1.0/downloads/TabBridge-1.1.0-Mac.zip)

[Release notes](../CHANGELOG.md) · [Update both apps](../README.md#updating-from-100) · [Quick start](../QuickStart.txt)

**Mac** — Open the DMG and drag TabBridge onto Applications. Eject the image and launch the copy in Applications. The ZIP contains the same app. Both include the signed Android Viewer.

**First launch** — The Mac app is ad-hoc signed without Apple notarization. The optional driver installer is unsigned. Read the [illustrated installation guide](../README.md#install-on-mac) before opening the download.

**Android** — Use the standalone APK to pair over Wi-Fi without a cable. See [Viewer installation](../README.md#install-on-android).

[Troubleshoot installation, connection and display problems](../README.md#troubleshooting)

## Integrity

For one file, run `shasum -a 256 TabBridge-1.1.0-Mac.dmg` in the download folder, substituting the actual filename. Compare the entire result with its entry in the manifest.

Compare the SHA-256 hash of your download with [SHA256SUMS.txt](SHA256SUMS.txt). If you have all three files and the manifest together, run this command in that directory.

```sh
shasum -a 256 -c SHA256SUMS.txt
```

Expect three OK results. Do not install a file that fails verification.
