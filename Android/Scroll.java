package local.tabbridge.viewer;

// Measure the two-finger centroid on Android's event clock. Wi-Fi packet
// timing must not affect the speed or direction of a flick.
final class Scroll {
    private final long[] time=new long[24];
    private final float[] xs=new float[24],ys=new float[24];
    private int count;
    private float scale,carryX,carryY,originX,originY;
    int dx,dy,vx,vy;
    boolean active;
    void begin(float x,float y,long t,float density){
        count=0;scale=1.48f/Math.max(.5f,density);
        active=false;dx=dy=vx=vy=0;carryX=carryY=0;originX=x;originY=y;sample(x,y,t);
    }
    private void sample(float x,float y,long t){
        if(count>0&&time[count-1]==t)count--;
        if(count==time.length){
            System.arraycopy(time,1,time,0,count-1);
            System.arraycopy(xs,1,xs,0,count-1);System.arraycopy(ys,1,ys,0,count-1);count--;
        }
        time[count]=t;xs[count]=x;ys[count]=y;count++;
    }
    boolean move(float x,float y,long t){
        float a=x-xs[count-1],b=y-ys[count-1];
        sample(x,y,t);
        // Reject horizontal jitter on predominantly vertical pages.
        float sx=Math.abs(x-originX),sy=Math.abs(y-originY);
        if(sy>sx*4)a=0;else if(sx>sy*4)b=0;
        carryX+=a*scale;carryY+=b*scale;
        dx=Math.round(carryX);dy=Math.round(carryY);
        carryX-=dx;carryY-=dy;
        if(dx==0&&dy==0)return false;
        active=true;return true;
    }
    void release(long t){
        vx=vy=0;active=false;
        int end=count-1;
        if(end<1||t-time[end]>75)return;
        int start=end;
        while(start>0&&time[end]-time[start-1]<=95)start--;
        long dt=time[end]-time[start];
        if(dt<10)return;
        float x=xs[end]-xs[start],y=ys[end]-ys[start];
        float gain=1000f*scale/dt*Math.min(1f,(75-(t-time[end]))/55f);
        if(Math.abs(x)>4*Math.abs(y))y=0;
        if(Math.abs(y)>4*Math.abs(x))x=0;
        double speed=Math.hypot(x,y)*gain;
        if(speed<125)return;
        gain*=Math.min(1,9300/speed);
        vx=Math.round(x*gain);vy=Math.round(y*gain);
    }
}
