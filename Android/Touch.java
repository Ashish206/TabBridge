package local.tabbridge.viewer;
import android.os.*;
import android.text.InputType;
import android.util.Base64;
import android.view.*;
import android.view.inputmethod.*;
import android.widget.*;
import android.graphics.Color;
import java.io.*;
import java.net.*;
import java.util.concurrent.*;

final class Touch extends FrameLayout {
    final Viewer app;
    final Scroll scroll=new Scroll();
    final View input;
    final HorizontalScrollView bar;
    final Button micStop;
    Button link;final QuickMenu quick;
    final InputMethodManager ime;
    final Handler main=new Handler(Looper.getMainLooper());
    final LinkedBlockingDeque<String> queue=new LinkedBlockingDeque<>(128);
    final int slop;
    volatile boolean stop,enabled;
    volatile Socket socket,controls;
    volatile boolean switchRequested;
    volatile String failedTicket,pairReply,identity;
    boolean wifiPrompt,offerRetry;
    android.app.AlertDialog trustDialog;
    float ratio;
    float sx,sy,px,py,anchorX,anchorY,span,tx,ty;
    int fingers;
    long since,lastTap,threeStart;
    boolean moved,drag,right,finished,zoom,typing;
    Touch(Viewer v,View image){
        super(v);app=v;addView(image,new LayoutParams(-1,-1));
        slop=ViewConfiguration.get(v).getScaledTouchSlop();
        ime=(InputMethodManager)v.getSystemService("input_method");
        input=new View(v){
            public boolean onCheckIsTextEditor(){return true;}
            public InputConnection onCreateInputConnection(EditorInfo info){
                info.inputType=InputType.TYPE_CLASS_TEXT|InputType.TYPE_TEXT_FLAG_NO_SUGGESTIONS|InputType.TYPE_TEXT_VARIATION_VISIBLE_PASSWORD;
                info.imeOptions=EditorInfo.IME_FLAG_NO_EXTRACT_UI|EditorInfo.IME_FLAG_NO_PERSONALIZED_LEARNING|EditorInfo.IME_ACTION_NONE;
                return new BaseInputConnection(this,false){
                    String pending="";
                    public boolean setComposingText(CharSequence s,int n){pending=s.toString();return true;}
                    public boolean finishComposingText(){if(!pending.isEmpty())text(pending);pending="";return true;}
                    public boolean commitText(CharSequence s,int n){pending="";text(s.toString());return true;}
                    public boolean performEditorAction(int action){finishComposingText();offer("K enter");return true;}
                    public boolean deleteSurroundingText(int before,int after){
                        if(!pending.isEmpty()){pending=pending.substring(0,Math.max(0,pending.length()-before));return true;}
                        for(int i=0;i<Math.min(before,64);i++)offer("K back");return true;
                    }
                    public boolean sendKeyEvent(KeyEvent e){
                        if(e.getAction()==KeyEvent.ACTION_DOWN){
                            if(e.getKeyCode()==67)offer("K back");
                            else if(e.getKeyCode()==66)offer("K enter");
                            else if(e.getUnicodeChar()>0)text(new String(Character.toChars(e.getUnicodeChar())));
                        }return true;
                    }
                };
            }
        };
        input.setFocusableInTouchMode(true);input.setImportantForAutofill(View.IMPORTANT_FOR_AUTOFILL_NO_EXCLUDE_DESCENDANTS);addView(input,new LayoutParams(1,1));
        bar=new HorizontalScrollView(v);bar.setBackgroundColor(0xef151d29);bar.setVisibility(GONE);
        LinearLayout keys=new LinearLayout(v);bar.addView(keys);
        Button mic=new Button(v);mic.setText("Mic");mic.setTextColor(Color.WHITE);mic.setBackgroundColor(0xff136557);
        mic.setOnClickListener(x->app.micToggle());keys.addView(mic,-2,dp(44));
        Button info=new Button(v);info.setText("ⓘ");info.setContentDescription("How to use TabBridge");
        info.setMinWidth(0);info.setMinimumWidth(0);info.setTextSize(21);info.setTextColor(Color.WHITE);info.setBackgroundColor(0xff233044);
        info.setOnClickListener(x->app.guide());keys.addView(info,dp(52),dp(44));
        if(app.wifi!=null||app.trustedUsb){
            String dest=app.wifi!=null?"USB-C":"Wi-Fi";
            link=new Button(v);link.setAllCaps(false);link.setText("Switch to "+dest);
            link.setTextColor(Color.WHITE);link.setBackgroundColor(0xff12527d);
            link.setOnClickListener(x->{
                keyboard(false);
                if(app.wifi==null&&!WifiSetup.connected(app)){WifiSetup.prompt(this,false);return;}
                new android.app.AlertDialog.Builder(app).setTitle("Switch to "+dest+"?")
                    .setMessage((app.wifi==null?WifiSetup.GUIDE+" ":"")+"Keep USB connected until the picture returns. Microphone sharing stops when switching.")
                    .setPositiveButton("Switch",(d,i)->{
                        if(stop||app.returnRoute!=null)return;
                        switchRequested=true;
                        Toast.makeText(app,"Checking "+dest+"…",Toast.LENGTH_SHORT).show();
                    }).setNegativeButton("Cancel",null).show();
            });
            keys.addView(link,-2,dp(44));
        }
        String[] names={"Hide","Esc","Tab","⌘ Space","⌘ A","Copy","Paste","Cut","Undo","Find","⌘ T","⌘ W","←","→","↑","↓","Zoom reset"};
        String[] codes={"","esc","tab","search","all","copy","paste","cut","undo","find","newtab","close","left","right","up","down","reset"};
        for(int i=0;i<names.length;i++){
            Button b=new Button(v);b.setText(names[i]);b.setAllCaps(false);b.setTextSize(13);b.setMinWidth(0);b.setMinimumWidth(0);
            b.setTextColor(Color.WHITE);b.setBackgroundColor(0xff233044);b.setPadding(dp(14),0,dp(14),0);
            String code=codes[i];b.setOnClickListener(x->{if(code.isEmpty())keyboard(false);else offer("K "+code);});keys.addView(b,-2,dp(44));
        }
        addView(bar,new LayoutParams(-1,dp(44),Gravity.TOP));
        micStop=new Button(v);micStop.setAllCaps(false);micStop.setTextColor(Color.WHITE);
        micStop.setBackgroundColor(0xffa52931);micStop.setVisibility(GONE);
        micStop.setOnClickListener(x->app.stopMic());
        addView(micStop,new LayoutParams(-2,dp(44),Gravity.TOP|Gravity.END));
        setOnApplyWindowInsetsListener((view,insets)->{
            if(Build.VERSION.SDK_INT>=30&&typing&&!insets.isVisible(WindowInsets.Type.ime())){typing=false;bar.setVisibility(GONE);}
            return insets;
        });
        quick=new QuickMenu(this);
        new Thread(this::connect,"TB touch").start();
        if(app.wifi!=null||app.trustedUsb)new Thread(this::requests,"TB mic controls").start();
    }
    int dp(int px){return Math.round(px*getResources().getDisplayMetrics().density);}
    void text(String s){
        StringBuilder chunk=new StringBuilder();
        for(int i=0;i<s.length();){
            int cp=s.codePointAt(i);i+=Character.charCount(cp);
            if(cp>=32)chunk.appendCodePoint(cp);
            if(chunk.length()>=60||cp<32||i==s.length()){
                if(chunk.length()>0)offer("T "+Base64.encodeToString(chunk.toString().getBytes(java.nio.charset.StandardCharsets.UTF_8),2));
                chunk.setLength(0);if(cp==10||cp==13)offer("K enter");if(cp==9)offer("K tab");
            }
        }
    }
    void keyboard(boolean visible){
        if(stop||!enabled)return;
        typing=visible;bar.setVisibility(visible?VISIBLE:GONE);
        if(visible){input.requestFocus();ime.showSoftInput(input,InputMethodManager.SHOW_IMPLICIT);}
        else{ime.hideSoftInputFromWindow(input.getWindowToken(),0);input.clearFocus();app.getWindow().getDecorView().setSystemUiVisibility(5894);}
    }
    void offer(String s){
        if(!enabled||stop)return;
        if(s.startsWith("M ")){String prev=queue.peekLast();if(prev!=null&&prev.startsWith("M "))queue.removeLastOccurrence(prev);}
        if(!queue.offer(s)){queue.clear();queue.offer("U 0 0");}
    }
    void connect(){
        while(!stop){
            try(Socket c=app.socket()){
                socket=c;app.get(c,"/input/"+app.key);DataInputStream in=new DataInputStream(c.getInputStream());
                String line=in.readLine();
                if(line==null||!line.contains("200")){Thread.sleep(1800);continue;}
                float aspect=0;
                while((line=in.readLine())!=null&&!line.isEmpty()){
                    if(line.startsWith("X-Panel: ")){String[] parts=line.split(" ");aspect=Float.parseFloat(parts[1])/Float.parseFloat(parts[2]);}
                }
                if(!(aspect>0&&aspect<=6)){Thread.sleep(600);continue;}
                ratio=aspect;queue.clear();enabled=true;
                new Thread(()->{
                    try{String r;while(!stop&&(r=in.readLine())!=null)if(r.equals("TYPE"))post(()->{if(!typing&&socket==c)keyboard(true);});}
                    catch(IOException ignored){}finally{try{c.close();}catch(Exception ignored){}}
                },"TB focus").start();
                OutputStream out=c.getOutputStream();
                while(!stop&&!c.isClosed()){
                    String msg=queue.poll(700,TimeUnit.MILLISECONDS);if(msg==null)msg="PING";
                    out.write((msg+"\n").getBytes("US-ASCII"));
                }
            }catch(Exception ignored){}finally{enabled=false;queue.clear();}
            try{Thread.sleep(650);}catch(Exception e){return;}
        }
    }
    // A dedicated control link also works with touch disabled. No microphone
    // access or samples on this connection, even when a prompt is requested.
    void requests(){
        if(app.trustedUsb)identity=Wireless.identity(app);
        while(!stop){
            try(Socket c=app.socket()){
                controls=c;
                if(stop)return;
                app.get(c,"/controls/"+app.key);
                BufferedReader in=new BufferedReader(new InputStreamReader(c.getInputStream(),"US-ASCII"));
                String s=in.readLine();
                if(s==null||!s.contains(" 200 "))return;
                boolean modern=false,tools=false;
                while((s=in.readLine())!=null&&!s.isEmpty()){
                    if(s.equals("X-Route: 39"))modern=true;
                    if(s.equals("X-Tools: 11"))tools=true;
                }
                while(!stop&&s!=null){
                    String message=app.foreground?"READY38":"PAUSED";
                    if(modern&&app.trustedUsb&&app.foreground)message=(WifiSetup.connected(app)?"READY39 ":"NOWIFI39 ")+identity;
                    if(pairReply!=null){message=pairReply;pairReply=null;}
                    else if(failedTicket!=null){message="FAILED "+failedTicket;failedTicket=null;}
                    else if(switchRequested&&app.foreground){message="SWITCH38";switchRequested=false;}
                    if(tools)message="V110 "+message;
                    c.getOutputStream().write((message+"\n").getBytes("US-ASCII"));
                    s=in.readLine();
                    if("JOIN39".equals(s))app.runOnUiThread(()->WifiSetup.prompt(this,false));
                    if(s!=null&&s.startsWith("PAIR39 ")){String cmd=s;app.runOnUiThread(()->WifiSetup.confirmPair(this,cmd));}
                    if("ASK".equals(s))app.runOnUiThread(()->app.promptFromMac(this));
                    if("LIVE USB".equals(s)||"LIVE".equals(s)){boolean seen="LIVE USB".equals(s);post(()->{if(!stop)quick.cable(seen);});}
                    if(("LIVE".equals(s)||"LIVE USB".equals(s))&&app.returnRoute!=null)app.runOnUiThread(()->app.routeLive(this));
                    if(s!=null&&s.startsWith("ROUTE ")){String cmd=s;app.runOnUiThread(()->app.tryRoute(this,cmd));}
                    Thread.sleep(550);
                }
            }catch(InterruptedException e){return;}catch(IOException ignored){}catch(Exception ignored){}
            if(!stop)try{Thread.sleep(1200);}catch(InterruptedException e){return;}
        }
    }
    void close(){
        stop=true;quick.close();main.removeCallbacksAndMessages(null);if(trustDialog!=null)trustDialog.dismiss();
        new Thread(()->{try{if(controls!=null)controls.close();if(socket!=null)socket.close();}catch(Exception ignored){}}).start();
    }
    void micStatus(String text){
        micStop.setText(text);micStop.setVisibility(text==null?GONE:VISIBLE);
    }
    boolean inBar;
    public boolean dispatchTouchEvent(MotionEvent e){
        if(e.getActionMasked()==0)inBar=quick.hit(e.getX(),e.getY())||(bar.getVisibility()==VISIBLE&&e.getY()<=bar.getHeight())||(micStop.getVisibility()==VISIBLE&&e.getX()>=micStop.getLeft()&&e.getY()<=micStop.getBottom());
        if(!enabled||inBar)return super.dispatchTouchEvent(e);
        return gesture(e);
    }
    float screenWidth(){return Math.min(getWidth(),getHeight()*ratio);}
    String pos(float x,float y){
        float w=screenWidth(),h=w/ratio;
        float a=Math.min(1,Math.max(0,(x-(getWidth()-w)*.5f)/w));
        float b=Math.min(1,Math.max(0,(y-(getHeight()-h)*.5f)/h));
        return Float.toString(a)+" "+Float.toString(b);
    }
    void stopScroll(){
        if(scroll.active){offer("X");scroll.active=false;}
    }
    void release(){if(drag){offer("U "+pos(px,py));drag=false;}}
    boolean gesture(MotionEvent e){
        int a=e.getActionMasked(),n=e.getPointerCount();float x=0,y=0;
        for(int i=0;i<n;i++){x+=e.getX(i)/n;y+=e.getY(i)/n;}
        long time=e.getEventTime();
        if(a==MotionEvent.ACTION_CANCEL){stopScroll();release();main.removeCallbacksAndMessages(null);finished=true;return true;}
        if(a==MotionEvent.ACTION_DOWN){
            offer("X");scroll.active=false;release();fingers=1;since=time;zoom=moved=right=finished=false;
            sx=px=x;sy=py=y;
            float w=screenWidth(),h=w/ratio;
            if(Math.abs(x-getWidth()/2f)>w/2||Math.abs(y-getHeight()/2f)>h/2){finished=true;return true;}
            main.postDelayed(()->{
                if(!finished&&!moved&&fingers==1&&enabled){right=true;performHapticFeedback(HapticFeedbackConstants.LONG_PRESS);offer("R "+pos(sx,sy));}
            },520);return true;
        }
        if(finished||right)return true;
        if(a==MotionEvent.ACTION_POINTER_DOWN){
            main.removeCallbacksAndMessages(null);release();fingers=n;sx=px=anchorX=x;sy=py=anchorY=y;
            if(n>=3)stopScroll();
            if(n==3)threeStart=time;
            if(n>3){finished=true;return true;}
            if(n==2){span=distance(e);scroll.begin(x,y,time,getResources().getDisplayMetrics().density);}
            moved=zoom=false;return true;
        }
        if(fingers==3&&n==3&&(a==MotionEvent.ACTION_MOVE||a==MotionEvent.ACTION_POINTER_UP)){
            float d=getResources().getDisplayMetrics().density;
            float dx=x-sx,dy=y-sy;
            if(Math.hypot(dx,dy)>Math.max(slop,12*d))moved=true;
            String command=Swipe.direction(dx/d,dy/d,time-threeStart);
            if(command!=null){
                offer("K "+command);
                performHapticFeedback(HapticFeedbackConstants.CLOCK_TICK);
                finished=true;return true;
            }
            if(a==MotionEvent.ACTION_MOVE)return true;
        }
        if(a==MotionEvent.ACTION_MOVE){
            float dx=x-sx,dy=y-sy;
            if(!moved&&Math.hypot(dx,dy)<slop&&!(n==2&&Math.abs(distance(e)-span)>slop*2))return true;
            moved=true;main.removeCallbacksAndMessages(null);
            if(n==1){
                if(!drag){offer("D "+pos(sx,sy));drag=true;}
                offer("M "+pos(x,y));
            }else if(n==2){
                float d=distance(e);
                if(!zoom&&Math.abs(d-span)>Math.max(dp(20),1.4*Math.hypot(dx,dy)))zoom=true;
                if(zoom){
                    stopScroll();
                    if(d>span*1.18f||d<span*.85f){offer("K "+(d>span?"in":"out"));span=d;}
                }else if(scroll.move(x,y,time)){
                    offer("S "+pos(anchorX,anchorY)+" "+scroll.dx+" "+scroll.dy);
                }
            }
            px=x;py=y;return true;
        }
        if(a==MotionEvent.ACTION_UP||a==MotionEvent.ACTION_POINTER_UP){
            main.removeCallbacksAndMessages(null);finished=true;
            if(fingers==2&&scroll.active){
                scroll.release(time);offer("E "+pos(anchorX,anchorY)+" "+scroll.vx+" "+scroll.vy);
            }
            if(drag){px=x;py=y;release();}
            else if(!moved&&time-since<520){
                if(fingers==3)keyboard(!typing);
                if(fingers==2)offer("R "+pos(sx,sy));
                if(fingers==1){
                    boolean twice=time-lastTap<315&&Math.hypot(x-tx,y-ty)<slop*2;
                    offer((twice?"C ":"L ")+pos(x,y));tx=x;ty=y;lastTap=twice?0:time;
                }
            }
        }
        return true;
    }
    float distance(MotionEvent e){return (float)Math.hypot(e.getX(1)-e.getX(0),e.getY(1)-e.getY(0));}
}
