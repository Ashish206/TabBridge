package local.tabbridge.viewer;
import android.app.Activity;
import android.graphics.*;
import android.media.*;
import android.opengl.*;
import android.os.*;
import android.view.*;
import static android.opengl.GLES20.*;
import static android.opengl.EGL14.*;
import java.io.*;
import java.net.*;
import java.nio.*;
import java.util.concurrent.*;
import android.widget.*;
import android.webkit.WebView;
import android.webkit.WebSettings;
import android.util.Base64;

public class Viewer extends Activity implements SurfaceHolder.Callback {
    static final int EX=GLES11Ext.GL_TEXTURE_EXTERNAL_OES;
    final HandlerThread render=new HandlerThread("TB GL",android.os.Process.THREAD_PRIORITY_DISPLAY);
    Handler gl;
    SurfaceTexture movie;
    Surface output;
    MediaCodec codec;
    EGLDisplay display;
    EGLSurface window;
    int w,h,vw,vh,cw,ch,port,session,buf,rgba,external,copy,video;
    int seq,frames,paints,ticks,lastFrame;
    volatile boolean closed,started,pointerReady;
    volatile int moves;
    volatile int fps=60;
    volatile long period=16667;
    boolean settled;
    final NativeCanvas canvas=new NativeCanvas();
    int format,measured,batch;
    long mark;
    volatile Socket stream,feedback,cursor;
    EGLContext context;
    Wireless wifi;
    Touch touch;
    Sound sound;
    Mic mic;
    boolean permissionPending,confirmWhenResumed,confirmVisible;
    // Remote requests can only present the local confirmation. Never start audio here.
    void promptFromMac(Touch owner){
        if(owner!=touch||owner.stop||mic!=null||!foreground||permissionPending||confirmVisible||
           !hasWindowFocus()||isFinishing()||isDestroyed())return;
        if(wifi==null&&!trustedUsb)return;
        micToggle();
    }
    boolean checking;
    boolean hasMic(){return getPackageManager().hasSystemFeature(android.content.pm.PackageManager.FEATURE_MICROPHONE);}
    boolean micGranted(){return hasMic()&&checkSelfPermission(android.Manifest.permission.RECORD_AUDIO)==0;}
    void askMic(int code){
        if(permissionPending||micGranted()||isFinishing())return;
        permissionPending=true;
        getSharedPreferences("setup",0).edit().putBoolean("askedMic",true).apply();
        requestPermissions(new String[]{android.Manifest.permission.RECORD_AUDIO},code);
    }
    protected void onPostResume(){
        super.onPostResume();
        if(hasMic()&&MicPolicy.prompt(micGranted(),getSharedPreferences("setup",0).getBoolean("askedMic",false)))
            askMic(MicPolicy.FIRST);
        else if(confirmWhenResumed){confirmWhenResumed=false;micToggle();}
        if(!permissionPending&&touch==null)Support.check(this,false);
        if(wifi!=null){wifi.updateMic();wifi.networkState();}
        if(touch!=null&&touch.offerRetry){
            Touch owner=touch;owner.offerRetry=false;
            owner.post(()->{
                if(owner!=touch||owner.stop||!foreground)return;
                if(!WifiSetup.connected(this)){WifiSetup.prompt(owner,false);return;}
                new android.app.AlertDialog.Builder(this).setTitle("Switch to Wi-Fi?")
                    .setMessage(WifiSetup.GUIDE+" Keep the cable connected until you see the desktop again.")
                    .setNegativeButton("Stay on USB",null)
                    .setPositiveButton("Switch",(d,i)->owner.switchRequested=true).show();
            });
        }
    }
    void micSettings(){
        new android.app.AlertDialog.Builder(this).setTitle("Allow microphone access")
          .setMessage("In App info, open Permissions → Microphone and choose Allow only while using the app. You can connect without a microphone.")
          .setNegativeButton("Later",null).setPositiveButton("App info",(d,i)->{
              try{startActivity(new android.content.Intent(android.provider.Settings.ACTION_APPLICATION_DETAILS_SETTINGS,
                    android.net.Uri.parse("package:"+getPackageName())));}
              catch(Exception e){Toast.makeText(this,"Open Android Settings → Apps → TabBridge Viewer",1).show();}
          }).show();
    }
    void micToggle(){
        if(!hasMic()){Toast.makeText(this,"No microphone available",1).show();return;}
        if(mic!=null){stopMic();return;}
        if(!foreground||touch==null)return;
        if(wifi==null&&!trustedUsb){
            Toast.makeText(this,"Reconnect from the updated Mac app",1).show();return;
        }
        if(!micGranted()){askMic(MicPolicy.USER);return;}
        if(confirmVisible)return;
        confirmVisible=true;
        new android.app.AlertDialog.Builder(this).setTitle("Use tablet mic on your Mac?")
            .setOnDismissListener(dialog->confirmVisible=false)
            .setMessage("Choose TabBridge in Sound → Input on your Mac. Apps using this input can hear you until you tap Stop, leave the Viewer or disconnect.")
            .setNegativeButton("Cancel",null).setPositiveButton("Start mic",(d,i)->startMic(true)).show();
    }
    void startMic(boolean requested){
        boolean trusted=wifi!=null?wifi.streaming&&!wifi.stopped:trustedUsb;
        if(!MicPolicy.mayStart(micGranted(),foreground,trusted,requested)||touch==null||mic!=null)return;
        touch.keyboard(false);mic=new Mic(this);touch.micStatus("Connecting · Stop");
        new Thread(mic,"TabBridge mic").start();
    }
    public void onRequestPermissionsResult(int code,String[] permissions,int[] results){
        super.onRequestPermissionsResult(code,permissions,results);
        if(code!=MicPolicy.FIRST&&code!=MicPolicy.USER)return;
        permissionPending=false;
        if(wifi!=null)wifi.updateMic();
        if(code==MicPolicy.USER){
            if(!micGranted())micSettings();
            else if(touch!=null){
                confirmWhenResumed=true;
                getWindow().getDecorView().post(()->{
                    if(foreground&&confirmWhenResumed){confirmWhenResumed=false;micToggle();}
                });
            }
        }
    }
    void micLive(Mic m){if(mic==m&&touch!=null)touch.micStatus("Mic on · Stop");}
    void micDone(Mic m,String message){
        if(mic!=m)return;
        mic=null;if(touch!=null)touch.micStatus(null);
        if(foreground&&!isFinishing())new android.app.AlertDialog.Builder(this)
             .setTitle("Microphone stopped").setMessage(message).setPositiveButton("OK",null)
             .setNeutralButton("Help",(d,i)->guide()).show();
    }
    void stopMic(){
        Mic m=mic;mic=null;if(m!=null)m.close();
        if(touch!=null)touch.micStatus(null);
    }
    protected void onPause(){
        foreground=false;stopMic();if(wifi!=null)wifi.micRequested=false;super.onPause();
    }
    void guide(){new HelpPages(this).open();}
    volatile boolean foreground;
    String url;
    WebView web;
    Surface screen;
    int reference,stableVideo,cellTexture,mapCount;
    byte[] cellData;
    ByteBuffer cellBuffer;
    final java.util.zip.Inflater cellDecoder=new java.util.zip.Inflater();
    boolean hasReference;
    volatile int repaired;
    String key;
    final ConcurrentHashMap<Integer,byte[]> meta=new ConcurrentHashMap<>();
    final ArrayBlockingQueue<String> reports=new ArrayBlockingQueue<>(1);
    final float[] tx=new float[16],identity=new float[16];
    final FloatBuffer coords=ByteBuffer.allocateDirect(32).order(ByteOrder.nativeOrder()).asFloatBuffer();
    static int read(byte[] a,int at){return (a[at]<<24)|((a[at+1]&255)<<16)|((a[at+2]&255)<<8)|(a[at+3]&255);}
    boolean trustedUsb,nativeChoice,changingRoute;
    Route nextRoute;volatile Route returnRoute;
    Wireless.Recovery recovery;
    public Object onRetainNonConfigurationInstance(){return nextRoute!=null?nextRoute:recovery;}
    void changeTo(Route destination){
        if(changingRoute||isFinishing()||isDestroyed())return;
        changingRoute=true;nextRoute=destination;stopMic();
        if(touch!=null)touch.close();
        if(wifi!=null)wifi.close();
        getIntent().removeExtra("url");
        recreate();
    }
    void restoreRoute(){
        if(returnRoute!=null&&!changingRoute){
            Toast.makeText(this,"No picture. Returning to the previous connection…",Toast.LENGTH_SHORT).show();
            changeTo(returnRoute);
        }
    }
    void routeLive(Touch owner){
        if(touch!=owner||owner.stop||returnRoute==null||changingRoute)return;
        returnRoute=null;
        Toast.makeText(this,wifi==null?"USB-C connected":"Wi-Fi connected. You can unplug the cable.",Toast.LENGTH_SHORT).show();
    }
    void tryRoute(Touch owner,String line){
        if(owner.stop||!foreground||owner!=touch||wifi==null&&!trustedUsb)return;
        String[] parts=Route.parse(line,wifi!=null);if(parts==null)return;
        if(wifi==null&&!WifiSetup.connected(this)){owner.failedTicket=parts[3];WifiSetup.prompt(owner,false);return;}
        Route prior=new Route(key,wifi!=null?wifi.address:null,port,nativeChoice,null);
        Route next=new Route(key,wifi==null?parts[2]:null,wifi!=null?Integer.parseInt(parts[2]):0,nativeChoice,prior);
        new Thread(()->{
            boolean ok=false;
            try{
                String reply;
                if(next.wireless()){
                    Wireless test=new Wireless(this,next.ip);
                    try{reply=test.ask("PROBE "+parts[3]);}finally{test.close();}
                }else{
                    try(Socket s=new Socket()){
                        s.connect(new InetSocketAddress("127.0.0.1",next.port),1800);s.setSoTimeout(3000);
                        get(s,"/reach/"+parts[3]);
                        BufferedReader in=new BufferedReader(new InputStreamReader(s.getInputStream(),"US-ASCII"));
                        if(!"HTTP/1.1 200 OK".equals(in.readLine()))throw new IOException();
                        for(int i=0;;i++){if(i>18)throw new IOException();String h=in.readLine();if(h==null)throw new IOException();if(h.isEmpty())break;}
                        reply=in.readLine();
                    }
                }
                ok=parts[4].equals(reply);
            }catch(Exception ignored){}
            final boolean success=ok;
            runOnUiThread(()->{
                if(owner.stop||touch!=owner||changingRoute)return;
                if(success&&foreground)changeTo(next);
                else{
                    owner.failedTicket=parts[3];
                    if(next.wireless()){WifiSetup.prompt(owner,true);return;}
                    Toast.makeText(this,"Connection unavailable. Keeping the current desktop.",Toast.LENGTH_SHORT).show();
                }
            });
        },"TB connection check").start();
    }
    public void onCreate(Bundle b){
        super.onCreate(b);
        requestWindowFeature(1);getWindow().addFlags(1152);
        getWindow().setSoftInputMode(WindowManager.LayoutParams.SOFT_INPUT_ADJUST_NOTHING);
        getWindow().getDecorView().setSystemUiVisibility(5894);
        Object retained=getLastNonConfigurationInstance();
        if(retained instanceof Route){
            Route route=(Route)retained;
            returnRoute=route.previous;trustedUsb=!route.wireless();
            if(returnRoute!=null)new Handler(Looper.getMainLooper()).postDelayed(this::restoreRoute,11500);
            if(trustedUsb)display("http://127.0.0.1:"+route.port+"/#"+route.session,route.nativeMode);
            else{
                wifi=new Wireless(this,route.ip);
                try{wifi.resumeDesktop(route);}catch(IOException e){wifi.home();}
            }
            return;
        }
        trustedUsb=this instanceof UsbViewer;
        String u=getIntent().getStringExtra("url");
        if(u==null){wifi=new Wireless(this);return;}
        display(u,getIntent().getBooleanExtra("native",false));
    }
    public boolean dispatchKeyEvent(KeyEvent e){
        if(touch!=null&&!touch.typing&&(e.getKeyCode()==KeyEvent.KEYCODE_MENU||e.getKeyCode()==KeyEvent.KEYCODE_DPAD_CENTER)){
            if(e.getAction()==KeyEvent.ACTION_UP)touch.quick.open();return true;
        }
        return super.dispatchKeyEvent(e);
    }
    public void onBackPressed(){
        if(touch!=null&&touch.typing){touch.keyboard(false);return;}
        if(touch!=null){if(QuickMenu.hidden(this))touch.quick.open();else touch.quick.disconnect();return;}
        super.onBackPressed();
    }
    void content(View v){
        stopMic();
        if(touch!=null)touch.close();
        touch=new Touch(this,v);setContentView(touch);
        if(wifi!=null&&wifi.micRequested){wifi.micRequested=false;startMic(true);}
    }
    void display(String u,boolean nativeMode){
        if(u==null||!u.matches("http://127[.]0[.]0[.]1:[0-9]{1,5}/#[0-9A-Fa-f-]{36}")){finish();return;}
        nativeChoice=nativeMode;url=u;port=Integer.parseInt(u.substring(u.lastIndexOf(':')+1,u.indexOf('/',8)));key=u.substring(u.indexOf('#')+1);
        if(port<=0||port>65535){finish();return;}
        if(foreground&&sound==null)sound=new Sound(this);
        if(!nativeMode){openWeb();return;}
        render.start();gl=new Handler(render.getLooper());
        SurfaceView surface=new SurfaceView(this);surface.getHolder().addCallback(this);
        content(surface);
    }
    void openWeb(){
        if(web!=null||isFinishing()||isDestroyed())return;
        web=new WebView(this);
        WebSettings settings=web.getSettings();
        settings.setAllowFileAccess(false);settings.setAllowContentAccess(false);
        settings.setJavaScriptEnabled(true);settings.setDomStorageEnabled(true);
        content(web);web.loadUrl(url);
    }
    public void surfaceCreated(SurfaceHolder s){}
    public void surfaceChanged(SurfaceHolder holder,int f,int x,int y){
        if(closed||x<y)return;
        if(started){if(vw!=x||vh!=y)fail(new IOException("resize"));return;}
        started=true;vw=x;vh=y;screen=holder.getSurface();
        gl.post(()->{try{init(screen);new Thread(this::receive,"TB frames").start();new Thread(this::report,"TB feedback").start();}
                     catch(Throwable t){fail(t);}});
    }
    void fail(Throwable t){
        if(closed)return;
        runOnUiThread(()->{if(!closed){shutdown();Toast.makeText(this,"Native interrupted. Using WebView.",1).show();openWeb();}});
    }
    public void surfaceDestroyed(SurfaceHolder holder){shutdown();}
    protected void onStop(){
        stopMic();foreground=false;if(wifi!=null&&wifi.direct!=null)wifi.direct.cancel();
        if(sound!=null){sound.close();sound=null;}
        super.onStop();
    }
    protected void onDestroy(){
        if(sound!=null){sound.close();sound=null;}
        if(touch!=null)touch.close();if(wifi!=null)wifi.close();
        shutdown();if(web!=null){web.stopLoading();web.destroy();}
        super.onDestroy();
    }
    protected void onResume(){
        super.onResume();foreground=true;
        if(key!=null&&sound==null)sound=new Sound(this);
        if(closed&&web==null&&!isFinishing()){Toast.makeText(this,"Resuming in WebView",0).show();openWeb();}
    }
    void shutdown(){
        if(closed||gl==null)return;
        closed=true;
        for(Socket conn:new Socket[]{stream,feedback,cursor})if(conn!=null)try{conn.close();}catch(Exception ignored){}
        gl.post(()->{
            if(output!=null)output.release();if(movie!=null)movie.release();
            if(display!=null){
                eglMakeCurrent(display,EGL_NO_SURFACE,EGL_NO_SURFACE,EGL_NO_CONTEXT);
                if(window!=null)eglDestroySurface(display,window);
                if(context!=null)eglDestroyContext(display,context);
                eglTerminate(display);eglReleaseThread();
            }
            cellDecoder.end();render.quitSafely();
        });
    }
    // Only the GL thread writes cursor textures. Publish a complete position
    // from the network reader so an old size can never accompany a new point.
    volatile NativeCanvas.Point latest;
    NativeCanvas.Point displayed;
    final NativeCanvas.Pointer bounds=new NativeCanvas.Pointer();
    int pointerTex;
    float hx=2,hy=2,sw=20,sh=26;
    boolean shapeDirty;
    long lastSwap;
    void defaultArrow(){
        Bitmap b=Bitmap.createBitmap(60,78,Bitmap.Config.ARGB_8888);
        Canvas c=new Canvas(b);c.scale(3,3);
        Path p=new Path();p.moveTo(2,2);p.lineTo(2,21);p.lineTo(7,16);
        p.lineTo(11,24);p.lineTo(15,22);p.lineTo(11,14);p.lineTo(18,14);p.close();
        Paint ink=new Paint(Paint.ANTI_ALIAS_FLAG);ink.setColor(Color.WHITE);
        ink.setStyle(Paint.Style.STROKE);ink.setStrokeJoin(Paint.Join.ROUND);ink.setStrokeWidth(2);
        c.drawPath(p,ink);ink.setStyle(Paint.Style.FILL);ink.setColor(Color.BLACK);c.drawPath(p,ink);
        setShape(b,2,2,20,26);
    }
    void setShape(Bitmap b,float x,float y,float width,float height){
        try{
            if(closed)return;
            glBindTexture(GL_TEXTURE_2D,pointerTex);
            GLUtils.texImage2D(GL_TEXTURE_2D,0,b,0);
            hx=x;hy=y;sw=width;sh=height;shapeDirty=true;
        }finally{b.recycle();}
    }
    void loadShape(String[] fields)throws IOException{
        float x=Float.parseFloat(fields[1]),y=Float.parseFloat(fields[2]);
        float width=Float.parseFloat(fields[3]),height=Float.parseFloat(fields[4]);
        if(!(width>=1&&width<=128&&height>=1&&height<=128&&x>=0&&x<width&&y>=0&&y<height))return;
        Bitmap b=bitmap(Base64.decode(fields[5],Base64.DEFAULT),0,512,512);
        int[] pixels=new int[b.getWidth()*b.getHeight()];
        b.getPixels(pixels,0,b.getWidth(),0,0,b.getWidth(),b.getHeight());
        int visible=0;
        for(int color:pixels)if((color>>>24)>=96&&++visible>=4)break;
        if(visible<4){b.recycle();gl.post(this::defaultArrow);return;}
        if(!gl.post(()->setShape(b,x,y,width,height)))b.recycle();
    }
    // Composite last on the window, never on the reusable desktop or RGB base.
    void drawPointer(int left,int bottom,int width,int height){
        NativeCanvas.Point point=latest;
        boolean moved=displayed!=point;
        displayed=point;shapeDirty=false;
        if(displayed==null||displayed.x<0)return;
        bounds.place(displayed,left,bottom,width,height,hx,hy,sw,sh);
        glViewport(bounds.left,bounds.bottom,bounds.width,bounds.height);
        glBindTexture(GL_TEXTURE_2D,pointerTex);
        glEnable(GL_BLEND);glBlendFunc(GL_ONE,GL_ONE_MINUS_SRC_ALPHA);
        glDrawArrays(GL_TRIANGLE_STRIP,0,4);glDisable(GL_BLEND);
        if(moved)moves++;
    }
    static Bitmap bitmap(byte[] bytes,int off,int x,int y)throws IOException{
        BitmapFactory.Options o=new BitmapFactory.Options();o.inJustDecodeBounds=true;
        BitmapFactory.decodeByteArray(bytes,off,bytes.length-off,o);
        if(o.outWidth<=0||o.outHeight<=0||o.outWidth>x||o.outHeight>y||(long)o.outWidth*o.outHeight>12000000)throw new IOException("image size");
        o.inJustDecodeBounds=false;o.inPreferredConfig=Bitmap.Config.ARGB_8888;
        Bitmap out=BitmapFactory.decodeByteArray(bytes,off,bytes.length-off,o);
        if(out==null)throw new IOException("image");
        return out;
    }
    void pointer(){
        int retry=150;
        while(!closed)try(Socket s=socket()){
            cursor=s;get(s,"/pointer/"+key);
            DataInputStream in=new DataInputStream(new BufferedInputStream(s.getInputStream()));headers(in);
            while(!closed){
                String line=in.readLine();if(line==null||line.length()>1048576)throw new IOException();
                String[] part=line.split(" ");
                if(part[0].equals("S")&&part.length==6){
                    try{loadShape(part);}catch(IOException|IllegalArgumentException invalid){gl.post(this::defaultArrow);}
                }else if(part[0].equals("P")&&part.length==5){
                    float x=Float.parseFloat(part[1]),y=Float.parseFloat(part[2]);
                    float width=Float.parseFloat(part[3]),height=Float.parseFloat(part[4]);
                    if(!(width>0&&height>0&&Float.isFinite(width)&&Float.isFinite(height)))continue;
                    if(!(x>=0&&y>=0&&x<=width&&y<=height)){x=-1;y=-1;}
                    NativeCanvas.Point last=latest;
                    if(last==null||last.x!=x||last.y!=y||last.w!=width||last.h!=height){

                        latest=new NativeCanvas.Point(x,y,width,height);
                    }
                    pointerReady=true;retry=150;
                }
            }
        }catch(IOException|IllegalArgumentException e){
            if(closed)return;
            pointerReady=false;
            try{Thread.sleep(retry);}catch(InterruptedException stop){return;}
            retry=Math.min(1800,retry*2);
        }
    }
    static int shader(int type,String code){
        int id=glCreateShader(type);glShaderSource(id,code);glCompileShader(id);
        int[] ok={0};glGetShaderiv(id,GL_COMPILE_STATUS,ok,0);
        if(ok[0]==0)throw new IllegalStateException(glGetShaderInfoLog(id));return id;
    }
    static int program(boolean oes,boolean stable){
        int p=glCreateProgram();
        glAttachShader(p,shader(GL_VERTEX_SHADER,"attribute vec2 p;uniform mat4 tx;uniform float flip;varying highp vec2 uv;void main(){gl_Position=vec4(p.x*2.-1.,(p.y*2.-1.)*flip,0.,1.);uv=(tx*vec4(p,0.,1.)).xy;}"));
        String fs=(oes?"#extension GL_OES_EGL_image_external : require\n":"")+
            "precision highp float;varying highp vec2 uv;uniform "+(oes?"samplerExternalOES":"sampler2D")+" src;"+
            (stable?NativeCanvas.VERIFIED:"")+"void main(){vec4 v=texture2D(src,uv);gl_FragColor="+
            (stable?"vec4(selectCurrent(v.rgb),1.0)":oes?"vec4(v.rgb,1.0)":"v")+";}";
        glAttachShader(p,shader(GL_FRAGMENT_SHADER,fs));
        glBindAttribLocation(p,0,"p");glLinkProgram(p);int[] ok={0};glGetProgramiv(p,GL_LINK_STATUS,ok,0);
        if(ok[0]==0)throw new IllegalStateException(glGetProgramInfoLog(p));return p;
    }
    int texture(int type,int filter){
        int[] a={0};glGenTextures(1,a,0);glBindTexture(type,a[0]);
        glTexParameteri(type,GL_TEXTURE_MAG_FILTER,filter);glTexParameteri(type,GL_TEXTURE_MIN_FILTER,filter);
        glTexParameteri(type,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);glTexParameteri(type,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
        return a[0];
    }
    void init(Surface s){
        display=eglGetDisplay(EGL_DEFAULT_DISPLAY);
        int[] tmp={0};eglInitialize(display,tmp,0,tmp,0);
        EGLConfig[] cfg=new EGLConfig[1];
        eglChooseConfig(display,new int[]{EGL_SURFACE_TYPE,EGL_WINDOW_BIT,EGL_RENDERABLE_TYPE,EGL_OPENGL_ES2_BIT,EGL_RED_SIZE,8,EGL_GREEN_SIZE,8,EGL_BLUE_SIZE,8,EGL_ALPHA_SIZE,8,EGL_NONE},0,cfg,0,1,tmp,0);
        context=eglCreateContext(display,cfg[0],EGL_NO_CONTEXT,new int[]{EGL_CONTEXT_CLIENT_VERSION,2,EGL_NONE},0);
        window=eglCreateWindowSurface(display,cfg[0],s,new int[]{EGL_NONE},0);
        if(!eglMakeCurrent(display,window,window,context))throw new IllegalStateException("egl");
        coords.put(new float[]{0,0,1,0,0,1,1,1}).position(0);
        android.opengl.Matrix.setIdentityM(identity,0);glDisable(GL_DITHER);
        copy=program(false,false);video=program(true,false);stableVideo=program(true,true);
        reference=texture(GL_TEXTURE_2D,GL_NEAREST);
        cellTexture=texture(GL_TEXTURE_2D,GL_NEAREST);
        pointerTex=texture(GL_TEXTURE_2D,GL_LINEAR);defaultArrow();
        rgba=texture(GL_TEXTURE_2D,GL_NEAREST);external=texture(EX,GL_LINEAR);
        glGenFramebuffers(1,tmp,0);buf=tmp[0];
        movie=new SurfaceTexture(external);output=new Surface(movie);
        movie.setOnFrameAvailableListener(st->{try{if(!closed)frame();}catch(Throwable t){fail(t);}},gl);
        Choreographer.getInstance().postFrameCallback(new Choreographer.FrameCallback(){
            public void doFrame(long time){
                if(closed)return;
                ticks++;
                byte[] queued=canvas.pending;
                if(queued!=null){
                    canvas.clear();
                    try{drawVideo(read(queued,4),queued);}catch(Throwable t){fail(t);return;}
                }
                // Redraw at display cadence even while the Mac sends no desktop updates.
                // Pointer-only swaps must not increase the measured video rate or ACKs.
                if(seq>0&&w>0&&(displayed!=latest||shapeDirty)&&System.nanoTime()-lastSwap>3600000L){
                    try{compose();}catch(Throwable t){fail(t);return;}
                }
                if(lastFrame!=frames){lastFrame=frames;paints++;}Choreographer.getInstance().postFrameCallback(this);}
        });
    }
    void use(int p,float[] transform,float flip){
        glUseProgram(p);glUniformMatrix4fv(glGetUniformLocation(p,"tx"),1,false,transform,0);
        glUniform1f(glGetUniformLocation(p,"flip"),flip);glEnableVertexAttribArray(0);
        glVertexAttribPointer(0,2,GL_FLOAT,false,0,coords);
    }
    // The canvas stores lossless desktop pixels and only the dirty video tiles.
    void acknowledge(){
        if(seq==0||closed)return;
        String a="/drawn/"+key+"/"+w+"/"+h+"/"+vw+"/"+vh+"/1/"+(w==vw&&h==vh?1:0)+"/"+seq+"/"+(pointerReady?1:0)+"/"+moves+"/"+session+"/1/"+frames+"/"+measured+"/"+(settled?1:0)+"/"+format+"/"+paints+"/"+ticks;
        if(exactFrames>0)a+="/"+mapCount+"/"+exactFrames;
        else if(mapCount>0)a+="/"+mapCount;
        if(!reports.offer(a)){reports.poll();reports.offer(a);}
    }
    void compose(){
        glBindFramebuffer(GL_FRAMEBUFFER,0);
        float k=Math.min((float)vw/w,(float)vh/h);
        int scaledW=Math.round(w*k),scaledH=Math.round(h*k);
        if(scaledW!=vw||scaledH!=vh){glClearColor(0,0,0,1);glClear(GL_COLOR_BUFFER_BIT);}
        glViewport((vw-scaledW)/2,(vh-scaledH)/2,scaledW,scaledH);
        glBindTexture(GL_TEXTURE_2D,rgba);
        int filter=(vw==w&&vh==h)?GL_NEAREST:GL_LINEAR;
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,filter);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,filter);
        use(copy,identity,NativeCanvas.CANVAS_TO_SCREEN);glDrawArrays(GL_TRIANGLE_STRIP,0,4);
        drawPointer((vw-scaledW)/2,(vh-scaledH)/2,scaledW,scaledH);
        if(!eglSwapBuffers(display,window)||glGetError()!=0)throw new IllegalStateException("GL");
        lastSwap=System.nanoTime();
    }
    void present(int id,boolean rgb){
        compose();
        seq=id;settled=rgb;
        if(!rgb)frames++;
        long now=System.nanoTime();
        if(mark==0)mark=now;
        batch++;
        if(now-mark>=900000000L){measured=(int)Math.round(batch*1e9/(now-mark));mark=now;batch=0;}
        acknowledge();
    }
    final NativeCanvas.Bands bands=new NativeCanvas.Bands();
    int exactFrames;
    void paintBands(byte[] packet,int id){
        if(id<=seq)return;
        canvas.clear();
        for(int layer=0;layer<(hasReference?2:1);layer++){
            glBindTexture(GL_TEXTURE_2D,layer==0?rgba:reference);
            int offset=0;
            for(int i=20;i<20+bands.count*8;i+=8){
                int x=NativeCanvas.u16(packet,i),y=NativeCanvas.u16(packet,i+2);
                int dx=NativeCanvas.u16(packet,i+4),dy=NativeCanvas.u16(packet,i+6);
                bands.upload.position(offset);
                glTexSubImage2D(GL_TEXTURE_2D,0,x,y,dx,dy,GL_RGBA,GL_UNSIGNED_BYTE,bands.upload);
                offset+=dx*dy*4;
            }
        }
        exactFrames++;format=1;present(id,true);
    }
    void rgb(byte[] a,Bitmap bm){
        int id=read(a,4),n=read(a,16);if(id<=seq){bm.recycle();return;}
        canvas.clear();
        w=read(a,8);h=read(a,12);glBindTexture(GL_TEXTURE_2D,rgba);
        if(n==0){
            GLUtils.texImage2D(GL_TEXTURE_2D,0,bm,0);
            hasReference=a[0]!=74;
            if(hasReference){
                glBindTexture(GL_TEXTURE_2D,reference);
                GLUtils.texImage2D(GL_TEXTURE_2D,0,bm,0);
            }
        }
        else for(int i=0;i<n;i++){
            int xy=read(a,20+i*4),x=xy>>>16,y=xy&65535;
            int run=1;
            while(i+run<n&&(i+run)%32!=0&&read(a,20+(i+run)*4)==xy+(run<<22))run++;
            Bitmap t=Bitmap.createBitmap(bm,i%32*64,i/32*64,Math.min(64*run,w-x),Math.min(64,h-y));
            i+=run-1;
            GLUtils.texSubImage2D(GL_TEXTURE_2D,0,x,y,t);
            if(hasReference){
                glBindTexture(GL_TEXTURE_2D,reference);
                GLUtils.texSubImage2D(GL_TEXTURE_2D,0,x,y,t);
                glBindTexture(GL_TEXTURE_2D,rgba);
            }
            if(t!=bm)t.recycle();
        }
        bm.recycle();if(a[0]==74)format=2;present(id,a[0]!=74);
    }
    void frame(){
        movie.updateTexImage();
        int id=NativeCanvas.frameId(movie.getTimestamp(),period);
        canvas.latch(id);
        if(id==0)return;
        byte[] a=meta.remove(id);
        if(a==null)return; // SurfaceTexture can repeat the last timestamp.
        for(Integer k:meta.keySet())if(k<id)meta.remove(k);
        if(id<=seq||id<=repaired||a[1]=='W')return;
        movie.getTransformMatrix(tx);
        if(fps>60&&(read(a,16)&16384)==0){canvas.pending=a;return;}
        drawVideo(id,a);
    }
    boolean uploadCells(byte[] frame){
        int cols=(w+3)/4,rows=(h+3)/4,size=cols*rows;
        if(cellData==null||cellData.length!=size){
            cellData=new byte[size];cellBuffer=ByteBuffer.allocateDirect(size);
        }
        if(!NativeCanvas.unpack(frame,NativeCanvas.maskEnd(w,h),cellData,cellDecoder))return false;
        cellBuffer.clear();cellBuffer.put(cellData);cellBuffer.position(0);
        glActiveTexture(GL_TEXTURE2);glBindTexture(GL_TEXTURE_2D,cellTexture);
        glPixelStorei(GL_UNPACK_ALIGNMENT,1);
        glTexImage2D(GL_TEXTURE_2D,0,GL_LUMINANCE,cols,rows,0,GL_LUMINANCE,GL_UNSIGNED_BYTE,cellBuffer);
        glPixelStorei(GL_UNPACK_ALIGNMENT,4);glActiveTexture(GL_TEXTURE0);
        return true;
    }
    void drawVideo(int id,byte[] a){
        if(!NativeCanvas.mayDraw(id,canvas.current,seq,repaired))return;
        format=1;
        if(w==0){
            w=read(a,8);h=read(a,12);glBindTexture(GL_TEXTURE_2D,rgba);
            glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA,w,h,0,GL_RGBA,GL_UNSIGNED_BYTE,null);
        }
        glBindFramebuffer(GL_FRAMEBUFFER,buf);glFramebufferTexture2D(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_TEXTURE_2D,rgba,0);
        if(glCheckFramebufferStatus(GL_FRAMEBUFFER)!=GL_FRAMEBUFFER_COMPLETE)throw new IllegalStateException("incomplete");
        boolean mask=(read(a,16)&32768)!=0;
        int origin=mask?read(a,20):-1;
        if(origin==-1)glViewport(0,0,w,h);else glViewport(origin>>>16,origin&65535,cw,ch);
        // Both full frames and native crops draw top-first into the canvas.
        // Leave the mask and viewport origins in the sender's top-down space.
        glBindTexture(EX,external);
        if(mask&&hasReference&&a[3]=='2'&&uploadCells(a)){
            mapCount++;
            use(stableVideo,tx,NativeCanvas.VIDEO_TO_CANVAS);
            glActiveTexture(GL_TEXTURE1);glBindTexture(GL_TEXTURE_2D,reference);glActiveTexture(GL_TEXTURE0);
            glUniform1i(glGetUniformLocation(stableVideo,"original"),1);
            glUniform1i(glGetUniformLocation(stableVideo,"cells"),2);
            glUniform2f(glGetUniformLocation(stableVideo,"invGrid"),1f/((w+3)/4),1f/((h+3)/4));
            glUniform2f(glGetUniformLocation(stableVideo,"invSize"),1f/w,1f/h);
        }else use(video,tx,NativeCanvas.VIDEO_TO_CANVAS);
        if(!mask)glDrawArrays(GL_TRIANGLE_STRIP,0,4);
        else{
            glEnable(GL_SCISSOR_TEST);
            int stride=(w+511)/512,cols=(w+63)/64,rows=(h+63)/64;
            for(int y=0;y<rows;){
                int next=y+1;
                outer:while(next<rows){for(int i=0;i<stride;i++)if(a[24+next*stride+i]!=a[24+y*stride+i])break outer;next++;}
                int start=-1;
                for(int x=0;x<=cols;x++){
                    if(x<cols&&(a[24+y*stride+x/8]&(1<<(x%8)))!=0){if(start<0)start=x;}
                    else if(start>=0){glScissor(start*64,y*64,Math.min(x*64,w)-start*64,Math.min(next*64,h)-y*64);glDrawArrays(GL_TRIANGLE_STRIP,0,4);start=-1;}
                }
                y=next;
            }
            glDisable(GL_SCISSOR_TEST);
        }
        present(id,false);
    }
    Socket socket()throws IOException{
        Socket s=new Socket("127.0.0.1",port);s.setTcpNoDelay(true);s.setSoTimeout(9000);return s;
    }
    void get(Socket s,String path)throws IOException{
        s.getOutputStream().write(("GET "+path+" HTTP/1.1\r\nHost: 127.0.0.1\r\n"+(path.startsWith("/native/")?"X-TabBridge-Cells: 1\r\nX-TabBridge-Bands: 1\r\n":"")+"Connection: keep-alive\r\n\r\n").getBytes("US-ASCII"));
    }
    void headers(DataInputStream in)throws IOException{
        String t;int count=0;
        while((t=in.readLine())!=null&&!t.isEmpty()){
            if(++count>60)throw new IOException();
            if(t.startsWith("X-Session: "))session=Integer.parseInt(t.substring(11));
            if(t.startsWith("X-FPS: ")){
                fps=Integer.parseInt(t.substring(7));
                if(fps!=30&&fps!=60&&fps!=90&&fps!=120)throw new IOException();
                period=Math.round(1000000.0/fps);
                if(Build.VERSION.SDK_INT>=30)try{screen.setFrameRate(fps,Surface.FRAME_RATE_COMPATIBILITY_DEFAULT);}catch(Exception ignored){}
            }
        }
        if(t==null)throw new EOFException();
    }
    void report(){
        while(!closed)try(Socket s=socket()){
            DataInputStream in=new DataInputStream(new BufferedInputStream(s.getInputStream()));
            feedback=s;
            while(!closed){
                String a=reports.poll(1,TimeUnit.SECONDS);if(a!=null){get(s,a);headers(in);}
            }
        }catch(Exception e){if(!closed)fail(e);return;}
    }
    void startCodec(int codedWidth,int codedHeight)throws Exception{
        cw=codedWidth;ch=codedHeight;
        MediaFormat f=MediaFormat.createVideoFormat("video/avc",cw,ch);
        // Mac H.264 uses video-range BT.709, while PNGs are full-range RGB.
        f.setInteger(MediaFormat.KEY_COLOR_RANGE,MediaFormat.COLOR_RANGE_LIMITED);
        f.setInteger(MediaFormat.KEY_COLOR_STANDARD,MediaFormat.COLOR_STANDARD_BT709);
        f.setInteger(MediaFormat.KEY_PRIORITY,0);f.setInteger(MediaFormat.KEY_OPERATING_RATE,fps);
        codec=MediaCodec.createDecoderByType("video/avc");
        boolean ll=Build.VERSION.SDK_INT>=30&&codec.getCodecInfo().getCapabilitiesForType("video/avc").isFeatureSupported("low-latency");
        if(ll)f.setInteger("low-latency",1);

        codec.configure(f,output,null,0);codec.start();
        new Thread(()->{
            MediaCodec.BufferInfo info=new MediaCodec.BufferInfo();
            try{while(!closed){
                int index=codec.dequeueOutputBuffer(info,10000);
                if(index>=0)codec.releaseOutputBuffer(index,info.presentationTimeUs*1000L);
            }}catch(Throwable e){fail(e);}
        }).start();
    }
    void receive(){
        java.util.zip.Inflater inflater=new java.util.zip.Inflater();
        try(Socket s=socket()){
            stream=s;get(s,"/native/"+key);
            DataInputStream in=new DataInputStream(new BufferedInputStream(s.getInputStream(),65536));
            headers(in);
            if(session<=0)throw new IOException("session");
            new Thread(this::pointer,"TB pointer").start();
            int expected=1,width=0,height=0;
            while(!closed){
                int n=in.readInt();
                if(n==0){gl.post(this::acknowledge);continue;}
                if(n<20||n>32*1024*1024)throw new IOException();
                byte[] a=new byte[n];in.readFully(a);
                int id=read(a,4),flags=read(a,16),x=read(a,8),y=read(a,12);
                if(id!=expected++||x<1||y<1||x>4096||y>4096||(long)x*y>9100000||
                    (width!=0&&(width!=x||height!=y)))throw new IOException("header");
                width=x;height=y;
                int kind=read(a,0);
                if(kind==0x52474233){
                    if(id==1||w==0)throw new IOException("RGB3 missing baseline");
                    repaired=id;
                    bands.decode(a,flags,x,y,inflater);
                    CountDownLatch shown=new CountDownLatch(1);
                    gl.post(()->{try{if(!closed)paintBands(a,id);}catch(Throwable t){fail(t);}finally{shown.countDown();}});
                    if(!shown.await(2,TimeUnit.SECONDS))throw new IOException("GL bands");
                }else if(kind==0x52474231||kind==0x52474232||kind==0x4a504731){
                    if(kind==0x4a504731&&flags!=0)throw new IOException("jpeg");
                    if(flags<0||flags>4096||20+flags*4>=n)throw new IOException();
                    repaired=id;int off=20+flags*4;
                    int tw=flags==0?x:Math.min(flags,32)*64,th=flags==0?y:((flags+31)/32)*64;
                    if(flags!=0&&id==1)throw new IOException("missing desktop");
                    for(int i=0;i<flags;i++){
                        int xy=read(a,20+i*4);
                        if((xy>>>16)>=x||(xy&65535)>=y)throw new IOException("tile");
                    }
                    Bitmap bm=bitmap(a,off,tw,th);
                    if(bm.getWidth()!=tw||bm.getHeight()!=th)throw new IOException("atlas");
                    CountDownLatch done=new CountDownLatch(1);
                    gl.post(()->{try{if(!closed)rgb(a,bm);}catch(Throwable t){fail(t);}finally{done.countDown();}});
                    if(!done.await(2,TimeUnit.SECONDS))throw new IOException("GL timeout");
                }else if(kind==0x41564331||kind==0x41564332||kind==0x41574d31){
                    int off=(flags&32768)!=0?NativeCanvas.maskEnd(x,y):20;
                    if(kind==0x41564332)off=NativeCanvas.mapEnd(a,off);
                    if(off>=n)throw new IOException("AVC");
                    int codedWidth=flags>>>16,codedHeight=(flags>>>1)&8191;
                    // Legacy full-size 30/60 fps streams carry only a keyframe bit.
                    if((flags&~1)==0){codedWidth=x;codedHeight=y;}
                    int origin=off==20?-1:read(a,20);
                    if(!NativeCanvas.fits(origin,codedWidth,codedHeight,x,y))throw new IOException("AVC crop");
                    if(codec==null)startCodec(codedWidth,codedHeight);
                    if(cw!=codedWidth||ch!=codedHeight)throw new IOException("AVC dimensions changed");
                    int index=codec.dequeueInputBuffer(1000000);
                    if(index<0||meta.size()>48)throw new IOException("stall");
                    ByteBuffer b=codec.getInputBuffer(index);b.clear();b.put(a,off,n-off);
                    meta.put(id,java.util.Arrays.copyOf(a,off));
                    codec.queueInputBuffer(index,0,n-off,period*id,flags&1);
                    if(a[1]=='W')gl.post(()->{if(seq<id){seq=id;acknowledge();}});
                }else throw new IOException("codec");
            }
        }catch(Exception e){fail(e);}
        finally{inflater.end();if(codec!=null){try{codec.stop();}catch(Exception ignored){}codec.release();}}
    }
}
