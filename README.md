<div align="center">
  <img src="Android/launcher.png" width="100" alt="TabBridge app icon">
  <h1>TabBridge</h1>
  <p>Version 1.1.0 &nbsp; · &nbsp; Apple silicon &nbsp; · &nbsp; Android &amp; Android TV</p>
  <p><strong>Use an Android tablet, phone or TV as a second display for your Mac.</strong></p>
  <p>Move a window onto your tablet over USB-C, or put a presentation on your TV over local Wi-Fi.<br>Keep your notes and other windows on the Mac.</p>
  <p><a href="https://raw.githubusercontent.com/Ashish206/TabBridge/v1.1.0/downloads/TabBridge-1.1.0-Mac.dmg"><strong>Download for Mac · DMG</strong></a> &nbsp; · &nbsp; <a href="https://raw.githubusercontent.com/Ashish206/TabBridge/v1.1.0/downloads/TabBridgeViewer-1.1.0.apk"><strong>Download Android APK</strong></a> &nbsp; · &nbsp; <a href="#install-on-mac">Installation guide</a> &nbsp; · &nbsp; <a href="https://github.com/Ashish206/TabBridge/issues/new/choose">Report a bug</a></p>
  <img src="Android/lesson4.png" width="520" alt="A Mac and an Android screen showing independent desktops">
</div>

