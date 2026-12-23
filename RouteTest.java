package local.tabbridge.viewer;
public class RouteTest {
    public static void main(String[] args){
        String ticket=" ABCDEFAA-0042-45AB-9A0A-010203040506";
        String end=ticket+ticket;
        assert Route.parse("ROUTE USB 53764"+end,true)!=null;
        assert Route.parse("ROUTE WIFI 192.168.2.7"+end,false)!=null;
        assert Route.parse("ROUTE USB 53764"+end,false)==null;
        assert Route.parse("ROUTE WIFI 192.168.2.7"+end,true)==null;
        assert Route.parse("ROUTE USB 53764"+ticket,true)==null;
        for(String port:new String[]{"-1","0","80","999999","1234/path","65536"})
            assert Route.parse("ROUTE USB "+port+end,true)==null;
        for(String ip:new String[]{"localhost","192.168.0.1:12","127.0.0.1","172.32.0.1","192.168.2.256","8.8.8.8","10.0.01.1"})
            assert Route.parse("ROUTE WIFI "+ip+end,false)==null;
        String hex=new String(new char[64]).replace((char)0,'a');
        String offer="PAIR39 10.1.2.3 "+hex+" "+hex;
        assert Route.pairOffer(offer,true)!=null;
        assert Route.pairOffer(offer,false)==null;
        assert Route.pairOffer(offer+" extra",true)==null;
        assert Route.pairOffer(offer.substring(0,offer.length()-1),true)==null;
        assert Route.pairOffer(offer.replace("10.1.2.3","8.8.8.8"),true)==null;
        Route old=new Route("session","192.168.0.2",4567,true,null);
        Route next=new Route(old.session,null,4031,old.nativeMode,old);
        assert next.previous.wireless()&&!next.wireless()&&next.nativeMode&&next.session.equals(old.session);
        System.out.println("Route destination, direction, port, paired network and rollback checks passed.");
    }
}
