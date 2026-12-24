package local.tabbridge.viewer;
import android.app.AlertDialog;
import android.content.SharedPreferences;
import android.widget.*;
import java.util.*;

// The full pinned certificate identifies a Mac, even when its local address changes.
final class SavedMacs {
    // Only a local user action can request a mic-enabled saved connection.
    private static String pendingPin;
    private static long pendingUntil;
    static boolean consumeConnect(String pin){
        boolean ok=pin.equals(pendingPin)&&android.os.SystemClock.elapsedRealtime()<pendingUntil;
        pendingPin=null;pendingUntil=0;return ok;
    }
    static synchronized void migrate(SharedPreferences p){
        String pin=p.getString("pin",""),alias=p.getString("alias","");
        if(pin.length()==64&&!alias.isEmpty()&&!p.contains("key."+pin))
            p.edit().putString("key."+pin,alias).putString("addr."+pin,p.getString("ip","")).apply();
    }
    static synchronized boolean save(SharedPreferences p,String ip,String pin,String alias){
        migrate(p);
        String old=p.getString("key."+pin,"");
        boolean ok=p.edit().putString("key."+pin,alias).putString("addr."+pin,ip)
            .putString("pin",pin).putString("alias",alias).putString("ip",ip).commit();
        if(ok&&!old.isEmpty()&&!old.equals(alias))try{Wireless.storage().deleteEntry(old);}catch(Exception ignored){}
        return ok;
    }
    static synchronized void update(SharedPreferences p,String pin,String ip,boolean used){
        if(!pin.equals(p.getString("pin","")))return;
        SharedPreferences.Editor e=p.edit().putString("ip",ip).putString("addr."+pin,ip);
        if(used)e.putLong("last."+pin,System.currentTimeMillis());
        e.apply();
    }
    static void show(Wireless w){
        if(w.stopped||w.streaming||w.joining||w.pendingPair!=null)return;
        SharedPreferences p=w.pref;migrate(p);
        ArrayList<String> keys=new ArrayList<>();
        for(String k:p.getAll().keySet())if(k.startsWith("key.")&&k.length()==68)keys.add(k.substring(4));
        keys.sort((a,b)->Long.compare(p.getLong("last."+b,0),p.getLong("last."+a,0)));
        ArrayList<String> labels=new ArrayList<>();
        for(String key:keys){
            long t=p.getLong("last."+key,0);
            labels.add((key.equals(w.pin)?"✓  ":"")+p.getString("name."+key,"Mac")+"  ·  "+key.substring(0,6).toUpperCase(Locale.US)+"   /   "+p.getString("addr."+key,"")+
                (t>0?"\nLast used  "+java.text.DateFormat.getDateTimeInstance(2,3).format(new Date(t)):"\nPaired"));
        }
        labels.add("＋  Add a Mac over Wi-Fi");
        new AlertDialog.Builder(w.app).setTitle("My Devices").setItems(labels.toArray(new String[0]),(d,i)->{
            if(w.joining||w.stopped||w.streaming)return;
            if(i==keys.size()){new DirectPair(w).choose();return;}
            String key=keys.get(i),alias=p.getString("key."+key,""),ip=p.getString("addr."+key,"");
            new AlertDialog.Builder(w.app).setTitle(p.getString("name."+key,"Mac")+"  ·  "+key.substring(0,6).toUpperCase(Locale.US))
                .setMessage("Choose Setup → My Devices on this Mac and select this Android device. Connect shares the microphone if permission is granted.")
                .setPositiveButton("Connect",(x,m)->{
                    if(w.joining||w.stopped||w.streaming||alias.isEmpty())return;
                    if(save(p,ip,key,alias)){pendingPin=key;pendingUntil=android.os.SystemClock.elapsedRealtime()+5000;w.home();}
                }).setNeutralButton("Forget…",(x,m)->new AlertDialog.Builder(w.app)
                .setTitle("Forget this Mac?").setMessage("To reconnect later you will need to pair again.")
                .setNegativeButton("Cancel",null).setPositiveButton("Forget",(a,b)->{
                    if(w.joining||w.stopped||w.streaming)return;
                    SharedPreferences.Editor e=p.edit().remove("key."+key).remove("addr."+key).remove("last."+key).remove("name."+key);
                    if(key.equals(w.pin))e.remove("alias").remove("ip").remove("pin");
                    if(e.commit())try{Wireless.storage().deleteEntry(alias);}catch(Exception ignored){}
                    w.home();
                }).show()).setNegativeButton("Rename…",(x,m)->{
                    EditText field=new EditText(w.app);field.setSingleLine(true);field.setHint("Work Mac");
                    field.setFilters(new android.text.InputFilter[]{new android.text.InputFilter.LengthFilter(36)});
                    field.setText(p.getString("name."+key,""));
                    new AlertDialog.Builder(w.app).setTitle("Name this Mac").setView(field)
                        .setNegativeButton("Cancel",null).setPositiveButton("Save",(dg,idx)->{
                            String name=field.getText().toString().trim();
                            if(!name.isEmpty()){p.edit().putString("name."+key,name).apply();show(w);}
                        }).show();
                }).show();
        }).setNegativeButton("Done",null).show();
    }
}
