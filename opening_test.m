// Feed synthetic captures to the real sender and acknowledge packets locally.
// No desktop capture, USB access, or network traffic.
#import "Source/Display.h"
#import <sys/socket.h>
#include <assert.h>
static ssize_t collect(int,const void *,size_t,int);
// A deterministic encoder stub isolates the sender on machines where
// VideoToolbox or IOSurface access is unavailable to command line tests.
// The live Test motion panel separately measures real hardware decoding.
#import "Source/MonitorEncoder.h"
#import "Source/MotionScaler.h"
@interface FakeEncoder : MonitorEncoder
@end
@implementation FakeEncoder
-(instancetype)initWithWidth:(int32_t)w height:(int32_t)h fps:(int)fps pixelFormat:(OSType)fmt {return [super init];}
-(BOOL)submit:(CVPixelBufferRef)pixel forceKeyframe:(BOOL)key completion:(TBEncodedFrameHandler)done {
    assert(pixel);done([NSData dataWithBytes:"test" length:4],key);return YES;
}
-(void)drain{}
@end
@interface FakeScaler : TBMotionScaler
@end
@implementation FakeScaler
-(id)initWithWidth:(int)w height:(int)h{return [super init];}
-(id)crop:(CVPixelBufferRef)pixel x:(int)x y:(int)y width:(int)w height:(int)h{
    assert(x<=500&&y<=400&&x+w>=2100&&y+h>=1280);return (__bridge id)pixel;
}
-(id)scale:(CVPixelBufferRef)pixel{return (__bridge id)pixel;}
@end
#define MonitorEncoder FakeEncoder
#define TBMotionScaler FakeScaler
#define send collect
#import "Source/Relay.h"
#undef send
static Relay *relay;
static unsigned mapped,exactCount,videoCount,jpegCount;
static char lastType[5];
static ssize_t collect(int fd,const void *p,size_t n,int flags){
    if(n>=20){
        memcpy(lastType,p,4);
        if(!strcmp(lastType,"RGB2"))exactCount++;
        else if(!strcmp(lastType,"RGB3"))exactCount++;
        else if(!strcmp(lastType,"AVC1"))videoCount++;
        else if(!strcmp(lastType,"AVC2")){
            videoCount++;mapped++;
            uint32_t nmap;assert(n>196);memcpy(&nmap,(const uint8_t *)p+192,4);
            assert(ntohl(nmap)+196+4==n);
            assert(!memcmp((const uint8_t *)p+n-4,"test",4));
        }
        else if(!strcmp(lastType,"AWM1"))assert(relay.heldOnTab||relay.fullApp);
        else if(!strcmp(lastType,"JPG1"))jpegCount++;
        else assert(0);
        uint32_t serial=0;memcpy(&serial,(const char*)p+4,4);
        assert(ntohl(serial)==relay.confirmed+1);
        relay.lastAck=NSProcessInfo.processInfo.systemUptime;
        relay.settled=!strcmp(lastType,"RGB2")||!strcmp(lastType,"RGB3");
        relay.confirmed=ntohl(serial);
    }
    return n;
}
static id sample(unsigned value){
    CVPixelBufferRef buf;
    assert(!CVPixelBufferCreate(NULL,2800,1752,kCVPixelFormatType_32BGRA,NULL,&buf));
    assert(!CVPixelBufferLockBaseAddress(buf,0));
    size_t stride=CVPixelBufferGetBytesPerRow(buf);
    uint8_t *data=CVPixelBufferGetBaseAddress(buf);
    memset(data,63,1752*stride);
    for(int y=400;y<1280;y++)memset(data+y*stride+4*500,value,1600*4);
    CVPixelBufferUnlockBaseAddress(buf,0);
    return CFBridgingRelease(buf);
}
static void publish(id image){relay.pixel=image;[relay wakeSender];}
int main(void){@autoreleasepool{
    relay=[Relay new];relay.nativeActive=YES;relay.fps=120;relay.videoWidth=1920;relay.crisp=YES;relay.adaptive=YES;
    id a=sample(77),b=sample(174);
    relay.clickUntil=NSProcessInfo.processInfo.systemUptime+4;
    dispatch_semaphore_t done=dispatch_semaphore_create(0);
    dispatch_async(dispatch_get_global_queue(QOS_CLASS_USER_INITIATED,0),^{
        [relay motion:-1 generation:0 preferAVC:YES verifiedCells:YES bands:NO];dispatch_semaphore_signal(done);
    });
    publish(a);
    for(int i=0;!relay.confirmed&&i<500;i++)usleep(2000);
    assert(relay.confirmed==1);
    relay.fullApp=YES;[relay wakeSender];
    for(int i=0;relay.confirmed<2&&i<500;i++)usleep(2000);
    assert(relay.confirmed==2&&relay.warmCount==1&&!strcmp(lastType,"AWM1"));
    publish(b);
    for(int i=0;relay.confirmed<3&&i<500;i++)usleep(2000);
    assert(relay.confirmed==3&&exactCount==2);
    relay.clickSerial++;
    for(int n=0;n<54;n++){publish(n%2?b:a);usleep(8333);}
    usleep(220000);
    assert(!strcmp(lastType,"RGB2")&&exactCount>=3&&videoCount>0);
    // An isolated small movement should use the first available video
    // frame without needing a second capture to validate motion.
    id popup=sample(174);
    CVPixelBufferRef img=(__bridge CVPixelBufferRef)popup;
    CVPixelBufferLockBaseAddress(img,0);
    for(int y=640;y<780;y++)memset((uint8_t*)CVPixelBufferGetBaseAddress(img)+y*CVPixelBufferGetBytesPerRow(img)+1024*4,215,280*4);
    CVPixelBufferUnlockBaseAddress(img,0);
    relay.holdFraction=CGPointMake(.5,.42);relay.holdStart=NSProcessInfo.processInfo.systemUptime;
    relay.heldOnTab=YES;[relay wakeSender];
    for(int i=0;relay.warmCount<2&&i<120;i++)usleep(1000);
    usleep(10000);
    assert(relay.warmCount==2&&!strcmp(lastType,"AWM1"));
    relay.heldOnTab=NO;
    unsigned base=relay.confirmed,previousVideo=videoCount;
    relay.clickUntil=0;relay.dragStart=NSProcessInfo.processInfo.systemUptime;
    relay.dragUntil=relay.dragStart+.060;
    publish(popup);
    for(int i=0;relay.confirmed==base&&i<100;i++)usleep(1000);
    assert(relay.confirmed==base+1&&videoCount==previousVideo+1&&relay.dragFrames==1);
    usleep(120000);
    assert(relay.confirmed==base+2&&!strcmp(lastType,"RGB2"));
    assert(relay.dragMS>0&&mapped>0);
    puts("First small drag went directly to video, final repair arrived with no new input");
    // A 10-tile strip is much smaller than the ordinary video cutoff.
    // Repeated presses should not restart protection in every animation.
    unsigned exactBefore=exactCount;
    unsigned sentBefore=videoCount;
    relay.dragUntil=0;
    relay.clickUntil=NSProcessInfo.processInfo.systemUptime+1;
    for(int i=0;i<32;i++){
        if(i%8==0){
            relay.clickSerial++;
            if(i)relay.repeatUntil=NSProcessInfo.processInfo.systemUptime+.24;
        }
        publish(i%2?popup:b);usleep(8333);
    }
    usleep(250000);
    printf("Repeated tab changes: %u video, %u lossless, final %s\n",videoCount-sentBefore,exactCount-exactBefore,lastType);
    assert(videoCount>=sentBefore+20&&exactCount-exactBefore<=3&&!strcmp(lastType,"RGB2"));
    relay.repeatUntil=0;relay.clickUntil=0;
    TBMotionRun burst={0};TBChanges desktop={0},strip={0};
    for(int y=0;y<26;y++)for(int x=0;x<42;x++)tbMark(&desktop,x,y);
    for(int x=4;x<14;x++)tbMark(&strip,x,2);
    assert(tbRunUpdate(&burst,&desktop,2800,1752,1,NO,NO));
    burst=(TBMotionRun){0};
    assert(!tbRunUpdate(&burst,&strip,2800,1752,2,YES,NO));
    assert(tbRunUpdate(&burst,&strip,2800,1752,2.009,YES,NO));
    assert(!tbRunUpdate(&burst,&strip,2800,1752,2.3,YES,NO));
    assert(tbRunUpdate(&burst,&strip,2800,1752,2.6,YES,YES));
    puts("First screen transition, isolated selection and repeated press classification passed");
    unsigned warmBefore=relay.warmCount;
    usleep(520000);assert(relay.warmCount==warmBefore);
    relay.approachFraction=CGPointMake(.5,.42);
    relay.approach=NSProcessInfo.processInfo.systemUptime;[relay wakeSender];
    usleep(90000);assert(relay.warmCount==warmBefore+1);
    assert(!strcmp(lastType,"AWM1"));
    puts("Viewer primed on connection and return, no idle stream");
    relay.ended=YES;[relay wakeSender];
    assert(!dispatch_semaphore_wait(done,dispatch_time(DISPATCH_TIME_NOW,NSEC_PER_SEC)));
    printf("Synthetic animation (stub encoder): %u RGB packets, %u AVC (%u native), %u fallback, %u bursts, final %s\n",exactCount,videoCount,relay.windowCount,jpegCount,relay.openingBursts,lastType);
    assert(relay.openingBursts&&videoCount+jpegCount>0&&exactCount>=3);
    assert(videoCount>0&&relay.windowCount==videoCount&&jpegCount==0);
    relay=[Relay new];relay.nativeActive=YES;relay.crisp=YES;relay.adaptive=YES;relay.fps=90;relay.videoWidth=1920;
    unsigned videoBefore=videoCount;
    dispatch_async(dispatch_get_global_queue(QOS_CLASS_USER_INITIATED,0),^{
        [relay motion:-1 generation:0 preferAVC:YES verifiedCells:YES bands:YES];dispatch_semaphore_signal(done);
    });
    publish(b);
    for(int i=0;!relay.confirmed&&i<500;i++)usleep(2000);
    assert(relay.confirmed==1);
    for(int j=0;j<12;j++){
        if(j<4)relay.clickUntil=NSProcessInfo.processInfo.systemUptime+.7;
        else{relay.clickUntil=0;relay.dragStart=NSProcessInfo.processInfo.systemUptime;relay.dragUntil=relay.dragStart+.10;}
        publish(j%2?b:popup);
        for(int i=0;relay.confirmed<j+2&&i<300;i++)usleep(1000);
        assert(relay.confirmed==j+2&&!strcmp(lastType,"RGB3")&&relay.settled);
    }
    assert(videoCount==videoBefore&&relay.dragFrames>=8);
    unsigned small=exactCount;
    // A large, repeated drag should stay on the asynchronous encoder.
    // Exercising a top-row change previously forced RGB until idle.
    relay.dragStart=NSProcessInfo.processInfo.systemUptime;
    relay.dragUntil=relay.dragStart+1;
    for(int j=0;j<12;j++){
        unsigned before=relay.confirmed;
        publish(j%2?b:a);
        for(int i=0;relay.confirmed==before&&i<200;i++)usleep(1000);
        assert(relay.confirmed==before+1&&!strncmp(lastType,"AVC",3));
    }
    assert(exactCount==small&&videoCount>=videoBefore+12);
    relay.dragUntil=0;
    for(int i=0;i<600&&exactCount==small;i++)usleep(1000);
    assert(!strcmp(lastType,"RGB2")&&relay.settled&&exactCount==small+1);
    // A noisy small update is also bounded by compressed output size.
    CVPixelBufferRef noisy=(__bridge CVPixelBufferRef)popup;
    CVPixelBufferLockBaseAddress(noisy,0);
    for(int y=0;y<128;y++)arc4random_buf((uint8_t*)CVPixelBufferGetBaseAddress(noisy)+y*CVPixelBufferGetBytesPerRow(noisy),512);
    CVPixelBufferUnlockBaseAddress(noisy,0);
    TBChanges top={0};
    for(int j=0;j<2;j++)for(int k=0;k<2;k++)tbMark(&top,k,j);
    assert(!tbInteractiveBands(noisy,&top,1,120,NO));
    assert(!tbInteractiveBands(noisy,&top,1,120,YES));
    relay.ended=YES;[relay wakeSender];
    assert(!dispatch_semaphore_wait(done,dispatch_time(DISPATCH_TIME_NOW,NSEC_PER_SEC)));
    puts("Small interactions stayed RGB, 12 large drag frames used video and one final RGB repair. Noisy patches stayed within budget.");

}}
