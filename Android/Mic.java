package local.tabbridge.viewer;
import android.media.*;
import android.os.Process;
import java.io.*;
import java.net.Socket;

// Started only by a local button. No automatic retries or background capture.
final class Mic implements Runnable {
    final Viewer app;
    volatile boolean stopped;
    volatile Socket socket;
    volatile AudioRecord recorder;
    Mic(Viewer owner){app=owner;}
    void close(){
        stopped=true;
        new Thread(()->{
            AudioRecord r=recorder;
            if(r!=null)try{r.stop();}catch(Exception ignored){}
            Socket s=socket;if(s!=null)try{s.close();}catch(IOException ignored){}
        },"TB mic stop").start();
    }
    AudioRecord openRecorder(int min){
        for(int source:new int[]{MediaRecorder.AudioSource.MIC,MediaRecorder.AudioSource.VOICE_RECOGNITION,MediaRecorder.AudioSource.DEFAULT}){
            if(stopped)return null;
            AudioRecord r=null;
            try{
                r=new AudioRecord(source,48000,AudioFormat.CHANNEL_IN_MONO,AudioFormat.ENCODING_PCM_16BIT,Math.max(7680,min));
                if(r.getState()==AudioRecord.STATE_INITIALIZED&&!stopped){
                    r.startRecording();
                    if(r.getRecordingState()==AudioRecord.RECORDSTATE_RECORDING)return r;
                }
            }catch(IllegalArgumentException|IllegalStateException ignored){}
            if(r!=null)r.release();
        }
        return null;
    }
    public void run(){
        String reason="Mic disconnected";
        Wireless wifi=app.wifi;
        AudioRecord record=null;
        try{
            if(wifi==null&&!app.trustedUsb)return;
            try(Socket s=wifi!=null?wifi.channel("PIPE "+app.key):app.socket()){
                socket=s;s.setSoTimeout(12000);
                if(wifi!=null&&!Wireless.line(s).equals("OPEN"))return;
                app.get(s,"/mic/"+app.key);
                DataInputStream in=new DataInputStream(new BufferedInputStream(s.getInputStream()));
                String status=in.readLine();
                if(status==null||!status.contains(" 200 ")){
                    reason=status!=null&&status.length()>=12?MicPolicy.problem(Integer.parseInt(status.substring(9,12))):"Mac closed the microphone connection.";return;
                }
                String h;while((h=in.readLine())!=null&&!h.isEmpty()){}
                if(stopped||h==null)return;
                s.setSoTimeout(2000);
                Process.setThreadPriority(Process.THREAD_PRIORITY_AUDIO);
                int mono=AudioFormat.CHANNEL_IN_MONO,pcm=AudioFormat.ENCODING_PCM_16BIT;
                int min=AudioRecord.getMinBufferSize(48000,mono,pcm);
                reason="Tablet microphone unavailable";
                if(min<=0)return;
                record=openRecorder(min);recorder=record;
                if(stopped||record==null)return;
                byte[] frame=new byte[960];OutputStream out=s.getOutputStream();
                reason="Tablet mic stopped";
                int count=0;
                while(!stopped){
                    int offset=0;
                    while(!stopped&&offset<frame.length){
                        int n=record.read(frame,offset,frame.length-offset);
                        if(n<=0)return;
                        offset+=n;
                    }
                    if(stopped)return;
                    out.write(frame);
                    if(++count%20==0){
                        int reply=in.read();
                        if(reply!=65){reason="Mac input stopped. Check Sound → Input → TabBridge.";return;}
                        if(count==20)app.runOnUiThread(()->app.micLive(this));
                    }
                }
            }
        }catch(SecurityException denied){reason="Enable Android microphone permission in App info.";}
        catch(Exception ignored){}finally{
            if(record!=null){try{record.stop();}catch(Exception ignored){}record.release();}
            recorder=null;
            if(wifi!=null)wifi.drop(socket);
            socket=null;String message=reason;
            app.runOnUiThread(()->app.micDone(this,message));
        }
    }
}
