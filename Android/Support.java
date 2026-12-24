package local.tabbridge.viewer;

import android.app.AlertDialog;
import android.content.*;
import android.net.Uri;
import android.os.Build;
import android.widget.Toast;
import java.io.*;
import java.net.*;


final class Support {
    static final String BASE="https://github.com/Ashish206/TabBridge";
    static void browse(Viewer v,String path){
        try{v.startActivity(new Intent(Intent.ACTION_VIEW,Uri.parse(BASE+path)));}
        catch(ActivityNotFoundException e){notify(v,"Open "+BASE+path+" in a browser.");}
    }
    static void notify(Viewer v,String msg){if(v.foreground&&!v.isFinishing())Toast.makeText(v,msg,Toast.LENGTH_LONG).show();}
    static void show(Viewer v){
        SharedPreferences p=v.getSharedPreferences("setup",0);
        boolean weekly=p.getBoolean("weekly",false);
        new AlertDialog.Builder(v).setTitle("Help & support   /   1.1.0")
            .setItems(new String[]{"Illustrated guide","Troubleshoot","Report a bug","Check GitHub for updates","Weekly checks   ·   "+(weekly?"On":"Off"),QuickMenu.visibilityAction(v)},(d,i)->{
                if(i==0)v.guide();
                if(i==1)new AlertDialog.Builder(v).setTitle("Connection check")
                    .setMessage("Local network   ·   "+(WifiSetup.connected(v)?"Connected":"Disconnected")+
                        "\nMicrophone   ·   "+(!v.hasMic()?"Unavailable":v.micGranted()?"Allowed":"Off")+
                        "\n\nWi-Fi   Join the same network and select this device in My Devices on Mac. Close the device list before connecting.\n\nUSB   Unlock Android, enable USB debugging and approve your Mac.\n\nTouch   On the Mac open Audio & Touch → Fix permission. The ••• menu also works without touch access.\n\nPicture   Try WebView, Auto resolution and Crisp & Clear.")
                    .setPositiveButton("Done",null).setNeutralButton("Wi-Fi settings",(x,j)->WifiSetup.open(v)).show();
                if(i==2){
                    String report="Viewer 1.1.0 · Android "+Build.VERSION.RELEASE+"\n"+(v.touch==null?"No desktop":(v.wifi!=null?"Wi-Fi":"USB-C")+" · "+(v.web==null?"Native":"WebView"));
                    new AlertDialog.Builder(v).setTitle("Report a bug").setMessage(report+"\n\nCopy these details and describe the steps. GitHub issues are public. Review before submitting.")
                        .setPositiveButton("Open GitHub",(x,j)->browse(v,"/issues/new/choose"))
                        .setNeutralButton("Copy details",(x,j)->((ClipboardManager)v.getSystemService(Context.CLIPBOARD_SERVICE)).setPrimaryClip(ClipData.newPlainText("TabBridge",report)))
                        .setNegativeButton("Cancel",null).show();
                }
                if(i==3)check(v,true);
                if(i==5)QuickMenu.toggleVisibility(v);
                if(i==4){p.edit().putBoolean("weekly",!weekly).apply();notify(v,weekly?"Weekly checks off":"Checks GitHub weekly while Viewer is open. Installation stays manual.");if(!weekly)check(v,false);}
            }).setNegativeButton("Close",null).show();
    }
    static void check(Viewer v,boolean manual){
        SharedPreferences p=v.getSharedPreferences("setup",0);
        long now=System.currentTimeMillis();
        if(v.checking||!manual&&(!p.getBoolean("weekly",false)||now-p.getLong("checked",0)<604800000L))return;
        if(manual)notify(v,"Checking GitHub…");
        v.checking=true;p.edit().putLong("checked",now).apply();
        new Thread(()->{
            String tag=null;
            HttpURLConnection c=null;
            try{
                c=(HttpURLConnection)new URL("https://raw.githubusercontent.com/Ashish206/TabBridge/main/downloads/SHA256SUMS.txt").openConnection();
                c.setConnectTimeout(6000);c.setReadTimeout(6000);c.setInstanceFollowRedirects(false);
                c.setRequestProperty("User-Agent","TabBridge-Viewer/1.1.0");
                try(InputStream in=c.getInputStream()){
                    ByteArrayOutputStream out=new ByteArrayOutputStream();byte[] b=new byte[4096];
                    for(int n;(n=in.read(b))>0;){if(out.size()+n>65536)throw new IOException();out.write(b,0,n);}
                    tag=SessionPolicy.published(out.toString("UTF-8"));
                }
            }catch(Exception ignored){}finally{if(c!=null)c.disconnect();}
            String found=tag;v.runOnUiThread(()->{
                v.checking=false;
                if(!v.foreground||v.isFinishing()||v.isDestroyed())return;
                if(SessionPolicy.newer(found))new AlertDialog.Builder(v).setTitle("TabBridge "+found+" available")
                    .setMessage("Review the release notes on GitHub before updating both apps.")
                    .setPositiveButton("View release",(d,i)->browse(v,"#downloads")).setNegativeButton("Later",null).show();
                else if(manual)notify(v,found==null?"Couldn’t check GitHub. Try again later.":"No newer stable release.");
            });
        },"TabBridge releases").start();
    }
}
