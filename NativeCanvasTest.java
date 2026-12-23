package local.tabbridge.viewer;
public class NativeCanvasTest {
    // Simulate the quad shader, standard decoder Y transform and Bitmap upload.
    static int sample(int dest,int size,float flip){
        return flip<0 ? size-1-dest : dest;
    }
    static void geometry(int w,int h,int cw,int ch,int x,int y){
        int origin=(x<<16)|y;
        assert NativeCanvas.fits(origin,cw,ch,w,h);
        for(int row=0;row<h;row++){
            int glRow=h-1-row;
            int canvasRow=sample(glRow,h,NativeCanvas.CANVAS_TO_SCREEN);
            assert canvasRow==row;
            if(row<y||row>=y+ch)continue;
            int movieRow=ch-1-sample(canvasRow-y,ch,NativeCanvas.VIDEO_TO_CANVAS);
            assert movieRow+y==row;
            assert (movieRow+y)/64==row/64;
        }
    }
    static void pointer(int cw,int ch,int dw,int dh,int x,int y){
        NativeCanvas.Pointer box=new NativeCanvas.Pointer();
        for(float fx:new float[]{0,.1f,.5f,.99999f})for(float fy:new float[]{0,.5f,.9f,.99999f}){
            NativeCanvas.Point point=new NativeCanvas.Point(fx*cw,fy*ch,cw,ch);
            for(int hot:new int[]{0,2,10}){
                box.place(point,x,y,dw,dh,hot,hot,20,26);
                assert box.height>=24;
                int tipX=box.left+Math.round(hot*box.width/20f);
                int tipY=box.bottom+box.height-Math.round(hot*box.height/26f);
                assert Math.abs(tipX-(x+fx*dw))<=1.01f;
                assert Math.abs(tipY-(y+(1-fy)*dh))<=1.01f;
                assert box.left+box.width>x&&box.left<x+dw;
                assert box.bottom+box.height>y&&box.bottom<y+dh;
            }
        }
    }
    static void trail(String file)throws Exception{
        java.io.DataInputStream in=new java.io.DataInputStream(new java.io.FileInputStream(file));
        NativeCanvas.Bands bands=new NativeCanvas.Bands();
        java.util.zip.Inflater zip=new java.util.zip.Inflater();
        int w=390,h=258,frames=0;byte[] desktop=new byte[w*h*4];
        while(in.available()>0){
            byte[] data=new byte[in.readInt()];in.readFully(data);
            java.nio.ByteBuffer header=java.nio.ByteBuffer.wrap(data);
            assert header.getInt()==0x52474233;
            int step=header.getInt()-1;assert header.getInt()==w&&header.getInt()==h;
            int count=header.getInt();bands.decode(data,count,w,h,zip);
            for(int i=0;i<count;i++){
                int xy=header.getInt(),size=header.getInt();
                for(int y=xy&65535;y<(xy&65535)+(size&65535);y++)
                    bands.upload.get(desktop,(y*w+(xy>>>16))*4,(size>>>16)*4);
            }
            assert !bands.upload.hasRemaining();
            for(int y=0;y<h;y++)for(int x=0;x<w;x++){
                int dx=x-(step<=2?280:step*17),dy=y-(step<=2?0:(step*23)%180);
                boolean panel=step!=2&&step!=16&&dx>=0&&dy>=0&&dx<110&&dy<94;
                boolean shadow=step!=2&&step!=16&&dx>=-8&&dx<118&&dy>=-8&&dy<102;
                for(int c=0;c<3;c++){
                    int expected=panel?55+c:5+c+(x*3+y*7)%16-(shadow?1:0);
                    assert (desktop[(y*w+x)*4+2-c]&255)==expected:"Old position left a trail at "+step;
                }
                assert desktop[(y*w+x)*4+3]==-1;
            }
            frames++;
            byte[] broken=data.clone();broken[20]=(byte)255;
            try{bands.decode(broken,count,w,h,zip);throw new AssertionError();}catch(java.io.IOException good){}
            data[data.length-1]^=2;
            try{bands.decode(data,count,w,h,zip);throw new AssertionError();}catch(java.io.IOException good){}
        }
        zip.end();in.close();assert frames==16;
        System.out.println("Exact RGB3 menu, one-level shadows, window movement and close: "+frames*w*h+" pixels checked, zero mismatches.");
    }
    public static void main(String[] args)throws Exception{
        if(args.length>0)trail(args[0]);
        for(int[] size:new int[][]{{2560,1600},{1280,800},{1024,640},{960,600},{800,500},{640,400}})
            pointer(size[0],size[1],2560,1600,0,0);
        pointer(1920,1080,2560,1440,0,80);
        pointer(1366,768,1920,1080,240,0);
        pointer(2880,1800,1280,800,0,0);
        int header=NativeCanvas.maskEnd(2560,1600);
        assert header==149;
        byte[] map=new byte[640*400];
        for(int i=0;i<map.length;i++)map[i]=(byte)(i%256);
        java.util.zip.Deflater zip=new java.util.zip.Deflater(1);
        zip.setInput(map);zip.finish();
        byte[] wire=new byte[33000];int n=zip.deflate(wire,header+4,32768);assert zip.finished();zip.end();
        java.nio.ByteBuffer.wrap(wire).putInt(header,n);
        int off=NativeCanvas.mapEnd(wire,header);assert off==header+4+n;
        byte[] out=new byte[map.length],meta=java.util.Arrays.copyOf(wire,off);
        java.util.zip.Inflater inflater=new java.util.zip.Inflater();
        assert NativeCanvas.unpack(meta,header,out,inflater);
        assert java.util.Arrays.equals(out,map);
        assert !NativeCanvas.unpack(meta,header,new byte[map.length-1],inflater);
        assert !NativeCanvas.unpack(meta,header,new byte[map.length+1],inflater);
        meta[meta.length-1]^=1;assert !NativeCanvas.unpack(meta,header,out,inflater);
        inflater.end();
        for(int bad:new int[]{-1,0,32769,Integer.MAX_VALUE}){
            java.nio.ByteBuffer.wrap(wire).putInt(header,bad);
            try{NativeCanvas.mapEnd(wire,header);throw new AssertionError();}catch(java.io.IOException ok){}
        }
        assert !NativeCanvas.VERIFIED.contains("mix(")&&!NativeCanvas.VERIFIED.contains("smoothstep");
        System.out.println("9 pointer layouts, AVC2 headers, all map codes and damaged-map fallback passed.");
        geometry(2560,1600,2560,1600,0,0);
        geometry(2560,1600,1920,1200,338,254);
        geometry(2800,1752,1920,1200,880,552);
        geometry(3120,1440,1920,886,1200,554);
        geometry(1366,768,960,540,164,128);
        assert NativeCanvas.fits(-1,1920,1200,2560,1600);
        assert !NativeCanvas.fits((641<<16),1920,1200,2560,1600);
        assert !NativeCanvas.fits(401,1920,1200,2560,1600);
        for(int fps:new int[]{30,60,90,120}){
            long period=Math.round(1000000.0/fps);
            for(int id:new int[]{1,259,702347,12000000}){
                long time=period*id*1000L;
                assert NativeCanvas.frameId(time,period)==id;
                assert NativeCanvas.frameId(time-1,period)==id;
                assert NativeCanvas.frameId(time+period*500,period)==0;
            }
        }
        NativeCanvas a=new NativeCanvas();a.latch(7);a.pending=new byte[]{7};
        a.latch(7);assert a.pending!=null;
        a.latch(8);assert a.pending==null;
        assert !NativeCanvas.mayDraw(7,a.current,6,0);
        assert NativeCanvas.mayDraw(8,a.current,6,0);
        assert !NativeCanvas.mayDraw(8,a.current,9,0);
        assert !NativeCanvas.mayDraw(8,a.current,6,9);
        a.pending=new byte[]{8};a.clear();assert a.pending==null;
        System.out.println("Native video/RGB orientation, crop edges, callback replacement and timestamps at 30/60/90/120 passed.");
    }
}
