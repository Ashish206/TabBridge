package local.tabbridge.viewer;

import android.app.AlertDialog;
import android.content.Context;
import android.net.nsd.*;
import android.os.*;
import android.security.keystore.*;
import android.util.Base64;
import android.view.*;
import android.widget.*;
import java.io.*;
import java.net.*;
import java.security.*;
import java.security.spec.ECGenParameterSpec;
import java.security.cert.CertificateException;
import java.security.cert.X509Certificate;
import java.util.*;
import java.util.concurrent.*;
import javax.net.ssl.*;

final class DirectPair {
    final Wireless owner;
    final Viewer app;
    final Set<String> found=new HashSet<>();
    volatile boolean ended;
    volatile SSLSocket socket;
    volatile String observed;
    AlertDialog dialog;
    DirectPair(Wireless w){owner=w;app=w.app;}
    void choose(){
        if(owner.joining||owner.streaming||owner.stopped)return;
        if(!WifiSetup.connected(app)){WifiSetup.open(app);return;}
        owner.joining=true;owner.direct=this;
        LinearLayout box=new LinearLayout(app);box.setOrientation(LinearLayout.VERTICAL);
        box.setPadding(owner.dp(22),0,owner.dp(22),0);
        TextView label=new TextView(app);
        label.setText("On your Mac choose Wi-Fi → Pair over Wi-Fi. Select its address below or enter it manually."+(!owner.alias.isEmpty()?" Your other Macs stay saved.":""));
        box.addView(label);
        EditText ip=new EditText(app);ip.setHint("Mac IP address");ip.setSingleLine();
        ip.setInputType(android.text.InputType.TYPE_CLASS_NUMBER|android.text.InputType.TYPE_NUMBER_FLAG_DECIMAL);
        ip.setKeyListener(android.text.method.DigitsKeyListener.getInstance("0123456789."));
        box.addView(ip);
        LinearLayout list=new LinearLayout(app);list.setOrientation(LinearLayout.VERTICAL);box.addView(list);
        ScrollView scroll=new ScrollView(app);scroll.addView(box);
        dialog=new AlertDialog.Builder(app).setTitle("Pair over Wi-Fi").setView(scroll)
          .setPositiveButton("Continue",null).setNegativeButton("Cancel",(d,i)->cancel())
          .setOnCancelListener(d->cancel()).show();
        dialog.getButton(-1).setOnClickListener(v->{
            String address=ip.getText().toString().trim();
            if(!Wireless.valid(address)){ip.setError("Enter the local IPv4 address shown on the Mac.");return;}
            begin(address);
        });
        NsdManager n=app.getSystemService(NsdManager.class);
        NsdManager.DiscoveryListener search=new NsdManager.DiscoveryListener(){
            public void onDiscoveryStarted(String t){}
            public void onDiscoveryStopped(String t){}
            public void onStartDiscoveryFailed(String t,int e){}
            public void onStopDiscoveryFailed(String t,int e){}
            public void onServiceLost(NsdServiceInfo i){}
            public void onServiceFound(NsdServiceInfo i){
                if(ended||!i.getServiceName().startsWith("TB-"))return;
                try{n.resolveService(i,new NsdManager.ResolveListener(){
                    public void onResolveFailed(NsdServiceInfo a,int e){}
                    public void onServiceResolved(NsdServiceInfo a){
                        if(a.getHost()==null||a.getPort()!=48524)return;
                        String address=a.getHost().getHostAddress();
                        owner.ui(()->{
                            if(ended||!dialog.isShowing()||!Wireless.valid(address)||found.size()>=8||!found.add(address))return;
                            Button b=new Button(app);b.setAllCaps(false);b.setText("Mac   ·   "+address);
                            b.setOnClickListener(v->begin(address));list.addView(b);
                            if(found.size()==1&&ip.length()==0)b.requestFocus();
                        });
                    }
                });}catch(Exception ignored){}
            }
        };
        dialog.setOnDismissListener(d->{try{n.stopServiceDiscovery(search);}catch(Exception ignored){}});
        try{n.discoverServices("_tabbridge._tcp.",NsdManager.PROTOCOL_DNS_SD,search);}catch(Exception ignored){}
    }
    void cancel(){
        ended=true;
        if(dialog!=null)dialog.dismiss();
        SSLSocket s=socket;
        if(s!=null)new Thread(()->{try{s.close();}catch(IOException ignored){}}).start();
        if(owner.direct==this){owner.direct=null;owner.joining=false;}
    }
    void begin(String ip){
        if(ended||!dialog.isShowing()||!app.foreground)return;
        dialog.dismiss();
        owner.title.setText("Contacting your Mac…");
        owner.detail.setText("Make sure Pair over Wi-Fi is open on "+ip+".");
        Display display=app.getWindowManager().getDefaultDisplay();
        android.graphics.Point size=new android.graphics.Point();display.getRealSize(size);
        int hz=Math.round(display.getRefreshRate());
        Display.Mode active=display.getMode();
        for(Display.Mode mode:display.getSupportedModes())
            if(mode.getPhysicalWidth()==active.getPhysicalWidth()&&mode.getPhysicalHeight()==active.getPhysicalHeight())
                hz=Math.max(hz,Math.round(mode.getRefreshRate()));
        String model=Build.MODEL.replaceAll("[^a-zA-Z0-9._-]","_");
        if(model.isEmpty())model="Android";
        String details=Math.max(size.x,size.y)+" "+Math.min(size.x,size.y)+" "+Math.min(240,hz)+" "+model.substring(0,Math.min(32,model.length()));
        owner.workers.execute(()->exchange(ip,details));
    }
    // Certificate discovery only. Reject the first handshake; never exchange
    // app data until a separate connection checks the full captured pin.
    void discover(String ip)throws Exception{
        SSLContext ctx=SSLContext.getInstance("TLS");
        ctx.init(null,new TrustManager[]{new X509TrustManager(){
            public X509Certificate[] getAcceptedIssuers(){return new X509Certificate[0];}
            public void checkClientTrusted(X509Certificate[] c,String a)throws CertificateException{throw new CertificateException();}
            public void checkServerTrusted(X509Certificate[] c,String a)throws CertificateException{
                if(c.length==0)throw new CertificateException();
                c[0].checkValidity();
                try{observed=Wireless.hex(MessageDigest.getInstance("SHA-256").digest(c[0].getEncoded()));}
                catch(NoSuchAlgorithmException e){throw new CertificateException(e);}
                throw new CertificateException("Discovery only");
            }
        }},null);
        try(SSLSocket s=(SSLSocket)ctx.getSocketFactory().createSocket()){
            socket=s;s.setSoTimeout(4000);s.connect(new InetSocketAddress(ip,48524),3000);
            try{s.startHandshake();}catch(IOException expected){if(observed==null)throw expected;}
        }
        if(observed==null||ended)throw new IOException();
    }
    void exchange(String ip,String details){
        String name="tb-"+UUID.randomUUID();
        boolean saved=false,reused=false;
        try{
            discover(ip);
            SavedMacs.migrate(owner.pref);
            String previous=owner.pref.getString("key."+observed,"");
            KeyPair pair;
            KeyStore store=Wireless.storage();
            if(!previous.isEmpty()&&store.isKeyEntry(previous)){
                name=previous;reused=true;
                pair=new KeyPair(store.getCertificate(name).getPublicKey(),(PrivateKey)store.getKey(name,null));
            }else{
                KeyPairGenerator g=KeyPairGenerator.getInstance("EC","AndroidKeyStore");
                g.initialize(new KeyGenParameterSpec.Builder(name,KeyProperties.PURPOSE_SIGN).setAlgorithmParameterSpec(new ECGenParameterSpec("secp256r1")).setDigests(KeyProperties.DIGEST_SHA256).build());
                pair=g.generateKeyPair();
            }
            byte[] encoded=pair.getPublic().getEncoded();
            String point=Base64.encodeToString(Arrays.copyOfRange(encoded,encoded.length-65,encoded.length),2);
            try(SSLSocket s=(SSLSocket)Wireless.pinned(observed).createSocket()){
                socket=s;if(ended)throw new IOException();
                s.setSoTimeout(5000);s.connect(new InetSocketAddress(ip,48524),3000);s.startHandshake();
                String challenge=Wireless.line(s);if(!challenge.matches("TB33 [a-f0-9]{64}"))throw new IOException();
                String op="DIRECT40 "+observed+" "+point+" "+details;
                byte[] message=(challenge+"\n"+op).getBytes("US-ASCII");
                Signature signing=Signature.getInstance("SHA256withECDSA");signing.initSign(pair.getPrivate());signing.update(message);
                OutputStream out=s.getOutputStream();
                out.write((op+"\n"+Base64.encodeToString(signing.sign(),2)+"\n").getBytes("US-ASCII"));
                if(!Wireless.line(s).equals("COMPARE"))throw new IOException();
                String digits=Wireless.hex(MessageDigest.getInstance("SHA-256").digest(message)).toUpperCase(Locale.US);
                String code=digits.substring(0,4)+"  "+digits.substring(4,8)+"  "+digits.substring(8,12);
                ArrayBlockingQueue<Boolean> choice=new ArrayBlockingQueue<>(1);
                owner.ui(()->{
                    if(ended||!app.foreground){choice.offer(false);return;}
                    dialog=new AlertDialog.Builder(app).setTitle(code)
                        .setMessage("Compare all 12 characters on your Mac and Android. Only approve if they match on both screens. Then click Codes match on your Mac.")
                        .setNegativeButton("Cancel",(d,i)->choice.offer(false))
                        .setOnCancelListener(d->choice.offer(false))
                        .setPositiveButton("Codes match",(d,i)->{
                            owner.title.setText("Confirm on your Mac");owner.detail.setText(code);choice.offer(true);
                        }).show();
                });
                if(!Boolean.TRUE.equals(choice.poll(90,TimeUnit.SECONDS))||ended||!app.foreground)throw new IOException();
                out.write("MATCH\n".getBytes("US-ASCII"));s.setSoTimeout(92000);
                if(!Wireless.line(s).equals("APPROVED")||ended||!app.foreground)throw new IOException();
                out.write("READY\n".getBytes("US-ASCII"));s.setSoTimeout(5000);
                if(!Wireless.line(s).equals("PAIRED"))throw new IOException();
                if(!SavedMacs.save(owner.pref,ip,observed,name))throw new IOException();
                saved=true;

            }
        }catch(Exception ignored){}finally{
            if(!saved&&!reused)try{Wireless.storage().deleteEntry(name);}catch(Exception ignored){}
            final boolean ok=saved;
            owner.ui(()->{
                if(ended)return;
                cancel();
                if(ok){Toast.makeText(app,"Paired. Tap Connect when your Mac is online.",Toast.LENGTH_LONG).show();owner.home();}
                else new AlertDialog.Builder(app).setTitle("Not paired")
                    .setMessage("On your Mac, choose Wi-Fi → Pair over Wi-Fi again. Check the address, the network and both codes.")
                    .setNegativeButton("Close",null).setPositiveButton("Try again",(d,i)->new DirectPair(owner).choose()).show();
            });
        }
    }
}
