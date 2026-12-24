#import <sys/socket.h>
#import <arpa/inet.h>
#import <netinet/tcp.h>
#import <unistd.h>
#import <fcntl.h>
#import "Sharp.h"
#import "PanelFit.h"
#import "Regions.h"
#import "Animation.h"
#import "ClickGuard.h"
#import "MonitorEncoder.h"
#import "MotionScaler.h"
#import <stdatomic.h>
#import "SecureIO.h"

static BOOL sendBytes(int fd,const void *data,size_t n) {
    if(tbChannel)return tbWrite(data,n);
    const char *p=data;
    while(n){ssize_t k=send(fd,p,n,0);if(k<=0)return NO;p+=k;n-=k;}
    return YES;
}
static BOOL sendString(int fd,NSString *s){
    return sendBytes(fd,s.UTF8String,strlen(s.UTF8String));
}
static BOOL sendFrame(int fd,NSData *data){
    uint32_t size=htonl((uint32_t)data.length);
    return sendBytes(fd,&size,4) && sendBytes(fd,data.bytes,data.length);
}
#import "Touch.h"
#import "AudioRoute.h"
#import "Handoff.h"
#import "Sound.h"
#import "LinkHealth.h"
@interface Relay:NSObject<SCStreamOutput,SCStreamDelegate>{
    atomic_bool _wakePosted;
    TBChanges _redrawn;
    BOOL _unknownRedraw;
    TBClickState _mouse;
    double _pressTime;
    CGPoint _pressPosition;
}
@property(atomic) BOOL autoQuality,allowText,deviceDisconnect,cableReady;
@property(atomic) int tier,displayRate;
@property(atomic) double mbps,ackMS;
@property(atomic) unsigned skipped;
@property(atomic,copy) NSString *viewerBuild;
@property(atomic) BOOL micBusy,micAllowed,micLive,deviceOnly;
@property(atomic) BOOL playerReady;
@property(atomic) int micPeak;
@property(atomic) double controlsSeen,askDeadline,promptSent;
-(BOOL)takeMicRequest:(double)now;
@property(atomic,copy) NSString *micIssue;
@property(atomic) BOOL audioEnabled,audioBusy,audioLive,audioPlaying;
@property(atomic,copy) NSString *audioProblem;
@property(atomic) int audioRate;
@property int fps,videoWidth;
@property(strong) TBPanelFit *panelFit;
@property(atomic) BOOL touch,wireless,prepared,sharingMain;
@property(atomic,strong) TBHandoff *candidate;
@property(atomic) BOOL videoWifi,tabletSwitch;
@property(atomic) double routeSeen,joinUntil;
@property(atomic,strong) TBPairOffer *enrollment;
@property(atomic,copy) NSString *usbIdentity;
@property(atomic) BOOL wifiAbsent,networkChanged;
@property(atomic) NSInteger visibleGeneration;
@property(atomic) NSInteger inputID;
@property(atomic) double swipeTime;
@property(atomic) BOOL swipeNext;
@property BOOL crisp,preferNative;
@property(atomic) BOOL nativeActive;
@property(atomic) double clickUntil,selectionTestUntil;
@property(atomic) double dragStart,dragUntil,testDragStart,dragMS,testDragMS;
@property(atomic) BOOL heldOnTab;
@property(atomic) double holdStart,testHoldStart;
@property(atomic) CGPoint holdFraction;
@property(atomic) unsigned warmCount;
@property(atomic) unsigned dragFrames,animationFrames,sceneStarts;
@property(atomic) double animationAck,repeatUntil,approach;
@property(atomic) CGPoint approachFraction;
@property(atomic) unsigned animationAcks;
@property(atomic) unsigned clickSerial,openingBursts,guardedPatches,guardedLarge,actualPatches;
@property(atomic) unsigned clicksRGB,losslessRestores,windowCount,maskedCount;
@property(atomic) unsigned captures,paintCount,tickCount;
@property(strong) dispatch_semaphore_t wake;
@property(atomic) BOOL ended,connected,drawn;
@property(atomic,strong) NSData *latest;
@property(atomic,strong) Raster *raster;
@property BOOL sharp,adaptive;
@property(atomic,strong) id pixel;
@property(atomic) BOOL fullApp,videoVerified,usingHardware,settled;
@property(atomic) unsigned videoCount,peakFPS,decodedFPS;
@property(atomic) double lastAck;
@property(atomic) int videoPath;
@property(atomic) BOOL requestKey;
@property(atomic) NSInteger lastFrameStatus;
@property CGDirectDisplayID displayID;
@property(atomic) BOOL pointerReady;
@property(atomic) unsigned pointerMoves,mapCount,exactFrames;
@property(atomic,copy) NSString *shape;
@property(strong) dispatch_source_t cursorTimer;
@property(atomic) unsigned confirmed;
@property(atomic) BOOL snapped;
@property(atomic) NSInteger generation;
@property(atomic) int decodedWidth, decodedHeight, viewWidth, viewHeight;
@property(atomic) BOOL fullscreen;
@property(atomic) double lastSeen;
@property(strong) dispatch_source_t source;
@property(strong) dispatch_semaphore_t limit;
@property(strong) CIContext *context;
@property(copy) NSString *key;
@property(copy) void (^failure)(NSString *);
@property int port;
@property CGFloat quality;
@end

