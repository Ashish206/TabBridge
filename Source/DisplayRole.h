#pragma once
static BOOL tbMainWanted(BOOL selected,BOOL ac,BOOL closed){
    return selected||(ac&&closed);
}
@interface TBPower:NSObject{
    IOPMAssertionID _idle;
    CGDirectDisplayID _before,_owned;
    double _retry;
    BOOL _lastClosed, _requested;
}
@property(nonatomic) BOOL selected;
@property CGDirectDisplayID original;
-(void)stop;
@end
@implementation TBPower
-(void)setSelected:(BOOL)selected{
    _selected=selected;_requested=YES;_retry=0;
}
-(void)restore{
    CGDirectDisplayID prior=_before?:self.original;
    if(_owned&&CGMainDisplayID()==_owned&&prior&&CGDisplayIsActive(prior))tbMakePrimary(prior);
    _before=_owned=0;_retry=0;
}
-(void)stop{
    if(_idle){IOPMAssertionRelease(_idle);_idle=0;}
    [self restore];_lastClosed=NO;
}
-(void)keep:(CGDirectDisplayID)display{
    if(!display){[self stop];return;}
    BOOL ac=tbAC(),closed=ac&&tbClosed();
    if(ac&&!_idle)IOPMAssertionCreateWithName(kIOPMAssertPreventUserIdleDisplaySleep,kIOPMAssertionLevelOn,
        CFSTR("TabBridge active external display on AC"),&_idle);
    if(!ac&&_idle){IOPMAssertionRelease(_idle);_idle=0;}
    // Follow changes made in System Settings while the lid is open.
    // Preserve the pre-close selection even when macOS changes the main
    // display first and brings the built-in screen back asynchronously.
    if(!closed&&!_lastClosed&&!_requested&&!_owned&&CGDisplayIsActive(self.original))
        _selected=CGMainDisplayID()==display;
    if(!closed&&_selected&&_owned&&!_requested&&CGMainDisplayID()!=display&&
       NSProcessInfo.processInfo.systemUptime>=_retry){
        _selected=NO;_owned=_before=0;
    }
    if(!tbMainWanted(self.selected,ac,closed)){
        if((_lastClosed||_requested)&&!_owned&&CGMainDisplayID()==display)_owned=display;
        _lastClosed=NO;_requested=NO;
        if(_owned&&CGDisplayIsActive(_before?:self.original))[self restore];
        return;
    }
    _lastClosed=closed;_requested=NO;
    double now=NSProcessInfo.processInfo.systemUptime;
    if(CGMainDisplayID()!=display&&now>_retry){
        _retry=now+2;
        if(!_before)_before=CGMainDisplayID();
        _owned=display;tbMakePrimary(display);
    }
}
-(void)dealloc{[self stop];}
@end
