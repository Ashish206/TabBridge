// Exercise the production /mic receiver with a fake HAL and deterministic PCM.
// No device capture, audio device changes, or network listeners.
#import "Source/Display.h"
#import "Source/AudioRoute.h"
#import <assert.h>
static int accepted;
static AudioDeviceID route=9;
@interface TestInput : TBMic
@end
@implementation TestInput
-(BOOL)start{return YES;}
-(void)push:(const int16_t*)samples{
    assert(samples[0]==-8192&&samples[479]==4096);
    accepted++;
}
-(void)stop{}
@end
#define tbTablet() 9
#define tbDefault(property) route
#define TBMic TestInput
#import "Source/Relay.h"
#undef TBMic
#undef tbTablet
#undef tbDefault
int main(){@autoreleasepool{
    alarm(8);
    Relay *r=[Relay new];r.micAllowed=YES;r.connected=YES;r.drawn=YES;
    assert(![r takeMicRequest:10]);
    r.askDeadline=15;r.micAllowed=NO;assert(![r takeMicRequest:11]);
    r.micAllowed=YES;assert([r takeMicRequest:12]&&![r takeMicRequest:13]);
    r.askDeadline=14;assert(![r takeMicRequest:15]);
    int pair[2];assert(!socketpair(AF_UNIX,SOCK_STREAM,0,pair));
    int io=pair[0],client=pair[1];
    route=3;
    [r microphone:io header:@"HTTP/1.1 200 OK\r\n"];
    char line[256]={};assert(read(client,line,sizeof(line)-1)>0);
    assert(strstr(line,"409 Unavailable")&&accepted==0&&!r.micBusy);
    route=9;r.drawn=NO;
    dispatch_semaphore_t done=dispatch_semaphore_create(0);
    dispatch_async(dispatch_get_global_queue(QOS_CLASS_DEFAULT,0),^{@autoreleasepool{
        [r microphone:io header:@"HTTP/1.1 200 OK\r\n"];
        dispatch_semaphore_signal(done);
    }});
    usleep(120000);assert(!r.micLive);r.drawn=YES;
    memset(line,0,sizeof line);
    for(size_t pos=0;pos<sizeof(line)-1&&!strstr(line,"\r\n\r\n");pos++)assert(read(client,line+pos,1)==1);
    assert(strstr(line,"200 OK")&&strstr(line,"application/octet-stream"));
    int16_t frame[MicPacket]={-8192};frame[479]=4096;
    for(int i=1;i<=60;i++){
        assert(sendBytes(client,frame,31));
        assert(sendBytes(client,(char*)frame+31,sizeof(frame)-31));
        if(i%20==0){char reply;assert(read(client,&reply,1)==1&&reply=='A'&&r.micLive);}
    }
    assert(r.micPeak==8192);
    shutdown(client,SHUT_WR);
    assert(dispatch_semaphore_wait(done,dispatch_time(DISPATCH_TIME_NOW,2*NSEC_PER_SEC))==0);
    assert(accepted==60&&!r.micBusy&&!r.micLive&&r.micPeak==0);
    close(io);close(client);alarm(0);
    puts("Microphone relay passed: wrong input, late video, 60 split packets, 3 replies, peak and disconnect.");
}}
