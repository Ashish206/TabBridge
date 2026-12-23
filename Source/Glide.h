#pragma once
// Touch sends the position deltas and release velocity. Run the inertial
// part on the Mac so its cadence is independent of the network.
static void tbWheel(CGPoint point,int x,int y,int phase,int momentum){
    CGEventRef event=CGEventCreateScrollWheelEvent(NULL,kCGScrollEventUnitPixel,2,y,x);
    if(!event)return;
    CGEventSetFlags(event,0);CGEventSetLocation(event,point);
    CGEventSetIntegerValueField(event,kCGScrollWheelEventIsContinuous,1);
    CGEventSetIntegerValueField(event,kCGScrollWheelEventPointDeltaAxis1,y);
    CGEventSetIntegerValueField(event,kCGScrollWheelEventPointDeltaAxis2,x);
    CGEventSetIntegerValueField(event,kCGScrollWheelEventScrollPhase,phase);
    CGEventSetIntegerValueField(event,kCGScrollWheelEventMomentumPhase,momentum);
    CGEventPost(kCGHIDEventTap,event);CFRelease(event);
}
static double tbDecay(double speed){
    return 4.05+2.3*exp(-speed/1100.);
}
@interface TBGlide:NSObject{
    CGPoint _point;
    BOOL _touching,_rolling;
    double _vx,_vy,_rx,_ry,_last,_rate;
    dispatch_source_t _timer;
}
@property(copy) BOOL (^permitted)(void);
@end
@implementation TBGlide
-(void)cancel{
    @synchronized(self){
        if(_timer){dispatch_source_cancel(_timer);_timer=nil;}
        if(_touching)tbWheel(_point,0,0,kCGScrollPhaseCancelled,0);
        if(_rolling)tbWheel(_point,0,0,0,kCGMomentumScrollPhaseEnd);
        _rolling=_touching=NO;
    }
}
-(void)move:(CGPoint)p dx:(int)x dy:(int)y{
    @synchronized(self){
        if(!_touching){
            [self cancel];_point=p;
            tbMouse(kCGEventMouseMoved,p,0);
        }
        tbWheel(_point,x,y,_touching?kCGScrollPhaseChanged:kCGScrollPhaseBegan,0);
        _touching=YES;
    }
}
-(void)finishX:(int)x y:(int)y{
    @synchronized(self){
        if(!_touching)return;
        tbWheel(_point,0,0,kCGScrollPhaseEnded,0);_touching=NO;
        double speed=hypot(x,y);if(speed<125)return;
        double factor=fmin(1.,9300./speed);
        _vx=x*factor;_vy=y*factor;_rx=_ry=0;
        _rate=tbDecay(speed);_last=NSProcessInfo.processInfo.systemUptime;
        _timer=dispatch_source_create(DISPATCH_SOURCE_TYPE_TIMER,0,0,dispatch_get_global_queue(QOS_CLASS_USER_INTERACTIVE,0));
        __weak TBGlide *weak=self;
        __weak dispatch_source_t current=_timer;
        dispatch_source_set_timer(_timer,dispatch_time(DISPATCH_TIME_NOW,8*NSEC_PER_MSEC),NSEC_PER_SEC/120,300*NSEC_PER_USEC);
        dispatch_source_set_event_handler(_timer,^{
            TBGlide *g=weak;if(!g)return;
            @synchronized(g){
                if(!g->_timer||g->_timer!=current)return;
                double now=NSProcessInfo.processInfo.systemUptime;
                double dt=now-g->_last;
                if(!g.permitted()||dt>.12||hypot(g->_vx,g->_vy)<16){[g cancel];return;}
                g->_last=now;
                double decay=exp(-dt*g->_rate),integral=(1-decay)/g->_rate;
                g->_rx+=g->_vx*integral;g->_ry+=g->_vy*integral;
                g->_vx*=decay;g->_vy*=decay;
                int dx=(int)lround(g->_rx),dy=(int)lround(g->_ry);
                g->_rx-=dx;g->_ry-=dy;
                if(!dx&&!dy)return;
                tbWheel(g->_point,dx,dy,0,g->_rolling?kCGMomentumScrollPhaseContinue:kCGMomentumScrollPhaseBegin);
                g->_rolling=YES;
            }
        });
        dispatch_resume(_timer);
    }
}
@end
