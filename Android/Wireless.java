package local.tabbridge.viewer;
import android.app.AlertDialog;
import android.content.*;
import android.graphics.Color;
import android.net.nsd.*;
import android.security.keystore.*;
import android.util.Base64;
import android.view.*;
import android.widget.*;
import java.io.*;
import java.net.*;
import java.security.*;
import java.security.cert.*;
import java.security.spec.*;
import java.util.*;
import java.util.concurrent.*;
import javax.net.ssl.*;

// Persistent identity stays inside AndroidKeyStore. All network sockets verify
// the entire certificate fingerprint supplied during the physical USB pairing.
final class Wireless {
    final Viewer app;
    final SharedPreferences pref;
    final TextView title,detail;
    final Button connect;
    TextView micNote;
    Button networks,nearby;
    DirectPair direct;
    boolean prompting,hadWifi; long connectUntil;
    static final class Recovery {
        final String pin,key;final long until;
        Recovery(String pin,String key){this.pin=pin;this.key=key;until=android.os.SystemClock.elapsedRealtime()+42000;}
    }
    Recovery retry;
    Button cancelRetry;
    void recover(){
        if(stopped)return;
        if(app.foreground&&app.returnRoute==null&&session!=null)app.recovery=new Recovery(pin,session);
        home();
    }
    String[] pendingPair;
    final android.os.Handler refresh=new android.os.Handler(android.os.Looper.getMainLooper());
    boolean micRequested;
    final ExecutorService workers=Executors.newCachedThreadPool();
    final Set<Socket> sockets=Collections.newSetFromMap(new ConcurrentHashMap<Socket,Boolean>());
    final Semaphore slots=new Semaphore(10);
    volatile boolean stopped,streaming,joining;
    volatile String address,pin,alias,session;
    volatile SSLSocketFactory factory;
    volatile ServerSocket proxy;
    NsdManager nsd;
    NsdManager.DiscoveryListener search;
    int misses;
    // A probe uses the existing pinned identity without replacing the
    // foreground desktop or starting discovery.
    Wireless(Viewer a,String ip){
        app=a;pref=a.getSharedPreferences("trusted",0);
        address=ip;pin=pref.getString("pin","");alias=pref.getString("alias","");
        title=detail=null;connect=null;
    }
    void resumeDesktop(Route route)throws IOException{
        session=route.session;
        proxy=new ServerSocket(0,12,InetAddress.getByName("127.0.0.1"));
        streaming=true;workers.execute(this::accept);
        app.display("http://127.0.0.1:"+proxy.getLocalPort()+"/#"+session,route.nativeMode);
        listen();
    }
    Wireless(Viewer a){
        app=a;pref=a.getSharedPreferences("trusted",0);
        address=pref.getString("ip","");pin=pref.getString("pin","");alias=pref.getString("alias","");
        SavedMacs.migrate(pref);
        Object retained=a.getLastNonConfigurationInstance();
        if(retained instanceof Recovery&&pin.equals(((Recovery)retained).pin))retry=(Recovery)retained;
        if(SavedMacs.consumeConnect(pin))connectUntil=android.os.SystemClock.elapsedRealtime()+30000;
        FrameLayout root=new FrameLayout(a);
        root.setBackground(new android.graphics.drawable.GradientDrawable(
            android.graphics.drawable.GradientDrawable.Orientation.TL_BR,new int[]{0xff122943,0xff0a1423,0xff0a1926}));
        LinearLayout layout=new LinearLayout(a);layout.setGravity(Gravity.CENTER);layout.setOrientation(LinearLayout.VERTICAL);
        layout.setPadding(dp(18),dp(16),dp(18),dp(16));
        int screenWidth=a.getResources().getDisplayMetrics().widthPixels;
        boolean wide=screenWidth>=dp(650);
        int pad=wide?Math.max(dp(20),(screenWidth-dp(880))/2):dp(12);
        layout.setPadding(pad,dp(32),pad,dp(32));
        LinearLayout identity=new LinearLayout(a);identity.setOrientation(LinearLayout.VERTICAL);identity.setGravity(Gravity.CENTER);
        identity.setPadding(dp(14),dp(14),wide?dp(42):dp(14),dp(14));
        if(wide)layout.setOrientation(LinearLayout.HORIZONTAL);
        layout.addView(identity,wide?new LinearLayout.LayoutParams(0,-2,1):new LinearLayout.LayoutParams(-1,-2));
        LinearLayout actions=new LinearLayout(a);actions.setOrientation(LinearLayout.VERTICAL);actions.setGravity(Gravity.CENTER);
        actions.setPadding(dp(14),dp(12),dp(14),dp(18));
        android.graphics.drawable.GradientDrawable panel=new android.graphics.drawable.GradientDrawable();
        panel.setColor(0xff142b41);panel.setCornerRadius(dp(24));panel.setStroke(dp(1),0xff304b63);
        actions.setBackground(panel);layout.addView(actions,new LinearLayout.LayoutParams(dp(320),-2));
        ImageView brand=new ImageView(a);brand.setImageDrawable(a.getApplicationInfo().loadIcon(a.getPackageManager()));
        brand.setContentDescription("TabBridge");identity.addView(brand,dp(92),dp(92));
        label(identity,"TabBridge    /    Wi-Fi    ·    1.1.0",15,0xff92dfef);
        title=label(identity,"Looking for your Mac…",29,Color.WHITE);title.setTypeface(android.graphics.Typeface.DEFAULT_BOLD);
        detail=label(identity,"Keep both devices on the same private network.",15,0xffbecadc);
        connect=action(actions,"Connect",0xff68edde,0xff042b30);
        connect.setOnClickListener(v->{retry=null;start(true);});
        cancelRetry=action(actions,"Cancel reconnect",0xff254763,Color.WHITE);
        cancelRetry.setEnabled(true);cancelRetry.setAlpha(1f);cancelRetry.setVisibility(View.GONE);
        cancelRetry.setOnClickListener(v->{retry=null;cancelRetry.setVisibility(View.GONE);title.setText("Looking for your Mac…");detail.setText(WifiSetup.GUIDE);});
        micNote=label(actions,"",13,0xffb3d7dd);
        nearby=action(actions,"Pair over Wi-Fi",0xff186055,0xffedfffa);
        nearby.setEnabled(true);nearby.setAlpha(1f);
        nearby.setOnClickListener(v->new DirectPair(this).choose());
        Button devices=action(actions,"My Devices",0xff254763,0xffe7f6ff);
        devices.setEnabled(true);devices.setAlpha(1f);devices.setOnClickListener(v->SavedMacs.show(this));
        networks=action(actions,"Wi-Fi settings",0xff254763,0xffe7f6ff);
        networks.setEnabled(true);networks.setAlpha(1f);
        networks.setOnClickListener(v->WifiSetup.open(a));
        updateMic();
        ScrollView page=new ScrollView(a);page.setFillViewport(true);page.addView(layout,new ScrollView.LayoutParams(-1,-2));
        root.addView(page,new FrameLayout.LayoutParams(-1,-1));
        Button info=new Button(a);info.setText("ⓘ  Help");info.setAllCaps(false);info.setTextSize(16);info.setTextColor(0xffe5f6ff);
        info.setContentDescription("Help, updates and feedback");info.setBackgroundColor(0);info.setPadding(0,0,0,0);
        info.setOnClickListener(v->Support.show(a));
        FrameLayout.LayoutParams corner=new FrameLayout.LayoutParams(dp(104),dp(52),Gravity.TOP|Gravity.END);
        corner.setMargins(0,dp(6),dp(12),0);root.addView(info,corner);a.setContentView(root);
        String ip=a.getIntent().getStringExtra("pairHost"), hash=a.getIntent().getStringExtra("pin"), ticket=a.getIntent().getStringExtra("ticket");
        a.getIntent().removeExtra("ticket");a.getIntent().removeExtra("pairHost");a.getIntent().removeExtra("pin");
        if(valid(ip)&&hash!=null&&hash.matches("[a-f0-9]{64}")&&ticket!=null&&ticket.matches("[a-f0-9]{64}")){
            pendingPair=new String[]{ip,hash,ticket};
        }else if(!alias.isEmpty())listen();
        refresh.post(new Runnable(){
            public void run(){
                if(stopped||streaming)return;
                if(app.foreground&&!joining){
                    networkState();
                    if(retry!=null){
                        long left=retry.until-android.os.SystemClock.elapsedRealtime();
                        if(left<=0){retry=null;title.setText("Reconnect timed out");detail.setText("Tap Connect to try again.");}
                        else{title.setText("Reconnecting…");detail.setText("Waiting for the same Mac   ·   "+((left+999)/1000)+" s");}
                    }
                    cancelRetry.setVisibility(retry!=null?View.VISIBLE:View.GONE);
                }
                refresh.postDelayed(this,1200);
            }
        });
    }
    boolean networkState(){
        if(networks==null||stopped||streaming||joining)return false;
        boolean online=WifiSetup.connected(app);
        nearby.setVisibility(online&&pendingPair==null&&!connect.isEnabled()?View.VISIBLE:View.GONE);
        networks.setText(online?"Wi-Fi settings":"Connect to Wi-Fi");
        if(!online||pendingPair!=null||alias.isEmpty()){
            connect.setEnabled(false);connect.setVisibility(View.GONE);micNote.setVisibility(View.GONE);
            if(!online){
                title.setText("Wi-Fi disconnected");detail.setText(WifiSetup.GUIDE);
                hadWifi=false;return false;
            }
            title.setText("Pair your Mac once");
            detail.setText(WifiSetup.GUIDE+" On Mac, open My Devices → Add device. Select your Mac here.");
            if(pendingPair!=null&&!prompting&&app.foreground&&!app.permissionPending){
                String[] p=pendingPair;prompting=true;
                new AlertDialog.Builder(app).setTitle("Trust this Mac for Wi-Fi?")
                    .setMessage("Approve only if you clicked Pair via USB on your Mac. Other saved Macs stay paired.\n\n"+p[0]+"  •  "+p[1].substring(0,12))
                    .setCancelable(false).setNegativeButton("Cancel",(d,i)->app.finish())
                    .setPositiveButton("Pair",(d,i)->{prompting=false;if(networkStateReady()){pendingPair=null;pair(p[0],p[1],p[2]);}}).show();
            }
            return false;
        }
        if(!hadWifi){title.setText("Looking for your Mac…");detail.setText(WifiSetup.GUIDE);}
        hadWifi=true;connect.setVisibility(View.VISIBLE);micNote.setVisibility(View.VISIBLE);
        return true;
    }
    boolean networkStateReady(){
        if(WifiSetup.connected(app))return true;
        networkState();return false;
    }
    Button action(LinearLayout parent,String text,int fill,int ink){
        Button b=new Button(app);b.setAllCaps(false);b.setText(text);b.setTextSize(16);
        b.setTextColor(ink);b.setEnabled(false);b.setAlpha(.52f);
        android.graphics.drawable.GradientDrawable shape=new android.graphics.drawable.GradientDrawable();
        shape.setColor(fill);shape.setCornerRadius(dp(14));
        b.setBackground(new android.graphics.drawable.RippleDrawable(android.content.res.ColorStateList.valueOf(0x3066ffff),shape,null));
        b.setFocusable(true);
        b.setOnFocusChangeListener((v,focus)->{shape.setStroke(focus?dp(3):0,0xffffffff);v.setScaleX(focus?1.04f:1f);v.setScaleY(focus?1.04f:1f);});
        LinearLayout.LayoutParams lp=new LinearLayout.LayoutParams(dp(280),dp(52));lp.topMargin=dp(8);parent.addView(b,lp);return b;
    }
    void updateMic(){
        if(micNote==null)return;
        micNote.setText(app.micGranted()?"Connect shares your microphone. Tap Stop on the desktop to mute.":"Microphone off · You can still connect.");
    }
    int dp(int px){return Math.round(px*app.getResources().getDisplayMetrics().density);}
    TextView label(LinearLayout parent,String text,int size,int color){
        TextView t=new TextView(app);t.setText(text);t.setTextSize(size);t.setTextColor(color);
        t.setPadding(0,dp(6),0,dp(10));t.setGravity(Gravity.CENTER);parent.addView(t);return t;
    }
    static boolean valid(String ip){return Route.privateIP(ip);}
    static String hex(byte[] data){
        StringBuilder s=new StringBuilder();
        for(byte b:data)s.append(String.format(Locale.US,"%02x",b&255));return s.toString();
    }
    static SSLSocketFactory pinned(final String hash)throws Exception{
        SSLContext context=SSLContext.getInstance("TLS");
        context.init(null,new TrustManager[]{new X509TrustManager(){
            public X509Certificate[] getAcceptedIssuers(){return new X509Certificate[0];}
            public void checkClientTrusted(X509Certificate[] chain,String auth)throws CertificateException{throw new CertificateException();}
            public void checkServerTrusted(X509Certificate[] chain,String auth)throws CertificateException{
                if(chain==null||chain.length==0)throw new CertificateException();
                chain[0].checkValidity();
                try{if(!hash.equals(hex(MessageDigest.getInstance("SHA-256").digest(chain[0].getEncoded()))))throw new CertificateException();}
                catch(NoSuchAlgorithmException e){throw new CertificateException(e);}
            }
        }},null);return context.getSocketFactory();
    }
    static KeyStore storage()throws Exception{KeyStore k=KeyStore.getInstance("AndroidKeyStore");k.load(null);return k;}
    static String identity(Viewer app){
        try{
            String name=app.getSharedPreferences("trusted",0).getString("alias","");
            if(name.isEmpty())return "-";
            byte[] key=storage().getCertificate(name).getPublicKey().getEncoded();
            return hex(MessageDigest.getInstance("SHA-256").digest(Arrays.copyOfRange(key,key.length-65,key.length))).substring(0,16);
        }catch(Exception ignored){return "-";}
    }
    boolean enroll(String ip,String hash,String ticket){
        String prev=pref.getString("alias","");
        SavedMacs.migrate(pref);
        String previous=pref.getString("key."+hash,"");
        boolean reused=false;
        address=ip;pin=hash;factory=null;alias="tb-"+UUID.randomUUID();
        try{
            KeyStore store=storage();byte[] encoded;
            if(!previous.isEmpty()&&store.isKeyEntry(previous)){
                alias=previous;reused=true;
                encoded=store.getCertificate(alias).getPublicKey().getEncoded();
            }else{
                KeyPairGenerator g=KeyPairGenerator.getInstance("EC","AndroidKeyStore");
                g.initialize(new KeyGenParameterSpec.Builder(alias,KeyProperties.PURPOSE_SIGN).setAlgorithmParameterSpec(new ECGenParameterSpec("secp256r1")).setDigests(KeyProperties.DIGEST_SHA256).build());
                encoded=g.generateKeyPair().getPublic().getEncoded();
            }
            byte[] point=Arrays.copyOfRange(encoded,encoded.length-65,encoded.length);
            if(stopped||point[0]!=4||!"PAIRED".equals(ask("PAIR "+ticket+" "+Base64.encodeToString(point,2))))throw new IOException();
            if(!SavedMacs.save(pref,address,pin,alias))throw new IOException();
            return true;
        }catch(Exception e){
            if(!reused)try{storage().deleteEntry(alias);}catch(Exception ignored){}
            alias=prev;pin=pref.getString("pin","");address=pref.getString("ip","");factory=null;
            return false;
        }
    }
    void pair(String ip,String hash,String ticket){
        title.setText("Pairing with your Mac…");joining=true;
        workers.execute(()->{
            boolean ok=enroll(ip,hash,ticket);
            ui(()->{
                joining=false;
                if(ok){networkState();listen();}
                else{title.setText("Could not pair");detail.setText(WifiSetup.GUIDE+" Click Pair via USB again.");}
            });
        });
    }
    void ui(Runnable r){app.runOnUiThread(()->{if(!stopped&&!app.isFinishing())r.run();});}
    void listen(){
        if(stopped)return;
        nsd=(NsdManager)app.getSystemService(Context.NSD_SERVICE);
        search=new NsdManager.DiscoveryListener(){
            public void onDiscoveryStarted(String t){}
            public void onDiscoveryStopped(String t){}
            public void onStartDiscoveryFailed(String t,int e){}
            public void onStopDiscoveryFailed(String t,int e){}
            public void onServiceLost(NsdServiceInfo i){}
            public void onServiceFound(NsdServiceInfo i){
                if(stopped||!i.getServiceName().equals("TB-"+pin.substring(0,12)))return;
                try{nsd.resolveService(i,new NsdManager.ResolveListener(){
                    public void onResolveFailed(NsdServiceInfo a,int e){}
                    public void onServiceResolved(NsdServiceInfo a){
                        if(a.getHost()==null||a.getPort()!=48524)return;
                        String ip=a.getHost().getHostAddress();
                        if(!streaming&&!stopped&&valid(ip))address=ip;
                    }
                });}catch(Exception ignored){}
            }
        };
        try{nsd.discoverServices("_tabbridge._tcp.",NsdManager.PROTOCOL_DNS_SD,search);}catch(Exception ignored){}
        workers.execute(()->{
            while(!stopped){
                if(!joining){
                    boolean playing=streaming;
                    try{
                        String reply=ask(playing?"READY "+session:app.foreground?"STATUS41":"STATUS");
                        final String r=(!playing&&reply.equals("BUSY"))?ask("STATUS"):reply;misses=0;
                        if(!address.equals(pref.getString("ip","")))SavedMacs.update(pref,pin,address,false);
                        if(playing){
                            if(!r.equals("WEB")&&!r.equals("NATIVE")&&!r.equals("WAIT")){ui(this::recover);return;}
                        }else ui(()->status(r));
                    }catch(Exception e){
                        if(playing&&++misses>=2){ui(this::recover);return;}
                        if(!playing)ui(()->status("OFFLINE"));
                    }
                }
                try{Thread.sleep(streaming?3600:2400);}catch(InterruptedException e){return;}
            }
        });
    }
    void status(String r){
        if(joining||streaming||!networkState())return;
        if(retry!=null){
            if(r.equals("LOCKED")||r.equals("PERMISSION"))retry=null;
            else if(!r.equals("OFFLINE")&&app.hasWindowFocus()&&!app.permissionPending&&SessionPolicy.canRetry(retry.pin,pin,retry.until,android.os.SystemClock.elapsedRealtime(),app.foreground)){
                start(false);return;
            }else return;
        }
        boolean offer=r.equals("CONNECT41");
        boolean ok=offer||r.equals("ONLINE")||r.equals("ACTIVE");
        if(ok&&(offer||connectUntil>android.os.SystemClock.elapsedRealtime())&&app.foreground&&app.hasWindowFocus()&&!app.permissionPending){
            start(connectUntil>android.os.SystemClock.elapsedRealtime());return;
        }
        title.setText(ok?pref.getString("name."+pin,"Mac")+" online":r.equals("BUSY")?"Mac busy":r.equals("LOCKED")?"Mac locked":r.equals("PERMISSION")?"Screen access needed":"Waiting for your Mac");
        detail.setText(ok?"Encrypted Wi-Fi   ·   Ready to connect":r.equals("BUSY")?"Close My Devices on the Mac or finish setup.":r.equals("LOCKED")?"Unlock the Mac locally to resume.":r.equals("PERMISSION")?"Allow TabBridge in Screen Recording on your Mac.":"Connect to the same Wi-Fi. On your Mac, open My Devices and choose this device.");
        if(ok)nearby.setVisibility(View.GONE);
        connect.setEnabled(ok);connect.setAlpha(ok?1f:.52f);updateMic();connect.setText("Connect");
    }
    void start(boolean fromAndroid){
        if(joining||stopped||streaming||!app.foreground||!networkStateReady())return;connectUntil=0;cancelRetry.setVisibility(View.GONE);
        micRequested=MicPolicy.forConnect(app.micGranted(),app.foreground,fromAndroid);
        joining=true;connect.setEnabled(false);updateMic();title.setText("Opening your desktop…");
        workers.execute(()->{
            try{
                Recovery attempt=retry;
                String response=ask(attempt==null?"START":"RESUME "+attempt.key);
                if(attempt!=null&&response.equals("STOP")){
                    ui(()->{retry=null;joining=false;cancelRetry.setVisibility(View.GONE);title.setText("Session ended");detail.setText("Tap Connect to start again.");});return;
                }
                if(!response.matches("WAIT [0-9A-F-]{36}"))throw new IOException();
                session=response.substring(5);
                for(int i=0;i<36&&!stopped;i++){
                    Thread.sleep(340);String outcome=ask("READY "+session);
                    if(outcome.equals("WAIT"))continue;
                    if(!outcome.equals("NATIVE")&&!outcome.equals("WEB"))break;
                    proxy=new ServerSocket(0,8,InetAddress.getByName("127.0.0.1"));
                    workers.execute(this::accept);
                    streaming=true;joining=false;retry=null;SavedMacs.update(pref,pin,address,true);
                    ui(()->app.display("http://127.0.0.1:"+proxy.getLocalPort()+"/#"+session,outcome.equals("NATIVE")));return;
                }
                throw new IOException();
            }catch(Exception e){joining=false;ui(()->{micRequested=false;title.setText("Checking the connection…");detail.setText("If busy, wait a few seconds and try again.");});}
        });
    }
    static String line(Socket s)throws IOException{
        InputStream in=s.getInputStream();StringBuilder b=new StringBuilder();
        for(int i=0;i<256;i++){int c=in.read();if(c=='\n')return b.toString();if(c<32||c>126)break;b.append((char)c);}
        throw new IOException();
    }
    Socket channel(String op)throws Exception{
        String ip=address;if(!valid(ip)||stopped)throw new IOException();
        if(factory==null)factory=pinned(pin);
        SSLSocket sock=(SSLSocket)factory.createSocket();sockets.add(sock);
        try{
            sock.setTcpNoDelay(true);sock.setSoTimeout(4500);
            sock.connect(new InetSocketAddress(ip,48524),2200);sock.startHandshake();
            String challenge=line(sock);if(!challenge.matches("TB33 [a-f0-9]{64}"))throw new IOException();
            Signature sign=Signature.getInstance("SHA256withECDSA");
            sign.initSign((PrivateKey)storage().getKey(alias,null));sign.update((challenge+"\n"+op).getBytes("US-ASCII"));
            sock.getOutputStream().write((op+"\n"+Base64.encodeToString(sign.sign(),2)+"\n").getBytes("US-ASCII"));
            return sock;
        }catch(Exception e){drop(sock);throw e;}
    }
    String ask(String op)throws Exception{
        Socket s=channel(op);try{return line(s);}finally{drop(s);}
    }
    void drop(Socket s){if(s!=null){sockets.remove(s);try{s.close();}catch(Exception ignored){}}}
    void accept(){
        try{while(!stopped){
            Socket client=proxy.accept();if(!slots.tryAcquire()){drop(client);continue;}
            sockets.add(client);client.setTcpNoDelay(true);
            workers.execute(()->{
                Socket peer=null;
                try{
                    peer=channel("PIPE "+session);if(!line(peer).equals("OPEN"))return;
                    final Socket upstream=peer;peer.setSoTimeout(14000);
                    workers.execute(()->pump(client,upstream));
                    pump(peer,client);
                }catch(Exception ignored){}finally{drop(client);drop(peer);slots.release();}
            });
        }}catch(Exception ignored){}
    }
    void pump(Socket a,Socket b){
        try{
            InputStream in=a.getInputStream();OutputStream out=b.getOutputStream();byte[] bytes=new byte[32768];
            for(int n;!stopped&&(n=in.read(bytes))>0;)out.write(bytes,0,n);
        }catch(Exception ignored){}finally{drop(a);drop(b);}
    }
    void home(){if(!stopped){
        if(app.returnRoute!=null){app.restoreRoute();return;}
        close();app.getIntent().removeExtra("url");app.recreate();
    }}
    void close(){
        if(stopped)return;stopped=true;if(direct!=null)direct.cancel();refresh.removeCallbacksAndMessages(null);
        if(search!=null)try{nsd.stopServiceDiscovery(search);}catch(Exception ignored){}
        if(proxy!=null)try{proxy.close();}catch(Exception ignored){}
        workers.shutdownNow();
        new Thread(()->{for(Socket s:sockets)drop(s);},"TB close").start();
    }
}
