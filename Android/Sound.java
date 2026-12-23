package local.tabbridge.viewer;
import android.media.*;
import android.os.Process;
import java.io.*;
import java.net.Socket;

final class Sound implements Runnable {
    final Viewer app;
    volatile boolean closed;
    volatile Socket current;
    Sound(Viewer a){app=a;new Thread(this,"TabBridge audio").start();}
    void close(){
        closed=true;
        Socket s=current;
        if(s!=null)new Thread(()->{try{s.close();}catch(IOException ignored){}},"TB audio stop").start();
    }
    public void run(){
        Process.setThreadPriority(Process.THREAD_PRIORITY_AUDIO);
        while(!closed){
            try(Socket s=app.socket()){
                current=s;
                if(closed)return;
                app.get(s,"/sound/"+app.key);
                DataInputStream in=new DataInputStream(new BufferedInputStream(s.getInputStream(),16384));
                String status=in.readLine();
                int hz=0;
                if(status!=null&&status.contains(" 200 ")){
                    for(int j=0;j<24;j++){
                        String item=in.readLine();
                        if(item==null||item.length()==0)break;
                        if(item.startsWith("X-Audio-Hz: "))hz=Integer.parseInt(item.substring(12).trim());
                    }
                    if(hz>=8000&&hz<=192000&&!closed)play(in,s.getOutputStream(),hz);
                }
            }catch(Exception ignored){}finally{current=null;}
            if(!closed)try{Thread.sleep(1600);}catch(InterruptedException done){return;}
        }
    }
    void play(DataInputStream in,OutputStream out,int rate)throws Exception{
        int min=AudioTrack.getMinBufferSize(rate,AudioFormat.CHANNEL_OUT_STEREO,AudioFormat.ENCODING_PCM_16BIT);
        if(min<=0)return;
        AudioTrack t=new AudioTrack.Builder()
          .setAudioAttributes(new AudioAttributes.Builder().setUsage(AudioAttributes.USAGE_MEDIA).setContentType(AudioAttributes.CONTENT_TYPE_MOVIE).build())
          .setAudioFormat(new AudioFormat.Builder().setSampleRate(rate).setChannelMask(AudioFormat.CHANNEL_OUT_STEREO).setEncoding(AudioFormat.ENCODING_PCM_16BIT).build())
          .setPerformanceMode(AudioTrack.PERFORMANCE_MODE_LOW_LATENCY)
          .setTransferMode(AudioTrack.MODE_STREAM).setBufferSizeInBytes(Math.max(min,(rate/25)*4)).build();
        try{
            if(closed||t.getState()!=AudioTrack.STATE_INITIALIZED)return;
            byte[] data=new byte[8192];
            t.play();out.write(82);
            int packets=0;
            while(!closed){
                int bytes=in.readInt();
                if(bytes<0||bytes>data.length||bytes%4!=0)return;
                in.readFully(data,0,bytes);
                for(int at=0;!closed&&at<bytes;){
                    int used=t.write(data,at,bytes-at,AudioTrack.WRITE_BLOCKING);
                    if(used<=0)return;
                    at+=used;
                }
                if(++packets%12==0)out.write(65);
            }
        }finally{
            try{t.pause();t.flush();}finally{t.release();}
        }
    }
}
