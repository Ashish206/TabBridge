package local.tabbridge.viewer;

import android.app.AlertDialog;
import android.content.*;
import android.graphics.Color;
import android.graphics.drawable.GradientDrawable;
import android.os.*;
import android.util.Base64;
import android.view.*;
import android.widget.*;
import java.io.*;
import java.net.Socket;
import java.nio.charset.StandardCharsets;

final class QuickMenu {
    final Viewer app;
    final Touch owner;
    final Button handle;
    AlertDialog dialog;
    boolean working,usbShown;
    final Runnable fade;
    QuickMenu(Touch touch){
        owner=touch;app=touch.app;
        handle=new Button(app);handle.setText("•••");handle.setTextSize(16);
        handle.setContentDescription("TabBridge controls");handle.setAllCaps(false);
        handle.setTextColor(Color.WHITE);handle.setPadding(0,0,0,0);
        handle.setFocusable(true);handle.setElevation(touch.dp(4));
        GradientDrawable shape=new GradientDrawable();shape.setColor(0xe9172e46);shape.setCornerRadius(touch.dp(24));
        shape.setStroke(touch.dp(1),0xff7cdddc);handle.setBackground(shape);
        FrameLayout.LayoutParams p=new FrameLayout.LayoutParams(touch.dp(48),touch.dp(48),Gravity.END|Gravity.CENTER_VERTICAL);
        p.rightMargin=touch.dp(8);touch.addView(handle,p);
        refreshVisibility();
        fade=()->{if(!handle.isFocused())handle.setAlpha(.38f);};
        handle.setOnClickListener(v->open());
        handle.setOnFocusChangeListener((v,f)->handle.setAlpha(f?1f:.38f));
        handle.postDelayed(fade,3000);
    }
    static boolean hidden(Viewer app){
        return app.getSharedPreferences("setup",0).getBoolean("hideFloatingIcon",false);
    }
    static String visibilityAction(Viewer app){
        return hidden(app)?"Show floating icon":"Hide floating icon";
    }
    static void toggleVisibility(Viewer app){
        boolean hide=!hidden(app);
        app.getSharedPreferences("setup",0).edit().putBoolean("hideFloatingIcon",hide).apply();
        if(app.touch!=null)app.touch.quick.refreshVisibility();
        Toast.makeText(app,hide?"Icon hidden. Press Back or TV OK to show controls.":"Floating icon enabled",Toast.LENGTH_LONG).show();
    }
    void refreshVisibility(){
        handle.setVisibility(hidden(app)?View.GONE:View.VISIBLE);
        handle.setAlpha(1);
    }
    boolean hit(float x,float y){
        return handle.getVisibility()==View.VISIBLE&&x>=handle.getLeft()&&x<handle.getRight()&&y>=handle.getTop()&&y<handle.getBottom();
    }
    void close(){handle.removeCallbacks(fade);if(dialog!=null)dialog.dismiss();}
    void toast(String s){if(!owner.stop&&app.foreground)Toast.makeText(app,s,Toast.LENGTH_LONG).show();}
    void cable(boolean present){
        if(present&&!usbShown)toast("USB detected. Open ••• to switch if this is your device.");
        usbShown=present;
    }
    void open(){
        if(owner.stop||!app.foreground||dialog!=null&&dialog.isShowing())return;
        handle.setAlpha(1);handle.postDelayed(fade,2400);
        boolean wifi=app.wifi!=null;
        String[] items={owner.enabled?"Keyboard & shortcuts":"Keyboard  ·  Touch access needed",
            wifi?"Switch to USB-C"+(usbShown?"  ·  Detected":""):"Switch to Wi-Fi",
            app.mic!=null?"Stop microphone":app.hasMic()?"Microphone":"Microphone unavailable",
            "Audio volume","Shared clipboard","Performance",visibilityAction(app),"Help & support","Disconnect"};
        dialog=new AlertDialog.Builder(app).setTitle("TabBridge   /   "+(wifi?"Wi-Fi":"USB-C"))
          .setItems(items,(d,i)->{
            switch(i){
                case 0: if(owner.enabled)handle.postDelayed(()->owner.keyboard(true),180);
                    else toast("On Mac, open Audio & Touch and enable Touch control. Choose Fix permission if shown.");break;
                case 1: if(owner.link!=null)owner.link.performClick();else toast("Connect from the TabBridge Mac app.");break;
                case 2: if(app.hasMic())app.micToggle();else toast("No microphone detected on this device.");break;
                case 3: ((android.media.AudioManager)app.getSystemService(Context.AUDIO_SERVICE)).adjustStreamVolume(
                    android.media.AudioManager.STREAM_MUSIC,android.media.AudioManager.ADJUST_SAME,android.media.AudioManager.FLAG_SHOW_UI);break;
                case 4: clipboard();break;
                case 5: stats();break;
                case 6: toggleVisibility(app);break;
                case 7: Support.show(app);break;
                case 8: disconnect();break;
            }
          }).setNegativeButton("Close",null).show();
    }
    void disconnect(){
        new AlertDialog.Builder(app).setTitle("End this display session?")
          .setMessage("Your pairing and display preferences will stay saved.")
          .setNegativeButton("Cancel",null).setPositiveButton("Disconnect",(d,i)->{
              app.stopMic();request("LEAVE",result->{
                  if(app.wifi!=null)app.wifi.home();else app.finish();
              });
          }).show();
    }
    interface Result{void accept(String value);}
    void request(String action,Result done){
        if(working){toast("Please wait for the current request.");return;}
        if(app.wifi==null&&!app.trustedUsb){toast("Use the TabBridge app to connect.");return;}
        working=true;
        new Thread(()->{
            String result="NO";
            try(Socket socket=app.socket()){
                socket.setSoTimeout(3500);
                app.get(socket,"/tools/"+app.key);
                BufferedReader in=new BufferedReader(new InputStreamReader(socket.getInputStream(),"US-ASCII"));
                String line=in.readLine();
                if(line==null||!line.contains(" 200 "))throw new IOException();
                for(int i=0;i<24;i++){line=in.readLine();if(line==null)throw new IOException();if(line.isEmpty())break;}
                if(!app.foreground||owner.stop)throw new IOException();
                socket.getOutputStream().write((action+"\n").getBytes("US-ASCII"));
                StringBuilder value=new StringBuilder();
                for(int i=0;i<21856;i++){int c=in.read();if(c=='\n'){result=value.toString();break;}
                    if(c<32||c>126)break;value.append((char)c);}
            }catch(Exception ignored){}
            String answer=result;
            app.runOnUiThread(()->{working=false;if(!owner.stop&&app.foreground&&app.touch==owner)done.accept(answer);});
        },"TabBridge controls").start();
    }
    static String decode(String line){
        try{return new String(Base64.decode(line.substring(5),Base64.NO_WRAP),StandardCharsets.UTF_8);}
        catch(RuntimeException e){return "";}
    }
    void stats(){
        AlertDialog panel=new AlertDialog.Builder(app).setTitle("Live performance").setMessage("Measuring…")
            .setNegativeButton("Done",null).show();
        Runnable tick=new Runnable(){public void run(){
            if(!panel.isShowing()||owner.stop||!app.foreground)return;
            if(working){handle.postDelayed(this,500);return;}
            request("STATS",s->{
                if(!panel.isShowing())return;
                panel.setMessage(s.startsWith("INFO ")?decode(s)+"\n\nStill screens may draw zero frames. ACK includes the Viewer reply. Skips count superseded captures.":"Open TabBridge 1.1.0 on your Mac to see live data.");
                if(s.startsWith("INFO "))handle.postDelayed(this,1500);
            });
        }};tick.run();
    }
    void clipboard(){
        new AlertDialog.Builder(app).setTitle("Share plain text")
          .setMessage("First enable Shared Clipboard on Mac Home. Up to 16 KB. This replaces the receiving clipboard. Avoid passwords and private data.")
          .setPositiveButton("From Mac",(d,i)->handle.post(()->transfer(false)))
          .setNeutralButton("To Mac",(d,i)->handle.post(()->transfer(true)))
          .setNegativeButton("Cancel",null).show();
    }
    void transfer(boolean send){
        if(!app.foreground||owner.stop)return;
        if(!app.hasWindowFocus()){handle.postDelayed(()->{if(app.hasWindowFocus())transfer(send);else toast("Return to Viewer and try again.");},300);return;}
        ClipboardManager cb=(ClipboardManager)app.getSystemService(Context.CLIPBOARD_SERVICE);
        String command="READ";
        if(send){
            ClipData clip=cb.getPrimaryClip();
            CharSequence txt=clip==null||clip.getItemCount()==0?null:clip.getItemAt(0).getText();
            if(txt==null||txt.length()==0){toast("Copy some plain text on Android first.");return;}
            byte[] bytes=txt.toString().getBytes(StandardCharsets.UTF_8);
            if(bytes.length>16384){toast("Text exceeds 16 KB.");return;}
            command="WRITE "+Base64.encodeToString(bytes,Base64.NO_WRAP);
        }
        request(command,s->{
            if(s.startsWith("TEXT ")&&!send&&app.hasWindowFocus()){
                String text=decode(s);if(!text.isEmpty()){cb.setPrimaryClip(ClipData.newPlainText("TabBridge",text));toast("Copied from Mac");return;}
            }
            toast(s.equals("OK")?"Copied to Mac":s.equals("EMPTY")?"Copy plain text first.":s.equals("LONG")?"Text exceeds 16 KB.":
                s.equals("DISABLED")?"Enable Shared Clipboard in TabBridge Home on your Mac.":"Transfer unavailable. Check both apps and try again.");
        });
    }
}