@implementation Relay
-(NSString*)metrics{
    NSString *path=self.nativeActive?@"Native":self.fullApp?@"WebView":@"Browser";
    return [NSString stringWithFormat:@"%@  ·  %@  ·  %d × %d\n%d FPS drawn  /  %d target  ·  %.1f Mbps video\n%@  ·  %u captures skipped\n%@  ·  %@",
        self.wireless?@"Wi-Fi":@"USB-C",path,(int)self.decodedWidth,(int)self.decodedHeight,self.displayRate,self.fps,self.mbps,
        self.ackMS>0?[NSString stringWithFormat:@"%.0f ms frame ACK",self.ackMS]:@"Waiting for frames",self.skipped,
        self.autoQuality?(@[@"Full quality",@"Balanced",@"Saving bandwidth"][MIN(2,MAX(0,self.tier))]):@"Fixed quality",
        self.settled?@"Still detail":@"Motion"];
}
// An explicit one-shot action from the Viewer. Clipboard data never goes
// into URLs, history, telemetry or preferences. No background polling.
-(NSString*)tool:(NSString*)action{
    if(self.ended||!self.drawn)return @"NO";
    if([action isEqual:@"STATS"])return [@"INFO " stringByAppendingString:[[[self metrics] dataUsingEncoding:NSUTF8StringEncoding] base64EncodedStringWithOptions:0]];
    if([action isEqual:@"LEAVE"]){self.deviceDisconnect=YES;return @"OK";}
    if(!self.allowText)return @"DISABLED";
    if(![action isEqual:@"READ"]&&![action hasPrefix:@"WRITE "])return @"NO";
    __block NSString *answer=@"EMPTY";
    void (^transfer)(void)=^{
        if(!self.allowText||self.ended)return;
        NSPasteboard *board=NSPasteboard.generalPasteboard;
        if([action isEqual:@"READ"]){
            NSData *d=[[board stringForType:NSPasteboardTypeString] dataUsingEncoding:NSUTF8StringEncoding];
            if(d.length>16384)answer=@"LONG";
            else if(d.length)answer=[@"TEXT " stringByAppendingString:[d base64EncodedStringWithOptions:0]];
        }else{
            NSData *d=[[NSData alloc]initWithBase64EncodedString:[action substringFromIndex:6] options:0];
            NSString *s=[[NSString alloc]initWithData:d encoding:NSUTF8StringEncoding];
            if(d.length&&d.length<=16384&&s.length){
                [board clearContents];answer=[board setString:s forType:NSPasteboardTypeString]?@"OK":@"NO";
            }
        }
    };
    if(NSThread.isMainThread)transfer();else dispatch_sync(dispatch_get_main_queue(),transfer);
    return answer;
}
-(instancetype)init {
    if((self=[super init])){
        _key=NSUUID.UUID.UUIDString;
        _limit=dispatch_semaphore_create(12);
        _quality=.81;_fps=60;_wake=dispatch_semaphore_create(0);atomic_init(&_wakePosted,false);
    }return self;
}
// The capture thread publishes only the latest frame. Coalesce wakeups so
// that a slow consumer never queues a backlog of stale captures.
-(void)wakeSender{
    if(!atomic_exchange(&_wakePosted,true))dispatch_semaphore_signal(self.wake);
}
-(void)waitForWork{
    if(!dispatch_semaphore_wait(self.wake,dispatch_time(DISPATCH_TIME_NOW,5*NSEC_PER_MSEC)))
        atomic_store(&_wakePosted,false);
}
// Cursor coordinates bypass image compression and image delivery backpressure.
// Sample the system cursor artwork on the main queue, only on our own screen.
-(void)trackPointer:(CGDirectDisplayID)i{
    self.displayID=i;
    self.cursorTimer=dispatch_source_create(DISPATCH_SOURCE_TYPE_TIMER,0,0,dispatch_get_main_queue());
    __weak Relay *weak=self;
    dispatch_source_set_timer(self.cursorTimer,DISPATCH_TIME_NOW,80*NSEC_PER_MSEC,8*NSEC_PER_MSEC);
    dispatch_source_set_event_handler(self.cursorTimer,^{
        Relay *server=weak;
        if(!server||server.ended||!server.connected)return;
        CGEventRef ev=CGEventCreate(NULL);if(!ev)return;
        CGPoint pt=CGEventGetLocation(ev);CFRelease(ev);
        if(!CGRectContainsPoint(CGDisplayBounds(i),pt))return;
        NSCursor *cursor=NSCursor.currentSystemCursor?:NSCursor.arrowCursor;
        NSImage *im=cursor.image;
        if(!im||im.size.width<1||im.size.height<1||im.size.width>128||im.size.height>128){
            cursor=NSCursor.arrowCursor;im=cursor.image;
        }
        NSBitmapImageRep *rep=[NSBitmapImageRep imageRepWithData:im.TIFFRepresentation];
        NSData *png=[rep representationUsingType:NSBitmapImageFileTypePNG properties:@{}];
        if(!png.length)return;
        NSString *shape=[NSString stringWithFormat:@"S %.2f %.2f %.2f %.2f %@\n",cursor.hotSpot.x,cursor.hotSpot.y,im.size.width,im.size.height,[png base64EncodedStringWithOptions:0]];
        if(![server.shape isEqual:shape])server.shape=shape;
    });dispatch_resume(self.cursorTimer);
}
-(void)sampleClick:(CGPoint)pt inside:(BOOL)inside{
    // No event tap, keyboard data, or input forwarding. Use only the current
    // button state and event counts to classify this display's next update.
    @synchronized(self){
        TBPointerSample snapshot=tbMouseSnapshot(pt,inside);
        if(inside&&((_mouse.initialized&&snapshot.presses!=_mouse.presses)||(!_mouse.held&&snapshot.down))){
            double t=NSProcessInfo.processInfo.systemUptime;
            // The plus button can move horizontally as each tab opens.
            self.repeatUntil=(_pressTime>0&&t-_pressTime<.55&&fabs(pt.y-_pressPosition.y)<48&&
                              fabs(pt.x-_pressPosition.x)<380)?t+.24:0;
            _pressTime=t;_pressPosition=pt;self.clickSerial++;
        }
        tbClickUpdate(&_mouse,snapshot,NSProcessInfo.processInfo.systemUptime);
        BOOL held=_mouse.local&&_mouse.held&&!_mouse.dragged;
        if(held&&!self.heldOnTab){
            CGRect frame=CGDisplayBounds(self.displayID);
            self.holdFraction=CGPointMake((pt.x-frame.origin.x)/MAX(1,frame.size.width),
                                        (pt.y-frame.origin.y)/MAX(1,frame.size.height));
            self.holdStart=NSProcessInfo.processInfo.systemUptime;
        }
        self.heldOnTab=held;
        self.clickUntil=_mouse.until;
        self.dragStart=_mouse.dragStart;
        BOOL changed=self.dragUntil!=_mouse.dragUntil;
        self.dragUntil=_mouse.dragUntil;
        if(changed)[self wakeSender];
    }
}
-(void)pointer:(int)fd{
    NSString *previousShape=nil;
    CGPoint last=CGPointMake(-2,-2);CGRect box=CGRectZero;
    double sent=0,lastBounds=-1,movedAt=0;
    while(!self.ended){@autoreleasepool{
        double now=NSProcessInfo.processInfo.systemUptime;
        if(now-lastBounds>.25){box=CGDisplayBounds(self.displayID);lastBounds=now;}
        CGEventRef ev=CGEventCreate(NULL);
        if(!ev){usleep(10000);continue;}
        CGPoint pt=CGEventGetLocation(ev);CFRelease(ev);
        BOOL inside=CGRectContainsPoint(box,pt);
        if(self.crisp&&(inside||last.x>=0||self.clickUntil>now))[self sampleClick:pt inside:inside];
        if(inside){pt.x-=box.origin.x;pt.y-=box.origin.y;}
        else pt=CGPointMake(-1,-1);
        if(self.crisp&&inside&&!CGPointEqualToPoint(pt,last)){
            if(last.x<0||now-movedAt>.50){
                self.approachFraction=CGPointMake(pt.x/MAX(1,box.size.width),pt.y/MAX(1,box.size.height));
                self.approach=now;[self wakeSender];
            }
            movedAt=now;
        }
        NSString *shape=self.shape;
        if(shape&&previousShape!=shape){if(!sendString(fd,shape))break;previousShape=shape;}
        if(!CGPointEqualToPoint(pt,last)||now-sent>.5){
            if(!sendString(fd,[NSString stringWithFormat:@"P %.2f %.2f %.0f %.0f\n",pt.x,pt.y,box.size.width,box.size.height]))break;
            last=pt;sent=now;
        }
        usleep(pt.x<0?10000:(self.heldOnTab?1800:(self.fps>60?3900:7500)));
    }}
}
-(void)stopUSB{
    if(self.source){dispatch_source_cancel(self.source);self.source=nil;}self.port=0;
}
-(BOOL)pictureOnWifi:(BOOL)wifi{
    @synchronized(self){
        return !self.ended&&self.connected&&self.drawn&&self.generation>0&&self.visibleGeneration==self.generation&&self.videoWifi==wifi;
    }
}
-(BOOL)start{
    if(self.source)return YES;
    int fd=socket(AF_INET,SOCK_STREAM,0);if(fd<0)return NO;
    fcntl(fd,F_SETFD,FD_CLOEXEC);fcntl(fd,F_SETFL,O_NONBLOCK);
    struct sockaddr_in addr={.sin_len=sizeof(addr),.sin_family=AF_INET,.sin_addr.s_addr=htonl(INADDR_LOOPBACK),.sin_port=0};
    socklen_t length=sizeof(addr);
    if(bind(fd,(void*)&addr,length)||listen(fd,8)||getsockname(fd,(void*)&addr,&length)){close(fd);return NO;}
    self.port=ntohs(addr.sin_port);
    dispatch_queue_t q=dispatch_queue_create("TabBridge.accept",DISPATCH_QUEUE_SERIAL);
    self.source=dispatch_source_create(DISPATCH_SOURCE_TYPE_READ,fd,0,q);
    __weak Relay *weak=self;
    dispatch_source_set_event_handler(self.source,^{
        Relay *server=weak;
        int client=accept(fd,NULL,NULL);if(client<0)return;
        if(!server||server.ended||dispatch_semaphore_wait(server.limit,DISPATCH_TIME_NOW)){close(client);return;}
        fcntl(client,F_SETFD,FD_CLOEXEC);fcntl(client,F_SETFL,0);
        dispatch_async(dispatch_get_global_queue(QOS_CLASS_USER_INITIATED,0),^{
            @autoreleasepool{[server handle:client];close(client);dispatch_semaphore_signal(server.limit);}
        });
    });
    dispatch_source_set_cancel_handler(self.source,^{close(fd);});
    dispatch_resume(self.source);return YES;
}
-(void)handle:(int)fd{
    struct timeval t={2,0};int one=1;
    setsockopt(fd,SOL_SOCKET,SO_NOSIGPIPE,&one,sizeof(one));
    setsockopt(fd,IPPROTO_TCP,TCP_NODELAY,&one,sizeof(one));
    setsockopt(fd,SOL_SOCKET,SO_RCVTIMEO,&t,sizeof(t));
    setsockopt(fd,SOL_SOCKET,SO_SNDTIMEO,&t,sizeof(t));
    // Allow sequential acknowledgements to reuse the USB connection.
    for(;;){@autoreleasepool{
        if(![self request:fd])return;
    }}
}
-(BOOL)takeMicRequest:(double)now{
    @synchronized(self){
        if(!self.micAllowed||self.micBusy||self.ended||!self.drawn||!self.connected||self.askDeadline<=now)return NO;
        self.askDeadline=0;self.promptSent=now;
        return YES;
    }
}
-(void)microphone:(int)fd header:(NSString*)header{
    // The Android Connect button may reach the Mac ahead of frame one.
    // Wait only for the display handshake. No microphone data is read yet.
    for(int i=0;i<80&&!self.ended&&(!self.connected||!self.drawn||!self.micAllowed);i++)usleep(100000);
    AudioDeviceID tablet=tbTablet();
    @synchronized(self){
        int code=!tablet?503:tablet!=tbDefault(TBIn)?409:self.micBusy?423:
            !self.micAllowed||self.ended||!self.drawn||!self.connected?425:0;
        if(code){sendString(fd,[NSString stringWithFormat:@"HTTP/1.1 %d Unavailable\r\nConnection: close\r\n\r\n",code]);return;}
        self.micBusy=YES;self.askDeadline=0;self.promptSent=0;self.micIssue=nil;self.micPeak=0;
    }
    TBMic *mic=[TBMic new];
    @try{
        if(![mic start]){self.micIssue=mic.failure;sendString(fd,@"HTTP/1.1 503 Unavailable\r\nConnection: close\r\n\r\n");return;}
        if(!sendString(fd,[header stringByAppendingString:@"Content-Type: application/octet-stream\r\n\r\n"]))return;
        int16_t samples[MicPacket];unsigned count=0;int highest=0;
        while(!self.ended&&self.micAllowed&&self.connected){
            size_t used=0;
            while(used<sizeof samples){
                ssize_t n=tbRead(fd,(char*)samples+used,sizeof samples-used);if(n<=0)return;
                used+=n;
            }
            if(self.ended||!self.micAllowed||!self.connected)return;
            if(count%20==0&&tbDefault(TBIn)!=tablet)return;
            [mic push:samples];self.micLive=YES;
            for(unsigned j=0;j<MicPacket;j++)highest=MAX(highest,abs((int)samples[j]));
            if((count+1)%50==0){self.micPeak=highest;highest=0;}
            if(++count%20==0&&!sendBytes(fd,"A",1))return;
        }
    }@finally{
        [mic stop];self.micPeak=0;self.micLive=NO;self.micBusy=NO;
    }
}
-(void)audio:(int)fd header:(NSString*)header{
    @synchronized(self){
        if(self.audioBusy||!self.audioEnabled||self.ended||!self.connected||!self.drawn){
            sendString(fd,@"HTTP/1.1 204 No Content\r\nConnection: close\r\n\r\n");return;
        }
        self.audioBusy=YES;
    }
    TBSound *audio=[TBSound new];audio.deviceOnly=self.deviceOnly;
    @try{
        if(![audio prepare]){self.audioProblem=audio.error;return;}
        if(!sendString(fd,[header stringByAppendingFormat:@"Content-Type: application/octet-stream\r\nX-Audio-Hz: %d\r\n\r\n",audio.rate]))return;
        char ack=0;
        if(tbRead(fd,&ack,1)!=1||ack!='R'||!self.audioEnabled||self.ended||!self.connected)return;
        if(![audio start]){self.audioProblem=audio.error;return;}
        self.audioProblem=nil;self.audioRate=audio.rate;self.playerReady=YES;
        TBPCM packet;unsigned count=0;
        double start=NSProcessInfo.processInfo.systemUptime,heard=0;BOOL received=NO;
        while(!self.ended&&self.audioEnabled&&self.connected&&audio.deviceOnly==self.deviceOnly){@autoreleasepool{
            // Reopen after the mic creates our audio process so we can
            // exclude it, otherwise the speaker could play the mic feed.
            if(self.micBusy&&!audio.excludesSelf){self.audioProblem=@"Restarting audio";return;}
            BOOL input=[audio next:&packet];
            if(!self.audioEnabled||self.ended||!self.connected)return;
            double now=NSProcessInfo.processInfo.systemUptime;
            if(input){
                received=YES;
                for(unsigned i=0;i<packet.bytes/2;i+=4)if(abs(packet.samples[i])>24){heard=now;break;}
            }else{
                if(!received&&now-start>10){self.audioProblem=@"Check audio access";return;}
                packet.bytes=0;
            }
            uint32_t len=packet.bytes;packet.bytes=htonl(len);
            if(!sendBytes(fd,&packet,len+4))return;
            if(++count%12==0){
                if(tbRead(fd,&ack,1)!=1||ack!='A')return;
                self.audioLive=received;self.audioPlaying=heard>0&&now-heard<.7;
            }
        }}
    }@finally{
        [audio close];self.playerReady=NO;self.audioLive=self.audioPlaying=NO;self.audioBusy=NO;
    }
}
-(BOOL)request:(int)fd{
    char buf[8193]={0};size_t used=0;
    double deadline=NSProcessInfo.processInfo.systemUptime+3;
    while(!strstr(buf,"\r\n\r\n")){
        if(self.ended||NSProcessInfo.processInfo.systemUptime>deadline)return NO;
        ssize_t n=tbRead(fd,buf+used,8192-used);if(n<=0)return NO;used+=n;
    }
    NSString *line=[[NSString stringWithUTF8String:buf] componentsSeparatedByString:@"\r\n"].firstObject;
    NSArray *parts=[line componentsSeparatedByString:@" "];
    if(parts.count!=3||![parts[0] isEqual:@"GET"])return NO;
    NSString *path=parts[1];
    NSString *ok=@"HTTP/1.1 200 OK\r\nConnection: close\r\nCache-Control: no-store\r\nReferrer-Policy: no-referrer\r\nX-Content-Type-Options: nosniff\r\nX-Frame-Options: DENY\r\n";
    BOOL onWifi=tbChannel!=NULL;
    if(!onWifi&&[path hasPrefix:@"/reach/"]){
        NSString *proof=[self.candidate probe:[path substringFromIndex:7] wifi:NO now:NSProcessInfo.processInfo.systemUptime];
        if(proof)sendString(fd,[ok stringByAppendingFormat:@"Content-Length: 37\r\n\r\n%@\n",proof]);
        return NO;
    }
    if(onWifi!=self.wireless&&!self.candidate.probed)return NO;
    if([path isEqual:[@"/tools/" stringByAppendingString:self.key]]){
        if(onWifi!=self.wireless||self.ended||!self.drawn||!sendString(fd,[ok stringByAppendingString:@"Content-Type: text/plain\r\n\r\n"]))return NO;
        NSString *action=tbLine(fd,21856);
        if(action)sendString(fd,[[self tool:action] stringByAppendingString:@"\n"]);
        return NO;
    }
    if([path isEqual:[@"/controls/" stringByAppendingString:self.key]]){
        if(!sendString(fd,[ok stringByAppendingString:@"Content-Type: text/plain\r\nX-Route: 39\r\nX-Tools: 11\r\n\r\n"]))return NO;
        while(!self.ended){@autoreleasepool{
            NSString *state=tbLine(fd,96);
            if(!state)break;
            BOOL tools=[state hasPrefix:@"V110 "];
            if(tools){self.viewerBuild=@"1.1.0";state=[state substringFromIndex:5];}
            BOOL wired=!onWifi&&!self.wireless;
            BOOL modern=wired&&([state hasPrefix:@"READY39 "]||[state hasPrefix:@"NOWIFI39 "]);
            if(modern){
                NSString *identity=[state componentsSeparatedByString:@" "].lastObject;
                if(![identity isEqual:@"-"]&&identity.length!=16)break;
                BOOL absent=[state hasPrefix:@"NOWIFI39 "];
                BOOL changed=absent!=self.wifiAbsent||![identity isEqual:self.usbIdentity];
                self.wifiAbsent=absent;self.usbIdentity=identity;
                if(changed)self.networkChanged=YES;
                state=@"READY38";
            }else if(wired&&[self.enrollment reply:state now:NSProcessInfo.processInfo.systemUptime])state=@"READY38";
            TBHandoff *pending=self.candidate;
            if(pending&&onWifi==self.wireless&&[state isEqual:[@"FAILED " stringByAppendingString:pending.ticket]]){
                pending.rejected=YES;state=@"READY38";
            }
            BOOL request=[state isEqual:@"SWITCH38"];
            BOOL current=[state isEqual:@"READY38"]||request;
            BOOL ready=current||[state isEqual:@"READY"];
            if(!ready&&![state isEqual:@"PAUSED"])break;
            double now=NSProcessInfo.processInfo.systemUptime;
            self.controlsSeen=ready?now:0;
            if(current)self.routeSeen=now;
            if(request&&!self.candidate&&onWifi==self.wireless)self.tabletSwitch=YES;
            NSString *line=current?[self.candidate offerFromWifi:onWifi now:now]:nil;
            if(!line&&modern&&self.joinUntil>now){self.joinUntil=0;line=@"JOIN39";}
            if(!line&&modern)line=[self.enrollment take:now];
            if(!line&&ready&&[self takeMicRequest:now])line=@"ASK";
            if(!line&&current&&onWifi==self.wireless&&[self pictureOnWifi:onWifi])
                line=tools&&onWifi&&self.cableReady?@"LIVE USB":@"LIVE";
            if(!sendString(fd,[(line?:@"OK") stringByAppendingString:@"\n"]))break;
        }}
        return NO;
    }
    if([path isEqual:[@"/mic/" stringByAppendingString:self.key]]){
        [self microphone:fd header:ok];return NO;
    }
    if([path isEqual:[@"/sound/" stringByAppendingString:self.key]]){
        [self audio:fd header:ok];return NO;
    }
    if([path isEqual:[@"/input/" stringByAppendingString:self.key]]){
        if(!self.touch||self.ended||!self.displayID||!AXIsProcessTrusted()){
            sendString(fd,@"HTTP/1.1 403 Forbidden\r\nConnection: close\r\n\r\n");return NO;
        }
        NSInteger token;
        @synchronized(self){token=self.inputID+1;self.inputID=token;}
        if(sendString(fd,[ok stringByAppendingFormat:@"X-Panel: %d %d\r\n\r\n",self.decodedWidth,self.decodedHeight])){
            tbInput(fd,self.displayID,^BOOL{return !self.ended&&self.touch&&self.inputID==token&&CGDisplayIsActive(self.displayID);},^(NSString *k){self.swipeNext=[k isEqual:@"next"];self.swipeTime=NSProcessInfo.processInfo.systemUptime;});
        }
        return NO;
    }
    if([path isEqual:@"/"]){
        NSData *html=[NSData dataWithContentsOfFile:[NSBundle.mainBundle pathForResource:@"viewer" ofType:@"html"]];
        sendString(fd,[ok stringByAppendingString:@"Content-Type: text/html; charset=utf-8\r\nContent-Security-Policy: default-src 'none'; img-src data:; connect-src 'self'; script-src 'unsafe-inline'; style-src 'unsafe-inline'; frame-ancestors 'none'\r\n\r\n"]);
        sendBytes(fd,html.bytes,html.length);return NO;
    }
    NSArray *ack=[path componentsSeparatedByString:@"/"];
    if((ack.count>=20&&ack.count<=22)&&[ack[1] isEqual:@"drawn"]&&[ack[2] isEqual:self.key]){
        @synchronized(self){
        if([ack[12] integerValue]!=self.generation||self.videoWifi!=onWifi){
            sendString(fd,@"HTTP/1.1 204 No Content\r\nConnection: close\r\n\r\n");return NO;
        }
        self.decodedWidth=[ack[3] intValue];self.decodedHeight=[ack[4] intValue];
        self.viewWidth=[ack[5] intValue];self.viewHeight=[ack[6] intValue];
        self.fullscreen=[ack[7] boolValue];
        self.snapped=[ack[8] boolValue];
        self.fullApp=[ack[13] boolValue];
        self.videoCount=[ack[14] intValue];
        self.decodedFPS=MAX(0,MIN(120,[ack[15] intValue]));
        self.peakFPS=MAX(self.peakFPS,self.decodedFPS);
        self.settled=[ack[16] boolValue];
        self.videoPath=[ack[17] intValue];
        self.paintCount=[ack[18] intValue];self.tickCount=[ack[19] intValue];
        self.exactFrames=ack.count==22?MAX(0,[ack[21] intValue]):0;
        self.mapCount=ack.count>=21?MAX(0,[ack[20] intValue]):0;
        self.lastAck=NSProcessInfo.processInfo.systemUptime;
        if(self.videoPath==1&&self.videoCount)self.videoVerified=YES;
        unsigned seq=[ack[9] intValue];self.pointerReady=[ack[10] boolValue];self.pointerMoves=[ack[11] intValue];
        if(seq>self.confirmed)self.confirmed=seq;
        if(seq>0&&self.decodedWidth>0&&self.decodedHeight>0)self.visibleGeneration=self.generation;
        self.drawn=YES;
        }
        if(self.adaptive)[self wakeSender];
        return sendString(fd,@"HTTP/1.1 204 No Content\r\nCache-Control: no-store\r\nConnection: keep-alive\r\n\r\n");
    }
    if([path isEqual:[@"/pointer/" stringByAppendingString:self.key]]&&self.displayID&&!self.ended){
        if(sendString(fd,[ok stringByAppendingString:@"Content-Type: application/octet-stream\r\n\r\n"]))[self pointer:fd];
        return NO;
    }
    BOOL useNative=self.preferNative&&[path isEqual:[@"/native/" stringByAppendingString:self.key]];
    BOOL wantsVideo=useNative||[path isEqual:[@"/video/" stringByAppendingString:self.key]];
    if((!wantsVideo&&![path isEqual:[@"/display/" stringByAppendingString:self.key]])||self.ended){
        sendString(fd,@"HTTP/1.1 404 Not Found\r\nConnection: close\r\nContent-Length: 0\r\n\r\n");return NO;
    }
    NSInteger current;
    @synchronized(self){
        if(onWifi!=self.wireless&&!self.candidate.probed)return NO;
        self.videoWifi=onWifi;self.nativeActive=useNative;self.confirmed=0;current=self.generation+1;self.generation=current;self.connected=YES;self.drawn=NO;}
    NSString *info=[NSString stringWithFormat:@"Content-Type: application/octet-stream\r\nX-Session: %ld\r\nX-Pointer: %d\r\nX-FPS: %d\r\n\r\n",(long)current,self.sharp,self.fps];
    if(!sendString(fd,[ok stringByAppendingString:info])){
        @synchronized(self){if(self.generation==current)self.connected=NO;}return NO;
    }
    if(self.adaptive){
        BOOL maps=useNative&&strstr(buf,"\r\nX-TabBridge-Cells: 1\r\n")!=NULL;
        [self motion:fd generation:current preferAVC:wantsVideo verifiedCells:maps bands:maps&&strstr(buf,"\r\nX-TabBridge-Bands: 1\r\n")!=NULL];
        @synchronized(self){if(self.generation==current)self.connected=NO;}
        return NO;
    }
    NSData *last=nil;double sent=0;Raster *previous=nil;unsigned seq=0;double progress=0;unsigned observed=0;
    while(!self.ended&&self.generation==current){@autoreleasepool{
        double now=NSProcessInfo.processInfo.systemUptime;
        NSData *frame=self.latest;
        Raster *next=self.raster;
        if(observed!=self.confirmed){observed=self.confirmed;progress=now;}
        if(seq>observed&&now-progress>10)break;
        if(next&&previous!=next&&seq<observed+2){
            NSData *packet=difference(next,previous,seq+1);
            previous=next;
            if(packet){
                if(!sendFrame(fd,packet))break;
                if(seq==observed)progress=now;
                seq++;sent=now;
            }else continue;
        }else if(frame&&frame!=last){
            if(!sendFrame(fd,frame))break;last=frame;sent=now;
        }else if(now-sent>=.8){
            if(!sendFrame(fd,nil))break;sent=now;
        }else{usleep(4000);continue;}
        self.lastSeen=now;
    }}
    @synchronized(self){if(self.generation==current)self.connected=NO;}
    return NO;
}
// Keep only the newest unencoded capture, never discard a compressed inter-frame.
// Desktop settles to a full lossless copy. Subsequent small changes stay in RGB.
-(void)motion:(int)fd generation:(NSInteger)current preferAVC:(BOOL)avc {
    [self motion:fd generation:current preferAVC:avc verifiedCells:NO bands:NO];
}
-(void)motion:(int)fd generation:(NSInteger)current preferAVC:(BOOL)avc verifiedCells:(BOOL)maps bands:(BOOL)bands {
    // Retain one immutable capture in addition to the latest capture. Motion
    // never advances the lossless reference, even when frames are skipped.
    id reference=nil;
    __block MonitorEncoder *encoder=nil;__block TBMotionScaler *scaler=nil;
    unsigned seq=0,observed=0;
    TBPressure pressure={0};double sentAt[32]={0},window=NSProcessInfo.processInfo.systemUptime;
    double writes=0,acks=0,bytes=0;int frames=0,ackCount=0;
    unsigned paints=self.paintCount,processed=self.captures;
    self.tier=0;self.displayRate=0;self.ackMS=0;self.mbps=0;
    double lastSent=0,changed=0,lastProgress=0;
    id last=nil;Raster *exact=nil;CIContext *jpeg=nil;
    __block BOOL tried=!avc;
    __block int vw=0,vh=0;
    unsigned inFlight=0;
    TBOpening opening={0};
    TBMotionRun run={0};
    TBPendingRepair *repair=nil;
    unsigned burstSeq=0;
    double burstTime=0;
    double submitted=0;
    NSMutableArray<NSData *> *ready=[NSMutableArray arrayWithCapacity:3];
    BOOL pipelined=self.fps>60||self.crisp;
    TBChanges dirty={0};TBWindow source={0};
    double substantial=0,candidate=0,dragStamp=0,lastDragVideo=0;
    unsigned firstDragSeq=0;
    BOOL measuringTest=NO,warming=NO;
    double warmedHold=-1,warmedAt=0,videoAt=0,primedAt=0;
    BOOL preparedViewer=NO;
    unsigned warms=0;
    BOOL haveBase=NO,forceSync=NO;
    double repairAfter=0;
    BOOL firstExactDrag=NO,exactBurst=NO;
    __weak Relay *weak=self;
    void (^prepare)(int,int)=^(int w,int h){
        vw=self.videoWidth?MIN(w,self.videoWidth):w;
        vh=(vw==w)?h:2*(int)llround((double)vw*h/w/2);
        // Keep the same video-range conversion at panel and cropped sizes.
        if(vw<w||(self.nativeActive&&self.crisp&&!(w&1)&&!(h&1)))scaler=[[TBMotionScaler alloc]initWithWidth:vw height:vh];
        if(!scaler){vw=w;vh=h;}
        OSType fmt=scaler?kCVPixelFormatType_420YpCbCr8BiPlanarVideoRange:kCVPixelFormatType_32BGRA;
        tried=YES;encoder=[[MonitorEncoder alloc]initWithWidth:vw height:vh fps:self.fps pixelFormat:fmt];
        self.usingHardware=encoder.hardware;
    };
    while(!self.ended&&self.generation==current){@autoreleasepool{
        double now=NSProcessInfo.processInfo.systemUptime;
        id currentPixel=self.pixel;
        if(observed!=self.confirmed){
            observed=self.confirmed;lastProgress=now;
            double stamp=sentAt[observed%32];
            if(stamp&&self.lastAck>=stamp){acks+=(self.lastAck-stamp)*1000;ackCount++;}
        }
        if(now-window>=1){
            double elapsed=now-window;
            unsigned drawn=self.paintCount;
            self.displayRate=drawn>=paints?(int)lround((drawn-paints)/elapsed):0;
            paints=drawn;self.mbps=bytes*8./elapsed/1e6;self.ackMS=ackCount?acks/ackCount:0;
            int tier=tbAdjust(&pressure,self.autoQuality,frames?writes/frames:0,self.ackMS,frames);
            if(tier!=self.tier){[encoder budget:tier];self.tier=tier;}
            bytes=writes=acks=0;frames=ackCount=0;window=now;
        }
        if(seq>observed&&now-lastProgress>6)break;
        NSData *packet=nil;
        // Drag onset to first canvas acknowledgement, never logged to disk.
        if(firstDragSeq&&observed>=firstDragSeq){
            double ms=1000*(self.lastAck-dragStamp);
            if((firstExactDrag||!self.settled)&&ms>0&&ms<1000){
                if(measuringTest)self.testDragMS=ms;else self.dragMS=ms;
            }
            firstDragSeq=0;
        }
        if(burstSeq&&observed>=burstSeq){
            double interval=self.lastAck-burstTime;
            if((exactBurst||!self.settled)&&interval>0&&interval<1){
                self.animationAck=interval*1000;self.animationAcks++;
            }
            burstSeq=0;
        }
        if(repair.done&&repair.stale)repair=nil;
        if(repair&&!repair.done&&currentPixel==last){[self waitForWork];continue;}
        double trial=self.testDragStart;
        BOOL testingDrag=trial>0&&now>=trial&&now<trial+.50;
        BOOL dragging=self.crisp&&(testingDrag||now<self.dragUntil);
        BOOL protected=self.crisp&&!dragging&&(now<self.clickUntil||now<self.selectionTestUntil);
        unsigned press=self.clickSerial;
        if(press!=opening.press)opening=(TBOpening){.press=press};
        BOOL repeat=self.crisp&&!dragging&&now<self.repeatUntil;
        BOOL animating=opening.last!=0||run.last>0||repeat;
        // A mouse press is not a reason to flush the hardware queue. Classify
        // each new capture by its actual cost, including during a drag.
        BOOL direct=NO;
        if(!bands&&protected&&!animating&&!warming&&inFlight){
            // Drop only unsent frames, not their accumulated changed tiles.
            // The next video must start from an independent, decodable picture.
            [encoder drain];[ready removeAllObjects];inFlight=0;forceSync=YES;
        }
        // Release only ordered encoder outputs. The sender owns the socket,
        // so a slow write never blocks a capture or a VideoToolbox callback.
        if(inFlight){
            if(now-submitted>.040)[encoder drain];
            @synchronized(ready){
                packet=ready.firstObject;
                if(packet)[ready removeObjectAtIndex:0];
            }
            if(packet){
                inFlight--;
                warming=NO;
                if(!packet.length){
                    // Do not send inter frames after a missing reference.
                    [encoder drain];[ready removeAllObjects];inFlight=0;
                    self.lastFrameStatus=encoder.lastStatus;
                    encoder=nil;self.usingHardware=NO;last=nil;
                    continue;
                }
            }
        }
        // Allow the next small patch while its predecessor is being drawn.
        // A confirmed opening uses the normal hardware pipeline immediately.
        unsigned depth=bands?(dragging?3:4):dragging?4:protected&&!animating?2:(pipelined?6:5);
        if(self.tier)depth=MIN(depth,self.tier==2?2:3);
        BOOL paced=self.tier&&!protected&&!dragging&&!inFlight&&currentPixel!=last&&
            now-lastSent<1./MIN(self.fps,self.tier==2?30:60);
        if(!paced&&!packet&&currentPixel&&(!inFlight||encoder)&&inFlight<3&&seq+inFlight<observed+depth){
            if(currentPixel!=last){
                unsigned latest=self.captures;
                if(latest>processed+1)self.skipped+=latest-processed-1;
                processed=latest;
            }
            CVPixelBufferRef image=(__bridge CVPixelBufferRef)currentPixel;
            int w=(int)CVPixelBufferGetWidth(image),h=(int)CVPixelBufferGetHeight(image);
            BOOL openingPending=opening.first||opening.last;
            BOOL pendingDrag=lastDragVideo>0;
            BOOL mustRestore=self.crisp&&dirty.count&&!inFlight&&
                (run.last>0?now-run.last>=(repeat?.145:.082):(dragging&&(candidate||opening.first))?YES:pendingDrag?(!dragging&&now-lastDragVideo>.018):openingPending?(tbOpeningDue(&opening,now)||(self.fps>=90&&opening.first&&now-opening.first>=.012)):
                 (protected||(candidate?now-candidate>=.019:now-substantial>.070)));
            if(bands&&haveBase&&encoder)
                mustRestore=dirty.count&&!inFlight&&now>=repairAfter;
            // On a stationary hold, prime the decoder with the already
            // acknowledged desktop. Never queue a warm-up ahead of changes.
            double testHold=self.testHoldStart;
            BOOL simulated=testHold>0&&now>=testHold&&now-testHold<.17&&trial<testHold;
            double hold=simulated?testHold:self.holdStart;
            if(hold!=warmedHold){warmedHold=hold;warms=0;}
            BOOL heldPrime=(simulated||self.heldOnTab)&&!repeat&&hold>0&&now-hold>=.012&&
                now-hold<.70&&warms<2&&(!warms||now-warmedAt>.115);
            // One invisible frame when the first desktop has been acknowledged.
            // Refresh after a pause only as the pointer returns. No idle stream.
            double approach=self.approach;
            BOOL entering=approach>primedAt&&now-approach<.18&&now-videoAt>.46;
            BOOL idlePrime=self.fullApp&&(!preparedViewer||entering);
            BOOL prime=self.crisp&&encoder&&pipelined&&haveBase&&!dirty.count&&
                !inFlight&&seq==observed&&currentPixel==last&&!dragging&&
                (idlePrime||heldPrime)&&now-warmedAt>.075;
            if(prime||currentPixel!=last||mustRestore){
                BOOL rapid=NO,firstRapid=NO;
                if(self.crisp&&!prime){
                    TBChanges fresh={0};BOOL unknown=NO;
                    if(currentPixel!=last){
                        @synchronized(self){
                            currentPixel=self.pixel;
                            fresh=_redrawn;_redrawn=(TBChanges){0};
                            unknown=_unknownRedraw;_unknownRedraw=NO;
                        }
                        if(!currentPixel)break;
                        image=(__bridge CVPixelBufferRef)currentPixel;
                        // The event can precede the cursor poll. Sample again
                        // on the first redraw, including small pop-ups.
                        if(self.heldOnTab&&!dragging){
                            CGEventRef e=CGEventCreate(NULL);
                            if(e){
                                CGPoint p=CGEventGetLocation(e);CFRelease(e);
                                [self sampleClick:p inside:CGRectContainsPoint(CGDisplayBounds(self.displayID),p)];
                            }
                        }
                        dragging=dragging||now<self.dragUntil;
                        if(!last||dragging||protected||openingPending||repeat||(run.last&&dirty.count<=184)||(!run.last&&fresh.count>=5)||((!dirty.count||candidate>0)&&(unknown||fresh.count>184))){
                            fresh=tbChangedPixels(image,(__bridge CVPixelBufferRef)last);
                        }else if(unknown||!fresh.count){
                            fresh=tbChangedPixels(image,NULL);
                        }
                    }
                    last=currentPixel;
                    if(fresh.count&&repair)repair.stale=YES;
                    BOOL moving=dirty.count&&!candidate;
                    tbMerge(&dirty,&fresh);
                    if(!dirty.count)continue;
                    if(fresh.count>=72&&!dragging&&!protected&&!openingPending){
                        // Close the race between the first changed capture and
                        // the next 4 ms cursor poll, including trackpad taps.
                        if(!moving){
                            CGEventRef e=CGEventCreate(NULL);
                            if(e){
                                CGPoint p=CGEventGetLocation(e);CFRelease(e);
                                [self sampleClick:p inside:CGRectContainsPoint(CGDisplayBounds(self.displayID),p)];
                            }
                        }
                        if(fresh.count>184)substantial=now;
                    }
                    dragging=dragging||now<self.dragUntil;
                    protected=!dragging&&(protected||now<self.clickUntil||now<self.selectionTestUntil);
                    BOOL startPending=dragging&&(opening.first||candidate);
                    if(!fresh.count&&!mustRestore&&!startPending)continue;
                    if(!openingPending)opening.press=self.clickSerial;
                    BOOL restore=mustRestore&&!fresh.count;
                    TBUpdate action;
                    BOOL priorRun=run.last>0&&now-run.last<.082;
                    BOOL rapidChange=haveBase&&!dragging&&!pendingDrag&&fresh.count&&
                        tbRunUpdate(&run,&fresh,w,h,now,protected,repeat||repair!=nil);
                    // Keep short click/selection changes in the same RGB space
                    // as the still desktop, even during repeated menu changes.
                    if(bands&&haveBase&&encoder){
                        // RGB for cheap changes only. Once an animation has
                        // started, keep its whole damage union until the last
                        // exact image so no dropped frame can strand a tile.
                        if(!moving&&!inFlight&&fresh.count&&!repair)
                            packet=tbInteractiveBands(image,&dirty,seq+1,self.fps,self.videoWifi);
                        direct=packet.length>0;
                        if(direct||restore){
                            action=TBExact;
                        }else{
                            action=TBVideo;
                            rapid=!dragging;
                            firstRapid=rapid&&(!moving||now-videoAt>.080);
                            if(firstRapid&&protected)self.openingBursts++;
                            if(dragging)lastDragVideo=now;
                            else lastDragVideo=0;
                            if(firstRapid)run.begin=now;
                            if(dragging)run=(TBMotionRun){0};
                            opening=(TBOpening){.press=self.clickSerial};
                            candidate=0;
                            repairAfter=now+(dragging?.027:protected?.034:.055);
                        }
                    }else if(self.nativeActive&&haveBase&&protected&&!dragging&&!rapidChange&&dirty.count<=48){
                        action=TBExact;
                    }else if(rapidChange){
                        rapid=YES;firstRapid=!priorRun;
                        if(firstRapid){
                            if(protected)self.openingBursts++;
                            if(tbSceneChange(&fresh,w,h))self.sceneStarts++;
                        }
                        opening=(TBOpening){.press=self.clickSerial};
                        candidate=0;substantial=now;
                        action=TBVideo;
                    }else if(dragging&&haveBase&&(fresh.count||startPending)){
                        run=(TBMotionRun){0};
                        // Do not wait for a second redraw, even for a tiny
                        // pop-up. Keep the union of damage for final repair.
                        opening=(TBOpening){.press=self.clickSerial};
                        candidate=0;substantial=now;lastDragVideo=now;
                        action=TBVideo;
                    }else if(run.last>0){
                        action=TBExact;
                    }else if(pendingDrag&&(maps||restore||protected||fresh.count<=184)){
                        action=TBExact;
                    }else if(protected||openingPending){
                        candidate=0;
                        // Repair the union from a preceding scroll before
                        // classifying a new click. Never expose stale video.
                        if((moving&&!openingPending)||restore)action=TBExact;
                        else action=tbOpeningUpdate(&opening,haveBase,fresh.count,fresh.rows,now);
                        if(action==TBVideo&&!animating)self.openingBursts++;
                    }else{
                        lastDragVideo=0;
                        action=tbChooseUpdate(haveBase,restore||now-substantial>.070,
                                              dirty.count,fresh.count,moving,now,&candidate);
                    }
                    if(action==TBHold)continue;
                    if(action==TBExact){
                        if(inFlight){[encoder drain];last=nil;continue;}
                        lastDragVideo=0;
                        if(direct){
                            if(repair)repair.stale=YES;
                            // The complete bounded packet was prepared above.
                            if(packet.length&&dragging){
                                self.dragFrames++;
                                double stamp=testingDrag?trial:self.dragStart;
                                if(stamp>0&&stamp!=dragStamp){
                                    dragStamp=stamp;firstDragSeq=seq+1;measuringTest=testingDrag;firstExactDrag=YES;
                                }
                            }
                            if(packet.length&&rapidChange&&!priorRun){
                                burstSeq=seq+1;burstTime=now;exactBurst=YES;
                            }
                        }else if(haveBase&&(bands||dirty.count>=48)&&restore){
                            if(!repair){
                                TBPendingRepair *job=[TBPendingRepair new];repair=job;
                                TBChanges region=dirty;id still=currentPixel;unsigned next=seq+1;
                                dispatch_async(dispatch_get_global_queue(QOS_CLASS_USER_INITIATED,0),^{
                                    @autoreleasepool{
                                        job.data=tbLossless((__bridge CVPixelBufferRef)still,&region,next);
                                        job.done=YES;[weak wakeSender];
                                    }
                                });
                                continue;
                            }
                            if(!repair.done||repair.stale){[self waitForWork];continue;}
                            // Capture may have advanced while the still image
                            // compressed. Process it before sending stale work.
                            if(bands&&self.pixel!=currentPixel)continue;
                            packet=repair.data;repair=nil;
                        }else{
                            if(repair)repair.stale=YES;
                            packet=tbLossless(image,&dirty,seq+1);
                        }
                        if(!packet.length){candidate=now;continue;}
                        if(run.last&&!direct)run=(TBMotionRun){0};
                        opening=(TBOpening){.press=self.clickSerial};
                        if(haveBase&&protected){
                            self.guardedPatches++;
                            if(dirty.count>184)self.guardedLarge++;
                            if(now<self.clickUntil)self.actualPatches++;
                        }
                        if(haveBase&&(protected||dirty.count<=184))self.clicksRGB++;
                        else self.losslessRestores++;
                        if(maps)reference=currentPixel;
                        haveBase=YES;dirty=(TBChanges){0};source=(TBWindow){0};
                    }
                }
                last=currentPixel;changed=now;
                if(exact){
                    Raster *updated=copyRaster(image);
                    if(updated){
                        NSData *delta=differenceLimited(updated,exact,seq+1,44);
                        if(!delta)continue;
                        if(delta.length){packet=delta;exact=updated;}
                    }
                }
                if(!packet){
                    exact=nil;
                    if(!tried)prepare(w,h);
                    BOOL key=NO;
                    id output=currentPixel;
                    if(prime){
                        warmedAt=now;primedAt=now;preparedViewer=YES;
                        if(heldPrime)warms++;
                    }
                    if(encoder&&scaler){
                        if(prime){
                            CGPoint c=heldPrime?(simulated?CGPointMake(.32,.50):self.holdFraction):
                                (entering?self.approachFraction:CGPointMake(.5,.42));
                            int x=MAX(0,MIN(w-vw,(int)(c.x*w)-vw/2));
                            int y=MAX(0,MIN(h-vh,(int)(c.y*h)-vh/3));
                            source=(TBWindow){x&~1,y&~1,YES};

                        }else source=self.crisp?tbWindow(&dirty,w,h,vw,vh,source):(TBWindow){0};
                        output=source.native?[scaler crop:image x:source.x y:source.y width:vw height:vh]:nil;
                        if(!output){source=(TBWindow){0};output=[scaler scale:image];}
                    }
                    if(pipelined&&encoder){
                        unsigned order=seq+inFlight+1;
                        NSData *mask=self.crisp&&haveBase&&!prime?tbMask(&dirty,source,w,h):nil;
                        if(mask){self.maskedCount++;if(source.native)self.windowCount++;}
                        // The first few images go directly to the canvas. Once
                        // moving, resume paced delivery for steady scrolling.
                        BOOL immediate=mask&&(dragging||(rapid&&(repeat||now-run.begin<.090)));
                        NSData *cells=nil;
                        if(maps&&mask&&reference&&(dragging||dirty.count<=512))
                            cells=tbVerifiedCells(image,(__bridge CVPixelBufferRef)reference,&dirty);
                        BOOL accepted=output&&[encoder submit:(__bridge CVPixelBufferRef)output forceKeyframe:forceSync completion:^(NSData *bytes,BOOL isKey){
                            NSMutableData *m=[NSMutableData dataWithCapacity:bytes.length+20];
                            if(bytes.length){
                                [m appendBytes:(prime?"AWM1":(cells?"AVC2":"AVC1")) length:4];word(m,order);word(m,w);word(m,h);
                                // Carry the coded size separately from the desktop canvas.
                                word(m,(vw<<16)|(mask?0x8000:0)|(immediate?0x4000:0)|(vh<<1)|(isKey?1:0));
                                if(mask)[m appendData:mask];
                                if(cells){word(m,(uint32_t)cells.length);[m appendData:cells];}
                                [m appendData:bytes];
                            }
                            @synchronized(ready){[ready addObject:m];}
                            [weak wakeSender];
                        }];
                        if(accepted){
                            videoAt=now;preparedViewer=YES;
                            if(prime){warming=YES;self.warmCount++;}
                            if(rapid){
                                self.animationFrames++;
                                if(firstRapid){burstSeq=order;burstTime=now;exactBurst=NO;}
                            }
                            if(immediate&&dragging){
                                self.dragFrames++;
                                double stamp=testingDrag?trial:self.dragStart;
                                if(stamp>0&&stamp!=dragStamp){
                                    dragStamp=stamp;firstDragSeq=order;measuringTest=testingDrag;firstExactDrag=NO;
                                }
                            }
                            forceSync=NO;inFlight++;submitted=now;continue;
                        }
                        if(prime){forceSync=YES;continue;}
                        [encoder drain];self.lastFrameStatus=encoder.lastStatus;
                        self.usingHardware=NO;encoder=nil;
                        if(inFlight){last=nil;continue;}
                    }
                    NSData *frame=encoder&&output?[encoder encode:(__bridge CVPixelBufferRef)output forceKeyframe:NO isKeyframe:&key]:nil;
                    BOOL isAVC=frame.length!=0;
                    if(!isAVC){
                        reference=nil;
                        self.lastFrameStatus=encoder.lastStatus;
                        if(self.crisp){for(int y=0;y<h;y+=64)for(int x=0;x<w;x+=64)tbMark(&dirty,x/64,y/64);}
                        encoder=nil;self.usingHardware=NO;
                        if(!jpeg)jpeg=[CIContext contextWithOptions:@{kCIContextCacheIntermediates:@NO}];
                        CGColorSpaceRef rgb=CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
                        frame=[jpeg JPEGRepresentationOfImage:[CIImage imageWithCVPixelBuffer:image] colorSpace:rgb options:@{(__bridge NSString*)kCGImageDestinationLossyCompressionQuality:@.84}];
                        CGColorSpaceRelease(rgb);
                    }
                    if(!frame.length)continue;
                    NSMutableData *m=[NSMutableData dataWithCapacity:frame.length+20];
                    [m appendBytes:isAVC?"AVC1":"JPG1" length:4];word(m,seq+1);word(m,w);word(m,h);word(m,isAVC?((vw<<16)|(vh<<1)|(key?1:0)):0);
                    [m appendData:frame];packet=m;
                }
            }else if(!self.crisp&&!inFlight&&!exact&&now-changed>.32){
                Raster *idle=copyRaster(image);
                if(idle){
                    NSData *reset=difference(idle,nil,seq+1);
                    if(self.pixel==last){packet=reset;exact=idle;}
                }
            }
        }
        if(packet){
            double stamp=NSProcessInfo.processInfo.systemUptime;
            sentAt[(seq+1)%32]=stamp;
            if(self.ended||current!=self.generation||!sendFrame(fd,packet))break;
            writes+=1000*(NSProcessInfo.processInfo.systemUptime-stamp);
            bytes+=packet.length+4;frames++;
            if(seq==observed)lastProgress=now;
            seq++;lastSent=now;
            if(seq==1&&self.crisp&&!tried&&currentPixel){
                CVPixelBufferRef im=(__bridge CVPixelBufferRef)currentPixel;
                prepare((int)CVPixelBufferGetWidth(im),(int)CVPixelBufferGetHeight(im));
            }
        }else if(now-lastSent>.7){
            if(!sendFrame(fd,nil))break;lastSent=now;
        }else{[self waitForWork];continue;}
        self.lastSeen=NSProcessInfo.processInfo.systemUptime;
    }}
    if(inFlight)[encoder drain];
}
-(void)stop{
    self.ended=YES;if(self.cursorTimer){dispatch_source_cancel(self.cursorTimer);self.cursorTimer=nil;}if(self.source){dispatch_source_cancel(self.source);self.source=nil;}self.latest=nil;self.raster=nil;self.pixel=nil;
}
-(void)stream:(SCStream*)stream didStopWithError:(NSError*)error{
    if(!self.ended&&self.failure)self.failure(error.localizedDescription);
}
-(void)stream:(SCStream*)stream didOutputSampleBuffer:(CMSampleBufferRef)sample ofType:(SCStreamOutputType)type{
    @autoreleasepool{
        if(self.ended||type!=SCStreamOutputTypeScreen||!CMSampleBufferIsValid(sample))return;
        NSArray *attachments=(__bridge NSArray*)CMSampleBufferGetSampleAttachmentsArray(sample,NO);
        if([attachments.firstObject[SCStreamFrameInfoStatus] integerValue]!=SCFrameStatusComplete)return;
        CVImageBufferRef image=CMSampleBufferGetImageBuffer(sample);if(!image)return;
        if(self.adaptive){
            self.captures++;
            id scaled=nil;
            NSArray *rects=attachments.firstObject[SCStreamFrameInfoDirtyRects];
            if(self.panelFit){
                size_t sourceW=CVPixelBufferGetWidth(image),sourceH=CVPixelBufferGetHeight(image);
                scaled=[self.panelFit fit:image];if(!scaled)return;
                image=(__bridge CVPixelBufferRef)scaled;
                double sx=(double)CVPixelBufferGetWidth(image)/sourceW,sy=(double)CVPixelBufferGetHeight(image)/sourceH;
                NSMutableArray *adjusted=[NSMutableArray array];
                if([rects isKindOfClass:NSArray.class])for(id item in rects){
                    if(![item isKindOfClass:NSValue.class]||strcmp([item objCType],@encode(CGRect)))continue;
                    CGRect mapped=CGRectApplyAffineTransform([item rectValue],CGAffineTransformMakeScale(sx,sy));
                    // Include the filter footprint across tile boundaries.
                    CGFloat margin=ceil(4*MAX(1,MAX(sx,sy)))+2;
                    [adjusted addObject:[NSValue valueWithRect:CGRectInset(mapped,-margin,-margin)]];
                }
                rects=adjusted;
            }
            if(self.crisp){
                TBChanges update=tbRegions(rects,(int)CVPixelBufferGetWidth(image),(int)CVPixelBufferGetHeight(image));
                @synchronized(self){
                    if(!update.count)_unknownRedraw=YES;
                    else tbMerge(&_redrawn,&update);
                    self.pixel=scaled?:(__bridge id)image;
                }
            }else self.pixel=scaled?:(__bridge id)image;
            [self wakeSender];return;
        }
        if(self.sharp){Raster *raw=copyRaster(image);if(raw)self.raster=raw;return;}
        if(!self.context)self.context=[CIContext contextWithOptions:@{kCIContextCacheIntermediates:@NO}];
        CGColorSpaceRef rgb=CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
        NSData *jpeg=[self.context JPEGRepresentationOfImage:[CIImage imageWithCVPixelBuffer:image] colorSpace:rgb options:@{(__bridge NSString*)kCGImageDestinationLossyCompressionQuality:@(self.quality)}];
        CGColorSpaceRelease(rgb);
        if(jpeg.length)self.latest=jpeg;
    }
}
@end
