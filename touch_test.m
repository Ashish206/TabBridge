// Offline protocol replay. No window server events or network connections.
#import <Cocoa/Cocoa.h>
#import "Source/SecureIO.h"
#include <assert.h>
static NSMutableArray *actions;
static CGRect sampleBounds(CGDirectDisplayID i){return CGRectMake(-1400,0,1400,876);}
static const char *script[16];static int nextLine;
static NSString *nextInput(int fd,int limit){
    const char *s=script[nextLine++];return s?@(s):nil;
}
static BOOL sendString(int fd,NSString *s){return YES;}
static CGPoint warpPoint;
static CGError fakeWarp(CGPoint p){warpPoint=p;return kCGErrorSuccess;}
static CGEventRef outsideEvent(CGEventSourceRef source){return NULL;}
static void sampleEvent(CGEventTapLocation t,CGEventRef e){
    if(CGEventGetType(e)==kCGEventScrollWheel){
        assert(CGEventGetIntegerValueField(e,kCGScrollWheelEventIsContinuous));
        [actions addObject:@[@(CGEventGetIntegerValueField(e,kCGScrollWheelEventScrollPhase)),@(CGEventGetIntegerValueField(e,kCGScrollWheelEventMomentumPhase))]];return;
    }
    if(CGEventGetType(e)==kCGEventKeyDown||CGEventGetType(e)==kCGEventKeyUp){
        assert(CGEventGetFlags(e)&kCGEventFlagMaskControl);
        [actions addObject:@[@(CGEventGetType(e)),@(CGEventGetIntegerValueField(e,kCGKeyboardEventKeycode))]];return;
    }
    [actions addObject:@[@(CGEventGetType(e)),@(CGEventGetIntegerValueField(e,kCGMouseEventClickState))]];
}
#define CGWarpMouseCursorPosition fakeWarp
#define CGEventCreate outsideEvent
#define CGEventPost sampleEvent
#define CGDisplayBounds sampleBounds
#define tbLine nextInput
#import "Source/Touch.h"
#undef CGEventPost
#undef CGDisplayBounds
#undef tbLine
int main(){@autoreleasepool{
    CGRect b=sampleBounds(42);
    assert(CGPointEqualToPoint(tbPoint(b,.5,.5),CGPointMake(-700,438)));
    assert(CGPointEqualToPoint(tbPoint(b,1,1),CGPointMake(-1,875)));
    assert(CGPointEqualToPoint(tbPoint(b,0,0),CGPointMake(-1400,0)));
    actions=[NSMutableArray array];
    const char *input[]={"M .5 .5","L 9 .4","L nan 0","D 0 .2","M .7 .5","U .8 .5","R .3 .2","D .3 .4",NULL};
    memcpy(script,input,sizeof input);
    tbInput(1,42,^BOOL{return YES;},nil);
    NSMutableArray *types=[NSMutableArray array];for(NSArray *a in actions)[types addObject:a.firstObject];
    NSArray *expected=@[@(kCGEventMouseMoved),@(kCGEventLeftMouseDown),@(kCGEventLeftMouseDragged),@(kCGEventLeftMouseUp),@(kCGEventMouseMoved),@(kCGEventRightMouseDown),@(kCGEventRightMouseUp),@(kCGEventMouseMoved),@(kCGEventLeftMouseDown),@(kCGEventLeftMouseUp)];
    assert([types isEqual:expected]);
    [actions removeAllObjects];nextLine=0;
    const char *swipes[]={"K next","K prev",NULL};
    memcpy(script,swipes,sizeof swipes);tbInput(1,42,^BOOL{return YES;},nil);
    assert(CGPointEqualToPoint(warpPoint,CGPointMake(-700,438)));
    assert(actions.count==6);
    assert([actions[1][1] intValue]==124&&[actions[4][1] intValue]==123);
    [actions removeAllObjects];nextLine=0;
    const char *steps[]={"S .5 .5 0 10","S .5 .5 0 13","E .5 .5 0 0","X",NULL};
    memcpy(script,steps,sizeof steps);tbInput(1,42,^BOOL{return YES;},nil);
    assert(actions.count==4&&[actions[1][0] intValue]==1&&[actions[2][0] intValue]==2&&[actions[3][0] intValue]==4);
    assert(4000/tbDecay(4000)>8*500/tbDecay(500));
    [actions removeAllObjects];
    TBGlide *glide=[TBGlide new];glide.permitted=^BOOL{return YES;};
    [glide move:CGPointZero dx:0 dy:10];[glide finishX:0 y:4200];
    usleep(110000);[glide cancel];NSUInteger before=actions.count;
    assert(before>=5&&[actions[3][1] intValue]==1&&[actions.lastObject[1] intValue]==3);
    usleep(20000);assert(before==actions.count);
    puts("Continuous wheel phases, local 120 Hz glide and interruption passed.");
    puts("Swipes target the tablet display and map to Control-Right / Control-Left.");
    puts("Touch mapping, invalid coordinates, drag, right-click and release on dropped connection passed.");
}}
