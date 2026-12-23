package local.tabbridge.viewer;
// Only adb shell / system can start this activity. A regular exported intent
// containing a localhost URL cannot enable microphone forwarding over USB.
public final class UsbViewer extends Viewer {}
