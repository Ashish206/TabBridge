package local.tabbridge.viewer;

import android.app.AlertDialog;
import android.content.*;
import android.net.*;
import android.os.*;
import android.provider.Settings;
import android.widget.Toast;

// No access to network names, credentials or location. A local Wi-Fi network
// works without Internet. A successful signed probe still decides reachability.
final class WifiSetup {
    static final String GUIDE="Connect this device to the same Wi-Fi as your Mac. If your Mac uses Ethernet, use the same local network.";
    static boolean connected(Context c){
        ConnectivityManager cm=c.getSystemService(ConnectivityManager.class);
        try{
            for(Network n:cm.getAllNetworks()){
                NetworkCapabilities caps=cm.getNetworkCapabilities(n);
                if(caps!=null&&(caps.hasTransport(NetworkCapabilities.TRANSPORT_WIFI)||caps.hasTransport(NetworkCapabilities.TRANSPORT_ETHERNET)))return true;
            }
        }catch(RuntimeException ignored){return true;} // Let the signed probe decide.
        return false;
    }
    static void open(Viewer app){
        if(Build.VERSION.SDK_INT>=29)try{
            app.startActivity(new Intent(Settings.Panel.ACTION_WIFI));return;
        }catch(ActivityNotFoundException|SecurityException ignored){}
        try{app.startActivity(new Intent(Settings.ACTION_WIFI_SETTINGS));}
        catch(ActivityNotFoundException|SecurityException ignored){
            Toast.makeText(app,"Open Settings → Wi-Fi, then return to TabBridge.",Toast.LENGTH_LONG).show();
        }
    }
    static void prompt(Touch owner,boolean retry){
        Viewer app=owner.app;
        if(owner.stop||app.touch!=owner||!app.foreground||owner.wifiPrompt||!app.trustedUsb||app.wifi!=null)return;
        owner.wifiPrompt=true;
        new AlertDialog.Builder(app).setTitle(connected(app)?"Check your Wi-Fi":"Connect to Wi-Fi")
            .setMessage(GUIDE+"\n\nKeep USB connected. Return here after choosing the network and tap Switch.")
            .setOnDismissListener(d->owner.wifiPrompt=false)
            .setNegativeButton("Stay on USB",null)
            .setPositiveButton("Wi-Fi settings",(d,i)->{owner.offerRetry=true;open(app);})
            .setNeutralButton(retry?"Retry":"Switch",(d,i)->{
                if(connected(app))owner.switchRequested=true;
                else{owner.offerRetry=true;open(app);}
            }).show();
    }
    static void confirmPair(Touch owner,String line){
        Viewer app=owner.app;
        String[] p=Route.pairOffer(line,app.trustedUsb&&app.wifi==null);
        if(p==null||owner.stop||owner!=app.touch||!app.foreground||app.changingRoute)return;
        if(!connected(app)){owner.pairReply="CANCEL39 "+p[3];prompt(owner,false);return;}
        if(owner.trustDialog!=null)owner.trustDialog.dismiss();
        owner.trustDialog=new AlertDialog.Builder(app).setTitle("Pair and switch to Wi-Fi?")
            .setMessage("Only tap Pair if you requested this switch in TabBridge. Your other Macs stay saved. Keep USB connected until Wi-Fi is confirmed.\n\n"+p[1]+"  •  "+p[2].substring(0,12))
            .setCancelable(false)
            .setNegativeButton("Stay on USB",(d,i)->owner.pairReply="CANCEL39 "+p[3])
            .setPositiveButton("Pair",(d,i)->{
                if(owner.stop||app.touch!=owner||!app.foreground)return;
                Wireless pairing=new Wireless(app,p[1]);
                Toast.makeText(app,"Pairing… Keep the cable connected.",Toast.LENGTH_SHORT).show();
                new Thread(()->{
                    boolean ok=pairing.enroll(p[1],p[2],p[3]);
                    pairing.close();
                    if(ok)owner.identity=Wireless.identity(app);
                    owner.pairReply=(ok?"PAIRED39 ":"FAILED39 ")+p[3];
                    if(!ok)app.runOnUiThread(()->prompt(owner,true));
                },"TB USB pairing").start();
            }).show();
        AlertDialog current=owner.trustDialog;
        owner.postDelayed(()->{if(current.isShowing())current.dismiss();},90000);
    }
}
