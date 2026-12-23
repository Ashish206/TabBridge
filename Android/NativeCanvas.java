package local.tabbridge.viewer;

// The persistent RGBA texture uses row 0 for the top of the desktop, exactly
// as Bitmap uploads, the wire protocol, and the damage mask do. SurfaceTexture
// expects conventional GL coordinates before its own per-image transform.
final class NativeCanvas {
    static final float VIDEO_TO_CANVAS=-1f, CANVAS_TO_SCREEN=-1f;
    static final class Point {
        final float x,y,w,h;
        Point(float x,float y,float w,float h){this.x=x;this.y=y;this.w=w;this.h=h;}
    }
    static final class Pointer {
        int left,bottom,width,height;
        void place(Point p,int ox,int oy,int dw,int dh,float hx,float hy,float sw,float sh){
            float sx=dw/p.w,sy=dh/p.h;
            // Keep small cursors legible without changing the click location.
            float k=Math.max(Math.min(sx,sy),24f/Math.max(sw,sh));
            width=Math.max(1,Math.round(sw*k));height=Math.max(1,Math.round(sh*k));
            int tipX=Math.min(dw-1,Math.round(p.x*sx)),tipY=Math.min(dh-1,Math.round(p.y*sy));
            left=ox+tipX-Math.min(width-1,Math.round(hx*width/sw));
            bottom=oy+dh-tipY-height+Math.min(height-1,Math.round(hy*height/sh));
        }
    }
    // Match by exact Mac pixels, never by similarity to a decoded frame.
    // Fragment coordinates are in the full desktop, including cropped AVC.
    static final String VERIFIED=
        "uniform sampler2D original;uniform sampler2D cells;uniform highp vec2 invSize,invGrid;"+
        "vec3 selectCurrent(vec3 v){vec2 xy=gl_FragCoord.xy;"+
        "vec2 q=(floor(xy/4.0)+0.5)*invGrid;"+
        "float tag=floor(texture2D(cells,q).r*255.0+0.5);"+
        "if(tag==255.0)return texture2D(original,xy*invSize).rgb;"+
        "if(tag>0.0)return vec3((tag-1.0)/255.0);return v;}";
    static int maskEnd(int width,int height){return 24+((width+511)/512)*((height+63)/64);}
    static int mapEnd(byte[] data,int offset)throws java.io.IOException{
        if(offset<24||offset>data.length-5)throw new java.io.IOException("map header");
        int size=(data[offset]<<24)|((data[offset+1]&255)<<16)|((data[offset+2]&255)<<8)|(data[offset+3]&255);
        if(size<=0||size>32768||size>=data.length-offset-4)throw new java.io.IOException("map size");
        return offset+4+size;
    }
    static boolean unpack(byte[] data,int offset,byte[] target,java.util.zip.Inflater decoder){
        try{
            decoder.reset();decoder.setInput(data,offset+4,data.length-offset-4);
            int decoded=decoder.inflate(target);
            return decoded==target.length&&decoder.finished()&&decoder.getRemaining()==0;
        }catch(java.util.zip.DataFormatException e){return false;}
    }
    static int u16(byte[] a,int at){return ((a[at]&255)<<8)|(a[at+1]&255);}
    // Validate all runs and the complete compressed stream before the GL
    // thread modifies either texture. No overlapping runs or partial frames.
    static final class Bands {
        byte[] pixels=new byte[0];
        java.nio.ByteBuffer upload;
        int count;
        void decode(byte[] packet,int n,int w,int h,java.util.zip.Inflater z)throws java.io.IOException{
            int header=20+8*n;
            if(n<=0||n>2048||header>=packet.length||w<1||h<1||w>4096||h>4096||(long)w*h>9100000)
                throw new java.io.IOException("RGB3 header");
            int size=0,lastY=-1,right=0;
            for(int i=20;i<header;i+=8){
                int x=u16(packet,i),y=u16(packet,i+2),dx=u16(packet,i+4),dy=u16(packet,i+6);
                if((x&63)!=0||(y&63)!=0||dx==0||x+dx>w||y>=h||dy!=Math.min(64,h-y)||
                   (x+dx!=w&&(dx&63)!=0)||y<lastY||(y==lastY&&x<right))
                    throw new java.io.IOException("RGB3 bounds");
                size+=dx*dy*4;lastY=y;right=x+dx;
            }
            if(size>pixels.length){
                int cap=Math.min(w*h*4,(size+262143)&~262143);
                pixels=new byte[cap];upload=java.nio.ByteBuffer.allocateDirect(cap);
            }
            z.reset();z.setInput(packet,header,packet.length-header);
            try{
                int bytes=z.inflate(pixels,0,size);
                if(bytes!=size||!z.finished()||z.getRemaining()!=0)throw new java.io.IOException("RGB3 size");
            }catch(java.util.zip.DataFormatException ex){throw new java.io.IOException("RGB3 data",ex);}
            upload.clear();upload.put(pixels,0,size);upload.flip();count=n;
        }
    }
    static int frameId(long nanos,long periodMicros){
        if(nanos<=0||periodMicros<=0)return 0;
        long micros=nanos/1000L,id=(micros+periodMicros/2)/periodMicros;
        // A timestamp from another clock must never index a nearby frame's mask.
        return id>0&&id<=Integer.MAX_VALUE&&Math.abs(micros-id*periodMicros)<=1?(int)id:0;
    }
    static boolean fits(int origin,int cw,int ch,int w,int h){
        return cw>0&&ch>0&&cw<=w&&ch<=h&&
            (origin==-1||((origin>>>16)<=w-cw&&(origin&65535)<=h-ch));
    }
    static boolean mayDraw(int id,int current,int shown,int repaired){
        return id==current&&id>shown&&id>repaired;
    }
    // One SurfaceTexture only holds the most recently latched image. A warm-up
    // callback can replace it before Choreographer consumes a queued draw.
    int current;
    byte[] pending;
    void latch(int id){
        if(id!=current){current=id;pending=null;}
    }
    void clear(){pending=null;}
}
