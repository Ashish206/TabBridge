package local.tabbridge.viewer;

// In-memory only. A route never comes from a launcher intent or a saved URL.
final class Route {
    final String session,ip;
    final int port;
    final boolean nativeMode;
    final Route previous;
    Route(String session,String ip,int port,boolean nativeMode,Route previous){
        this.session=session;this.ip=ip;this.port=port;this.nativeMode=nativeMode;this.previous=previous;
    }
    boolean wireless(){return ip!=null;}
    static String[] parse(String line,boolean fromWifi){
        String[] parts=line.split(" ",-1);
        if(parts.length!=5||!parts[0].equals("ROUTE")||!parts[1].equals(fromWifi?"USB":"WIFI"))return null;
        for(int i=3;i<=4;i++)if(!parts[i].matches("[0-9A-F]{8}(-[0-9A-F]{4}){3}-[0-9A-F]{12}"))return null;
        if(fromWifi){
            if(!parts[2].matches("[1-9][0-9]{0,4}"))return null;
            int port=Integer.parseInt(parts[2]);if(port<1024||port>65535)return null;
        }else if(!privateIP(parts[2]))return null;
        return parts;
    }
    static String[] pairOffer(String line,boolean wired){
        if(!wired||line==null)return null;
        String[] p=line.split(" ",-1);
        return p.length==4&&p[0].equals("PAIR39")&&privateIP(p[1])&&
            p[2].matches("[a-f0-9]{64}")&&p[3].matches("[a-f0-9]{64}")?p:null;
    }
    static boolean privateIP(String ip){
        if(ip==null||!ip.matches("[0-9]{1,3}([.][0-9]{1,3}){3}"))return false;
        String[] p=ip.split("[.]");
        for(String n:p)if(Integer.parseInt(n)>255||!Integer.toString(Integer.parseInt(n)).equals(n))return false;
        int b=Integer.parseInt(p[1]);
        return p[0].equals("10")||(p[0].equals("172")&&b>=16&&b<32)||(p[0].equals("192")&&b==168);
    }
}