[Get started](#quick-start) · [Viewer controls](#viewer-controls) · [Display](#display-settings) · [Gestures](#touch-and-keyboard) · [Audio](#speakers-and-microphone) · [Troubleshooting](#troubleshooting) · [FAQ](#faq) · [Contribute](#contributing)

> [!IMPORTANT]
> **Limited hardware testing.** Check the [devices we tried](#tested-hardware) and [known limitations](#known-limitations). Bugs are possible. Keep another way to unlock your Mac and recover the desktop, especially during setup or an upgrade.

## Downloads

| Install on | File | Requirements |
| --- | --- | --- |
| Mac | [TabBridge 1.1.0 · DMG](https://raw.githubusercontent.com/Ashish206/TabBridge/v1.1.0/downloads/TabBridge-1.1.0-Mac.dmg) | Apple silicon, macOS 14 or later. System audio needs 14.2 or later. |
| Android phone, tablet or TV | [TabBridge Viewer 1.1.0 · APK](https://raw.githubusercontent.com/Ashish206/TabBridge/v1.1.0/downloads/TabBridgeViewer-1.1.0.apk) | Android 8 or later, landscape. Keep Android System WebView current. |

[SHA-256 checksums](downloads/SHA256SUMS.txt) · [Alternative Mac ZIP](https://raw.githubusercontent.com/Ashish206/TabBridge/v1.1.0/downloads/TabBridge-1.1.0-Mac.zip)

Choose the DMG or ZIP. Both include the same Mac app and signed Android Viewer. For a wireless setup, download the APK directly on Android. **The Mac app is ad-hoc signed and has no Apple notarization.** Review the [first-launch instructions](#install-on-mac).

## What changed in 1.1.0

| What you want to do | Where to go |
| --- | --- |
| Switch to a cable without losing sight of the desktop | Open **••• → Switch to USB-C** on Android. Keep the current session open until the new picture appears. [Switching and recovery](#saved-devices-and-switching) |
| Get the controls out of the way | Choose **Hide floating icon**. With the keyboard closed, press **Android Back → Show floating icon** to restore it. [Viewer controls](#viewer-controls) |
| Read live FPS or smooth out a slow connection | Open **Performance** on either device. **Display → Adaptive quality** on the Mac adjusts motion when a link slows down. [Reading the numbers](#performance) |
| Copy text between devices | Allow [Shared clipboard](#shared-clipboard) for this session, then choose the transfer direction on Android. |
| Manage a saved screen or find the Mac window | Use **Home → My Devices → Rename** or the display icon in the Mac menu bar. [Mac controls](#mac-controls) |

[All changes in 1.1.0](CHANGELOG.md) · [Offline quick start](QuickStart.txt) · [How it works](#how-it-works)

### Updating from 1.0.0

1. Disconnect and **Quit TabBridge** on the Mac. Drag the updated app into Applications and choose **Replace**. Open that copy.
2. Update the Viewer over your existing installation using the APK or **Setup → USB device…**. Keep the old app installed to preserve its pairings.
3. Open **Support → Troubleshoot** on the Mac. Recheck screen capture and, if you use touch, **Audio & Touch → Fix permission…**. Reconnect and check the connected Viewer version under **Support**. Use 1.1.0 on both devices for all session controls.
4. Future checks are optional. On Mac choose **Support → Check for updates**. On Android choose **Help & support → Check GitHub for updates**. Both apps offer weekly checks, off by default. You choose when to download and install.

## Install on Mac

### 1. Open the disk image

Download the **DMG** above. In Finder, go to **Downloads** and double-click `TabBridge-1.1.0-Mac.dmg`. If the window does not open, look under **Locations** in Finder for **TabBridge — Drag to Applications**.

### 2. Drag TabBridge into Applications

Drag the TabBridge icon on the left onto the blue **Applications** folder on the right. Wait for the copy to finish. Eject the disk image in Finder, then press **Shift + Command + A** in Finder and open **TabBridge** from Applications.

<p align="center"><img src="docs/install/drag.png" width="500" alt="Mounted TabBridge disk image with the app on the left and the Applications shortcut on the right"></p>

### 3. If macOS cannot verify TabBridge

This release is ad-hoc signed and has no Apple Developer ID or notarization. The DMG makes copying easier. It does not change Apple's security checks. If the app opens, continue to step 4. If the [Dock icon keeps bouncing](#troubleshooting) after approval, start with the first troubleshooting entry.

> [!WARNING]
> Only continue if you trust the source and have checked the download. **Stop** if the checksum differs, macOS reports malware or damage, or you are unsure.

1. If the alert says Apple could not verify the app, choose **Done**.
2. Open **System Settings → Privacy & Security** and scroll down to **Security**.
3. Find **TabBridge** and choose **Open Anyway**. Confirm **Open** if asked and authenticate on your Mac. This exception applies only to this app. Leave the overall security settings unchanged.

<p align="center">
  <img src="https://cdsassets.apple.com/live/7WUAS350/images/macos/sequoia/macos-sequoia-app-not-opened-could-not-verify-free-from-malware.png" width="29%" alt="Apple example of a verification alert with the Done button">
  &nbsp;
  <img src="https://cdsassets.apple.com/live/7WUAS350/images/macos/sequoia/macos-sequoia-system-settings-privacy-and-security-open-app-anyway.png" width="57%" alt="Apple example of the Open Anyway button next to the blocked app under Security">
</p>

*Example screenshots from [Apple Support](https://support.apple.com/en-in/102445). Look for TabBridge in place of “Example App”.* The button is [available for about an hour](https://support.apple.com/en-in/guide/mac-help/mh40616/mac) after a blocked launch. On a managed Mac, contact your administrator if the option is unavailable.

### 4. Allow the display connection

When prompted, open **System Settings → Privacy & Security → Screen & System Audio Recording**. Enable **TabBridge** so it can send the selected desktop. Quit and reopen it if macOS asks.

<p align="center"><img src="docs/install/recording.png" width="531" alt="Privacy and Security in the sidebar and the Screen and System Audio Recording row"></p>

- **Wi-Fi** needs Local Network access. Use a trusted network and compare the pairing code on both screens.
- **Touch and typing** need Accessibility or Device Control permission. Leave it off for view-only use.
- **Audio routing** uses an optional unsigned driver installer requiring administrator approval. Skip it for display-only use.

## Install on Android

1. For **Wi-Fi**, open the [Viewer APK](https://raw.githubusercontent.com/Ashish206/TabBridge/v1.1.0/downloads/TabBridgeViewer-1.1.0.apk) on the Android device. For **USB**, use [Install Viewer](#usb-c) from the Mac app. For a TV, see [Android TV](#android-tv).
2. If Android asks, allow installation from the browser or file manager you used, tap **Install**, then turn that source permission off again. Keep Play Protect enabled. If an update reports a signing conflict, check its source before uninstalling anything. Uninstalling clears saved pairings.
3. Open **TabBridge Viewer** in landscape. Microphone access is optional. Both renderers are included in this app.

## Quick start

Open TabBridge on the Mac. For an independent workspace, choose **Display → Extended display** and leave **Setup → Share main screen** off in Wi-Fi mode. Start with **WebView** and **Auto** resolution.

| If you want to… | Start here |
| --- | --- |
| Use your tablet anywhere on your home network | [Pair over Wi-Fi](#wi-fi). No debugging required if the Viewer is already installed. |
| Work at a desk with a data cable | [Connect over USB-C](#usb-c). A charging-only cable will not work. |
| Use an Android TV with a remote | [Install on TV](#android-tv). Select the TV by name. |
| Reconnect a previously paired screen | Open the Viewer, then use [My Devices](#saved-devices-and-switching) on the Mac. |

> [!NOTE]
> Microphone access is optional. If you grant it, pressing **Connect** in the Android Viewer can start sharing your microphone. Deny it for display-only use. [Learn how to stop sharing](#speakers-and-microphone).

### Mac controls

| Tab | Use it for |
| --- | --- |
| Home | Connection guidance, saved devices, live performance and clipboard access |
| Display | Resolution, frame rate, UI scale, renderer, placement and quality |
| Audio & Touch | Speakers, microphone, touch permission and the optional audio driver |
| Setup | Viewer installation, USB tools, pairing, screen recording and startup preferences |
| Support | Troubleshooting, app versions, update checks and bug reports |

**Closing the window keeps the session running by default.** Select the display icon in the menu bar to reopen TabBridge, disconnect or quit. Turn off **Setup → Stay in menu bar** to quit when the window closes. **Open at login** starts TabBridge after sign-in.

### Wi-Fi

1. Put the Mac and Android device on the same private network. A Mac on Ethernet works if both devices can reach each other on the same subnet. Allow **Local Network** on the Mac.
2. Install and open the Android APK. On the Mac choose **Wi-Fi → Pair over Wi-Fi**. If you already have a paired device, choose **Setup → My Devices → Add device**.
3. On Android select **Pair over Wi-Fi**, then choose your Mac. If discovery fails, enter the private address displayed by the Mac. Start within two minutes.
4. Compare **all 12 characters**. If they match, choose **Codes match** on Android and **Codes match · Pair** on the Mac within 90 seconds. Cancel if they differ.
5. When the Viewer shows **Mac online**, choose **Connect**. Move your pointer past the edge selected in **Display → Position** and drag a window across.

<img src="Android/lesson1.png" width="500" alt="Example only. Compare the same 12 characters on the Mac and Android screens before approving.">

### USB-C

1. Enable Developer options on Android. On many devices, tap **Build number** seven times under **About phone/tablet**. On Samsung, look under **Software information**. On Xiaomi, tap the OS or MIUI version.
2. Turn on **USB debugging**, unlock the device and plug in one data cable. Approve only a Mac you trust. Debugging gives the Mac broad device access.
3. On the Mac choose **USB-C → Setup**. Install Google's Platform-Tools if prompted. Click **Check device**, then **USB device…** beside **Install Viewer**. Confirm the model and install. If the Viewer is already installed, skip this step.
4. **Test USB** sends a sample card without capturing your desktop. Disconnect the test when finished, then choose **Connect** for the actual desktop.
5. **Reconnect this device over USB** remembers the last authorized cable device while TabBridge is running. Turn it off if you share your Mac.

**Xiaomi, Redmi and POCO** may require **Install via USB** if that option is available. If Android blocks the install, choose **Copy APK to Downloads**, open the file on Android, approve it, then click **Check installation**. Copying alone does not install it.

### Android TV

1. Put the TV and Mac on the same private Wi-Fi. Enable debugging in **Developer options** on the TV. Install the Android tools from TabBridge if needed.
2. Open **Setup → Install on TV…**. Select the TV by its name under **Nearby TVs**. You do not need to know its brand or type an IP address when discovery works.
3. Click **Check TV**. If the TV asks to allow debugging, approve your own Mac with the remote, then check again. If the TV offers **Pair device with pairing code**, open it and use the six-digit debugging field when it appears.
4. Check the reported model. Choose **Install & open**. After the Viewer opens, select **Pair over Wi-Fi** on the Mac and TV. Use the remote arrows and OK to [compare the codes and connect](#wi-fi).
5. Turn debugging off after installation. Normal Wi-Fi use only needs the Viewer.

The Android debugging code is separate from the 12-character TabBridge check. Discovery can find a Cast receiver even when it cannot install APKs. If the TV is missing, use **Enter address…** with the TV's local debugging address and port. If network debugging is unavailable, install the APK through a supported TV file manager. A TV that cannot run Android apps cannot use this Viewer.

### Saved devices and switching

<img src="Android/lesson2.png" width="460" alt="My Devices shows saved screens, the current selection and an Add device button">

- **My Devices** saves multiple Android devices on the Mac. The Viewer can also remember multiple Macs. Add another device without forgetting the first. Only one screen can stream at a time.
- **Rename** an entry on the Mac under **Home → My Devices**, or select a saved Mac on Android and choose **Rename**. Each name stays on the device where you edited it.
- **Reconnect** by opening the Viewer in the foreground, then choosing **Connect** next to its name on the Mac. The request lasts 30 seconds. You can also choose the matching Mac in the Viewer and tap **Connect**.
- **History** shows the last 50 local events. Clearing history keeps your pairings. To revoke a device, disconnect it, choose the trash icon and confirm **Forget**. Remove the saved Mac on Android too.
- **Switch without disconnecting first.** Plug in and authorize USB, or join the same Wi-Fi. On Android choose **••• → Switch to USB-C** or **Switch to Wi-Fi**. On the Mac, select the new connection at the top and confirm at the bottom. Choose **Pair & switch** if prompted and approve on Android. A cable detection message is a prompt. You decide when to switch. Leave the cable attached until the picture returns. Use **Cancel switch** if needed.
- **Recover after a short Wi-Fi drop.** Keep the Viewer open in the foreground. It can retry the same paired Mac for up to 42 seconds. Choose **Cancel reconnect** to stop. If the window expires, tap **Connect**. Restart microphone sharing after a switch or recovery.
- **Pair via USB** is another way to set up Wi-Fi. With the cable attached and no desktop active, select Wi-Fi on the Mac, then **Setup → Pair via USB**. Approve **Pair** on Android within 90 seconds. Unplug once the Viewer reports **Mac online**.

## Viewer controls

Tap **•••** on the right edge of the Android display or press **OK** on the TV remote. You can open the local controls even when Mac touch access is off. The menu includes keyboard shortcuts, connection switching, microphone, volume, clipboard, performance, help and disconnect.

> [!TIP]
> **Hidden the floating icon?** Close the keyboard. Press Android **Back** or swipe inward from the left or right edge if you use gesture navigation. Choose **Show floating icon**. On TV press **OK**. You can also change this preference from **Help & support** on the Viewer home screen. It stays saved on that device.

### Shared clipboard

1. Connect a trusted device. On Mac select **Home → Enable shared clipboard… → Allow for session**.
2. Copy plain text on the source device. In the Viewer open **••• → Shared clipboard**.
3. Select **From Mac** to replace the Android clipboard, or **To Mac** to replace the Mac clipboard. Paste in the destination app.

Each transfer is manual and limited to **16 KB**. Files and images are unsupported. While enabled, the connected Viewer can read or replace Mac clipboard text. Avoid passwords and other sensitive content. Turn sharing off from **Home** when finished. It switches off on disconnect, lock or transport change.

### Performance

Open **Home → Performance** on Mac or **••• → Performance** on Android. Move a window or scroll while reading the numbers.

| Measurement | How to interpret it |
| --- | --- |
| FPS drawn | Frames the Viewer draws each second. An unchanged page can drop to zero. The selected FPS is a target. |
| Mbps | Current stream traffic. More movement usually requires more bandwidth. |
| ACK | Includes delivery and the Viewer’s reply. This does not measure physical input-to-screen latency. |
| Skipped captures | Frames replaced with fresher captures before encoding. This counter alone cannot diagnose packet loss. |

## Display settings

Start with **Auto**, **WebView** and **Crisp & Clear**. The Mac remembers successful display choices per device. Open the information button for the illustrated offline guide. The settings window scrolls on small displays.

| Control | What changes |
| --- | --- |
| Resolution | Auto uses the reported landscape size within the app's limits. A smaller workspace makes controls larger. Hover over Resolution to see workspace, render and output dimensions. |
| UI scale | Auto, 1× or 2×. A 2× desktop can render 1280 × 800 logical points into 2560 × 1600 pixels. Some small workspaces cannot use 2×. |
| Frame rate | Auto or 30, 60, 90 or 120 FPS where supported. The app filters choices using the reported refresh rate. A target is not a measured frame rate. |
| Position and Mac Displays | Choose the left or right edge. Open macOS Displays to fine-tune alignment. |
| Display role | Extended adds a desktop. Main makes the Android screen primary for this session. |
| Share main screen | In Wi-Fi mode, show the existing Mac desktop including visible notifications. Turn this off before connecting for an independent desktop. |
| WebView | Recommended starting point. Uses the embedded web renderer. A compatible browser can provide a basic USB fallback without Viewer touch controls. |
| Native (Experimental) | Uses Android MediaCodec and OpenGL ES. Try it for low-latency input. Switch back to WebView if you see flicker, ghosting, flipped frames or missing pixels. |
| Crisp & Clear | Keeps fine detail in still areas, uses video for larger movement and restores detail after motion. Turning it off favors full-frame video while moving. |
| Auto settings | Resets resolution, rate, scaling and clarity while keeping the chosen side. |
| Adaptive quality | On by default. Reduces motion bitrate and frame rate under sustained pressure and raises them as the link recovers. Turn it off to compare a fixed target. |
| Apply & reconnect | Keep the Viewer open while the stream restarts. If wireless recovery times out, tap Connect on Android. |
| Test motion | Tests menus and dragging over the real desktop with Crisp & Clear, then tab changes, sliding and scrolling. It does not open actual browser tabs. |
| Open at login | Starts TabBridge after you sign in. The Mac must be awake and unlocked. |

## Touch and keyboard

<img src="Android/lesson5.png" width="470" alt="One finger clicks, two fingers scroll and three fingers switch Spaces">

Enable **Audio & Touch → Touch control** and grant **Accessibility** or **Device Control and Data Access** on macOS. This allows broad keyboard and mouse control. Leave it off for viewing only.

| Gesture | Result |
| --- | --- |
| Tap or double-tap | Click or double-click |
| Start moving one finger immediately | Drag a window or select text. Lift to release. |
| Hold still for about half a second, or tap with two fingers | Right-click |
| Slide two fingers, then flick | Scroll vertically or horizontally with momentum. Touch again to stop. |
| Pinch or spread | Zoom through the active app's keyboard shortcuts |
| Tap an editable field | Open the Android keyboard when macOS recognizes the field |
| Tap three fingers | Show the keyboard and shortcut bar manually. Use it for custom editors, the mic, connection switching and help. |
| Swipe three fingers left or right | Switch Spaces or full-screen apps on the selected screen |
| Swipe three fingers up or down | Open Mission Control or app windows |

Start swipes away from the edge. Create another desktop in Mission Control first and enable the Control-arrow shortcuts. A swipe triggers one system transition. The keyboard bar includes Esc, Tab, arrows, Spotlight, editing, browser and zoom shortcuts. Shortcut-bar Copy and Paste use the **Mac clipboard**. For Android text, use [Shared clipboard](#shared-clipboard). Android navigation gestures and app-specific shortcuts can take priority.

## Speakers and microphone

<img src="Android/lesson6.png" width="470" alt="Route Mac sound to Android and optionally use the Android microphone">

**Play Mac audio on Android.** On macOS 14.2 or later, connect the Viewer and enable **Tablet audio**. The system mix can include other apps and alerts. Adjust volume on Android. Without the optional driver, the audio tap can mute local playback while the Viewer receives the stream.

**Choose TabBridge in Sound settings.** Use **Audio & Touch → Install audio driver…** if you need a selectable device or microphone input. This opens the optional system-wide installer. Approve it only after reviewing the package. Restart the Mac if the device is missing. Select **TabBridge** under **System Settings → Sound → Output**. Choose **Selected Sound Output Device** for alerts if desired. On normal disconnect the app requests the prior output. If sound stays silent, select the Mac speakers manually.

**Use the Android microphone.** Select **TabBridge** in Mac Sound → Input and your calling app. Grant Android microphone access only if you want to share it. Connecting from Android with permission can start it automatically. For a Mac-initiated or USB session, choose **Ask on tablet** and approve **Start mic**, or use the three-finger shortcut bar. Check the input level before a call. Tap **Stop** to end sharing. Leaving the Viewer or disconnecting also stops it. TabBridge does not provide a webcam or process voice commands.

## How it works

1. **Create the desktop.** The Mac creates a virtual display or uses the screen you explicitly selected. ScreenCaptureKit supplies desktop frames. Pointer position can travel separately from the picture.
2. **Encode changes.** TabBridge compares changed regions. Small updates can use lossless RGB. Larger movement uses hardware H.264 with a bounded queue. After movement stops, a lossless update restores detail. JPEG is available as a fallback.
3. **Transport locally.** USB uses Android Debug Bridge reverse forwarding and a session-specific loopback endpoint. Wi-Fi uses local discovery, device pairing and a TLS connection on the private network. No cloud relay or TabBridge account is required.
4. **Render on Android.** The Viewer decodes and draws the desktop with the chosen renderer. It sends acknowledgments to the Mac. When enabled, gestures and keyboard actions travel back to macOS. Optional sound and microphone streams travel in opposite directions.

For implementation details, see the [Mac relay](Source/Relay.h), [region encoder](Source/Regions.h), [Wi-Fi host](Source/Wifi.h), [Android Viewer](Android/Viewer.java) and [audio driver](Driver/Audio.c).

## Tested hardware

**1.1.0 checks** used a MacBook Air M4 and Galaxy Tab S9+ (SM-X810). We checked the USB extended desktop at 2800 × 1752, the Performance menu, hiding and restoring the floating icon, and Wi-Fi operation. One USB WebView scrolling test reached 119 distinct FPS at a 120 FPS target. Results vary with content and hardware.

The table also includes earlier development builds. We have not repeated every test on every device for 1.1.0.

| Device | What was checked |
| --- | --- |
| MacBook Air, M4 | Apple silicon host, virtual display, USB and Wi-Fi sessions, display controls and permissions |
| Samsung Galaxy Tab S9+ | USB and Wi-Fi display, 2800 × 1752 wireless image, touch, typing, scrolling, dragging and reconnecting |
| Xiaomi Pad 5 (21051182G) | USB display at 2560 × 1600, Wi-Fi pairing, Native rendering, popup and motion tests |
| Samsung phone (SM-S938B) | Limited USB setup and pairing UI checks. No full wireless compatibility claim. |
| TCL Smart TV Pro | Discovery by name, wireless Viewer installation, remote pairing and a confirmed 1920 × 1080 Wi-Fi extended desktop using WebView |

**How to read performance numbers.** In two Xiaomi Pad 5 USB scrolling runs with Native, the Viewer reported 49 and 57 distinct FPS with a 120 FPS target. Both runs returned to lossless detail after dragging. These are individual observations. Viewer acknowledgments include the return trip and exclude physical input and panel scanout.

## Known limitations

- Only one landscape Android display can be active at once. Portrait, HDR, pen pressure and raw multitouch forwarding are unsupported. Protected video may appear black.
- Hardware coverage is small. Android firmware, WebView, decoder support, display cutouts, screen size and Wi-Fi quality can change the result. Report bugs even if your device appears above.
- This is a compressed display stream. Motion can soften briefly. Lag, brightness changes or trails may still occur. A high-refresh panel does not guarantee 120 delivered FPS. Lower workspace resolutions can still send a full-size picture.
- The virtual display uses undocumented macOS interfaces. OS updates can affect compatibility. Intel Macs and Mac mini startup without a monitor have not been validated.
- With the lid closed on AC power, TabBridge requests the main role for the Android display. macOS may still sleep. Reopening requests the prior role. No permanent power setting is changed.
- There is no FileVault, boot-screen or login-window access. A locked or sleeping Mac cannot provide a working remote desktop. The Android Viewer must be open for connection requests.
- TV installation needs an Android TV that accepts debugging over the network or supports local APK installation. Detection alone does not guarantee installation. Audio input and output vary by device and app.

## Troubleshooting

Start with **Support → Troubleshoot** on Mac or **Help & support → Troubleshoot** in the Viewer. Then choose a symptom below. These steps keep your saved pairings.

[App won't open](#opening-and-installing) · [USB, Wi-Fi and TV](#connecting-a-device) · [Display and touch](#picture-performance-and-controls) · [Audio](#sound-and-microphone)

### Opening and installing

<details>
<summary><strong>The TabBridge icon keeps bouncing after Open Anyway, or no window appears</strong></summary>

1. Check **Apple menu → About This Mac**. The 1.1.0 download requires an Apple silicon chip and macOS 14 or later. An Intel Mac cannot run this build.
2. Look for the display icon in the menu bar and choose **Open TabBridge**. If it is missing, use **Command + Tab** to select TabBridge. Check Mission Control for a window on another desktop and look for a pending macOS prompt.
3. With TabBridge selected, try **Command + Q**. If it is unresponsive, press **Option + Command + Esc**, select only **TabBridge** and choose [Force Quit](https://support.apple.com/en-in/102586). This ends any active display session.
4. Eject **TabBridge — Drag to Applications** in Finder. Open **Applications** with **Shift + Command + A** and launch the installed app directly. If it is missing, [copy it from the DMG](#install-on-mac) first.
5. If the icon disappears immediately or still bounces after restarting the Mac, [report a launch issue](#report-a-bug). Include the macOS version, chip, whether the icon stays or disappears, and any exact alert. Choose **Installation or setup** on the form.

The ZIP contains the same app. A different archive will not fix a launch failure in the app itself.
</details>

<details>
<summary><strong>Open Anyway is missing, or macOS says the app is damaged</strong></summary>

If the alert only says Apple could not verify the app, follow the [illustrated first-launch steps](#install-on-mac) soon after trying to open the copy in Applications. A managed Mac may require administrator help.

If macOS reports malware or damage, stop. Do not disable Gatekeeper or remove security flags. Check the download source and [Apple's safety guidance](https://support.apple.com/en-in/102445).
</details>

<details>
<summary><strong>Android says App not installed, or Install Viewer fails on Xiaomi, Redmi or POCO</strong></summary>

- Confirm Android 8 or later and check that the selected device is the one you intend to install on.
- For a blocked USB install, choose **Copy APK to Downloads** if offered. On Android, open **Files → Downloads**, tap the APK and choose **Install**. Then choose **Check installation** on the Mac.
- For a signing conflict, use an update from the same publisher. Uninstalling the Viewer clears saved pairings. Keep Play Protect enabled.

[Android installation options](#install-on-android)
</details>

### Connecting a device

<details>
<summary><strong>USB charges the device but the Mac cannot find it</strong></summary>

1. Unlock Android, connect a data cable directly to the Mac and turn on **USB debugging**. Approve only your own Mac on the Android screen.
2. Select **USB-C → Setup → Check device**. Install Platform-Tools if requested. If no device appears, try another data cable or port.
3. Run **Test USB**. A sample card confirms the USB display path works. Disconnect the test and choose **Connect** for your desktop. If the card works but the desktop is black, check the screen recording permission below.

[USB setup by device](#usb-c)
</details>

<details>
<summary><strong>The Mac is missing, shows offline, or pairing times out</strong></summary>

- Keep the Mac awake and signed in, with TabBridge open. Keep the Viewer in the foreground. Both devices need the same private network. Guest Wi-Fi can block connections between devices.
- Allow **Local Network** for TabBridge in Mac **Privacy & Security**. If discovery fails, use the private address shown by TabBridge during pairing.
- **Already paired?** Select the saved device in **Setup → My Devices** and tap **Connect** in the Viewer. Only one display can stream at a time.
- **New device?** Choose **Add device** and start [Wi-Fi pairing](#wi-fi) again. Cancel if any of the 12 characters differ. You can keep the previous device paired.
</details>

<details>
<summary><strong>Switching between Wi-Fi and USB leaves me without a screen</strong></summary>

Keep the current connection active while preparing the other one. Select the new connection at the top, then scroll to the button at the bottom. If setup stalls, choose **Cancel switch** when available. Keep the cable connected until the new picture appears.

If the old session already ended, open the Viewer, select the saved Mac and tap **Connect** on the same Wi-Fi. The Mac must be awake and unlocked. [Switching instructions](#saved-devices-and-switching)
</details>

<details>
<summary><strong>The TV appears under Nearby TVs but installation fails</strong></summary>

Discovery can find a Cast receiver even when the TV cannot accept an install. Choose **Check TV** and look for an approval prompt on the TV. If the TV lacks network debugging, use a supported TV file manager to install the [standalone APK](#downloads). Once installed, turn debugging off and [pair over Wi-Fi](#android-tv). The TV must support Android apps.
</details>

### Picture, performance and controls

<details>
<summary><strong>The floating icon is gone or I cannot transfer clipboard text</strong></summary>

- Close the Android keyboard and press **Back → Show floating icon**. On a TV, press **OK** and choose **Show floating icon**.
- Use the installed Viewer on both USB and Wi-Fi. Confirm both apps are on 1.1.0. Enable sharing again on Mac **Home** after reconnecting. Try a small piece of plain text and check the [transfer direction](#shared-clipboard).
</details>

<details>
<summary><strong>I see a wallpaper, a black screen or the wrong desktop</strong></summary>

| What you see | What to try |
| --- | --- |
| Wallpaper with no windows | This is an extended desktop. Check **Display → Position** and drag a window past that edge. Use **Mac Displays…** to adjust screen alignment. |
| A copy of the Mac when you wanted extra space | Disconnect, turn off **Setup → Share main screen** in Wi-Fi mode, select **Extended display** and reconnect. |
| The entire picture is black | Unlock the Mac. Use **Setup → Screen recording…** to check the installed TabBridge copy. Reopen it if prompted, then reconnect. Try **WebView** if Native is selected. |
| Only a video is black | Try moving a Finder window onto the same screen. If it displays normally, the video may be protected against capture. |
| The picture disappears after changing settings | Keep the Viewer in front during **Apply & reconnect**. If the retry ends, tap **Connect**. Check both versions in Mac **Support**. |

</details>

<details>
<summary><strong>Text looks blurry, motion lags, or Native shows trails or a missing cursor</strong></summary>

1. In **Display**, choose **Auto settings**, then **WebView** and **Crisp & Clear**. Apply and reconnect. Check still text after movement stops.
2. Try **60 FPS** and run **Test motion**. Compare the delivered frame rate with the target. A 120 Hz panel alone cannot guarantee 120 streamed frames per second.
3. Compare USB and Wi-Fi at the same settings. If only Native shows trails, flicker or flipped frames, stay on WebView and include the device model and renderer in your report.

[Display controls](#display-settings)
</details>

<details>
<summary><strong>Touch, typing or three-finger swipes do nothing</strong></summary>

Use the Android Viewer for touch controls. On the Mac, enable **Audio & Touch → Touch control** and check **Accessibility** or **Device Control and Data Access** for TabBridge. Only grant this if you want the device to control your Mac.

- Tap with **three fingers** to open the keyboard if a text field does not trigger it.
- For a sideways swipe, create a second desktop in Mission Control, check the Control-arrow shortcuts and start away from the Android screen edge.

[Gesture guide](#touch-and-keyboard)
</details>

### Sound and microphone

<details>
<summary><strong>Sound plays on the Mac, or the Mac goes silent after disconnecting</strong></summary>

Connect the Viewer, enable **Audio & Touch → Tablet audio** and check Android media volume. System audio needs macOS 14.2 or later. If the [optional audio driver](#speakers-and-microphone) is installed, choose **TabBridge** under **System Settings → Sound → Output**. Restart the Mac if the newly installed device is missing.

After disconnecting, select the Mac speakers or your headphones under **Sound → Output** if sound does not return.
</details>

<details>
<summary><strong>The tablet microphone level stays flat in Sound settings</strong></summary>

1. Check that the [audio driver](#speakers-and-microphone) is installed. Choose **TabBridge** in **Sound → Input** and in the meeting app.
2. If you want to use the tablet mic, allow microphone access for **TabBridge Viewer** in Android app permissions and check the Android microphone privacy switch.
3. Keep the Viewer open. Tap with three fingers and choose **Mic → Start mic**, or use **Ask on tablet…** on the Mac. Start sharing again after switching connections.
4. Speak and watch the Mac input meter. If the meter moves but the call is silent, check the meeting app's selected microphone and mute button.

</details>

**Still stuck?** [Report a bug](#report-a-bug) with the last step that worked. Remove pairing codes, private addresses and personal details from screenshots.

## FAQ

<details>
<summary><strong>Can I use Wi-Fi without ever connecting a cable?</strong></summary>

Yes. Install the standalone APK, then use Pair over Wi-Fi. No USB setup is needed for this route. For the first pairing, both screens must be visible to compare codes.
</details>

<details>
<summary><strong>Does it use internet data? What is stored?</strong></summary>

Desktop frames stay on the cable or local network. Local traffic can still be substantial. App downloads, USB tool installation, GitHub update checks and opening a bug report use the internet. An update check reads the public checksum file on GitHub. It does not upload your desktop or clipboard. Settings, device identities, pairing keys and connection history are stored locally. TabBridge does not save a screen or microphone recording.
</details>

<details>
<summary><strong>Can I use just a TV and a Mac mini after a power cut?</strong></summary>

Do not rely on this as your only way to sign in. A Mac user session must already be running. Open at login only starts the app after login. Keep a separate way to complete initial setup and unlock the Mac.
</details>

## Privacy and removal

Pair only devices you control. Approving a device gives its user access to the selected desktop and, with Touch enabled, input control. Wi-Fi uses a private IPv4 address, Bonjour discovery and TCP port 48524. The Viewer pins the Mac certificate and signs fresh challenges with a device key. Keep the service on a trusted LAN. Do not forward this port or debugging ports through a router.

To stop, disconnect and quit. To remove access, forget the device on both ends, disable Open at login and revoke the Mac permissions. Uninstall the Viewer and remove the Mac app. If you installed the audio driver, switch Sound back to the built-in devices first. Quit TabBridge, remove only `/Library/Audio/Plug-Ins/HAL/TabBridgeAudio.driver` with administrator approval and restart. Local Mac support files are in `~/Library/Application Support/TabBridge`. Removing the wireless identity requires pairing again.

## Report a bug

Choose **Support → Report a bug** on the Mac or **Help & support → Report a bug** on Android. Copy the details if useful and review them before posting. Nothing is filed automatically.

[Open a bug report](https://github.com/Ashish206/TabBridge/issues/new/choose) after checking [existing issues](https://github.com/Ashish206/TabBridge/issues). Include both app versions, Mac model and macOS version, Android model and OS, connection type, renderer, resolution, FPS target, Crisp & Clear state, steps to reproduce and expected versus actual behavior. For motion bugs, add the Test motion result.

Remove private windows, addresses, device identifiers, pairing codes and keys from screenshots or logs. For a potential security issue, email [findashish6@gmail.com](mailto:findashish6@gmail.com) privately instead of opening a public issue.

## Contributing

Device reports, documentation corrections and focused fixes are welcome. Read [CONTRIBUTING.md](CONTRIBUTING.md), search existing issues, and describe the problem before proposing a large change. Fork the repository, create a branch from the latest `main` and open a pull request for maintainer review. Include what changed, why, test results and remaining gaps. Device reports are especially helpful for Android TV, different aspect ratios and lower-powered decoders.

**License status.** No open-source license has been selected yet. Contact the maintainer before redistributing the project.

**Contact** · [Ashish206](https://github.com/Ashish206) · [findashish6@gmail.com](mailto:findashish6@gmail.com)
