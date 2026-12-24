package local.tabbridge.viewer;
public class SessionPolicyTest {
    public static void main(String[] args){
        String digest=new String(new char[64]).replace((char)0,'a');
        assert SessionPolicy.published(digest+"  TabBridgeViewer-1.0.0.apk\n").equals("1.0.0");
        assert SessionPolicy.published("bad  TabBridgeViewer-9.0.0.apk")==null;
        assert SessionPolicy.newer("v1.10.0")&&SessionPolicy.newer("2.0.0");
        assert !SessionPolicy.newer("1.1.0")&&!SessionPolicy.newer("v1.0.9")&&!SessionPolicy.newer("v9.9.9-beta");
        String pin=new String(new char[64]).replace('\0','a');
        assert SessionPolicy.canRetry(pin,pin,42,41,true);
        assert !SessionPolicy.canRetry(pin,pin,42,42,true);
        assert !SessionPolicy.canRetry(pin,pin,42,41,false);
        assert !SessionPolicy.canRetry(pin,"other",42,10,true);
        System.out.println("Foreground recovery, pinned device, timeout and release versions passed.");
    }
}
