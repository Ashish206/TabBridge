package local.tabbridge.viewer;
final class SessionPolicy {
    static String published(String manifest){
        if(manifest==null||manifest.length()>65536)return null;
        java.util.regex.Matcher m=java.util.regex.Pattern.compile("(?m)^[a-f0-9]{64} +TabBridgeViewer-([0-9]{1,9}\\.[0-9]{1,9}\\.[0-9]{1,9})\\.apk\\r?$").matcher(manifest);
        String best=null;
        while(m.find()){
            String candidate=m.group(1);
            if(best==null){best=candidate;continue;}
            String[] a=candidate.split("\\."),b=best.split("\\.");
            for(int i=0;i<3;i++){int d=Integer.parseInt(a[i])-Integer.parseInt(b[i]);if(d>0)best=candidate;if(d!=0)break;}
        }
        return best;
    }
    static boolean newer(String tag){
        if(tag==null||!tag.matches("v?[0-9]{1,9}\\.[0-9]{1,9}\\.[0-9]{1,9}"))return false;
        String[] parts=tag.replace("v","").split("\\.");
        int[] local={1,1,0};
        for(int i=0;i<3;i++){int n=Integer.parseInt(parts[i]);if(n!=local[i])return n>local[i];}
        return false;
    }
    static boolean canRetry(String saved,String pin,long until,long now,boolean foreground){
        return saved!=null&&saved.length()==64&&saved.equals(pin)&&now<until&&foreground;
    }
}
