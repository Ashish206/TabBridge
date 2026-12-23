package local.tabbridge.viewer;

// Permission is separate from starting a foreground session.
final class MicPolicy {
    static final int FIRST=340,USER=341;
    static boolean prompt(boolean granted,boolean asked){return !granted&&!asked;}
    static boolean forConnect(boolean granted,boolean foreground,boolean localTap){
        return localTap&&foreground&&granted;
    }
    static boolean mayStart(boolean granted,boolean foreground,boolean trusted,boolean requested){
        return granted&&foreground&&trusted&&requested;
    }
    static String problem(int code){
        switch(code){
            case 409:return "Choose TabBridge in Mac Sound → Input, then start the mic again.";
            case 503:return "Mac audio driver unavailable. Check TabBridgeAudio in Sound → Input.";
            case 423:return "Stop the other mic session and try again.";
            case 425:return "Wait for the desktop, then try the mic again.";
            default:return "Mic connection refused. Reconnect to your Mac.";
        }
    }
}
