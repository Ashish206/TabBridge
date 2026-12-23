#pragma once
#import <CoreGraphics/CoreGraphics.h>

// Sample mouse state using the existing cursor path. The counters catch
// trackpad taps that begin and end between two samples. Ignore the keyboard.
typedef struct {
    BOOL initialized,held,dragged,local;
    uint32_t presses,scrolls;
    CGPoint origin,previous;
    double dragStart,dragUntil;
    double until;
} TBClickState;
typedef struct {BOOL onDisplay,down;uint32_t presses,scrolls;CGPoint pt;} TBPointerSample;

static void tbClickUpdate(TBClickState *s,TBPointerSample p,double now){
    BOOL press=(s->initialized&&p.presses!=s->presses)||(!s->held&&p.down);
    BOOL scroll=s->initialized&&p.scrolls!=s->scrolls;
    if(press){
        s->dragStart=s->dragUntil=0;s->origin=p.pt;s->local=p.onDisplay;s->dragged=NO;
        if(p.onDisplay)s->until=now+.70;
    }
    if(!press&&(p.down||s->held)&&s->local){
        double dx=p.pt.x-s->origin.x,dy=p.pt.y-s->origin.y;
        // The first point of held movement is enough. No extra travel
        // threshold on top of macOS window dragging. Keep a short tail for
        // the final capture arriving just after the button is released.
        if(!p.onDisplay){s->dragged=YES;s->until=0;s->dragUntil=0;}
        else if((s->dragged||dx*dx+dy*dy>=1)&&
                (p.pt.x!=s->previous.x||p.pt.y!=s->previous.y)){
            if(now>=s->dragUntil)s->dragStart=now;
            s->dragged=YES;s->until=0;s->dragUntil=now+.060;
        }
        if(!p.down&&s->dragged&&s->dragUntil>now)s->dragUntil=MIN(s->dragUntil,now+.018);
    }
    if(!press&&scroll&&p.onDisplay){s->until=0;s->dragged=YES;s->dragUntil=0;}
    if(s->local&&!s->dragged){
        if(p.down)s->until=now+.70;
        if(!p.down&&s->held)s->until=now+.70;
    }
    if(!p.down)s->local=NO;
    s->previous=p.pt;s->initialized=YES;s->held=p.down;s->presses=p.presses;s->scrolls=p.scrolls;
}
static TBPointerSample tbMouseSnapshot(CGPoint pt,BOOL inside){
    CGEventSourceStateID source=kCGEventSourceStateCombinedSessionState;
    BOOL held=CGEventSourceButtonState(source,kCGMouseButtonLeft)||
              CGEventSourceButtonState(source,kCGMouseButtonRight)||
              CGEventSourceButtonState(source,kCGMouseButtonCenter);
    uint32_t presses=CGEventSourceCounterForEventType(source,kCGEventLeftMouseDown)
                    +CGEventSourceCounterForEventType(source,kCGEventRightMouseDown)
                    +CGEventSourceCounterForEventType(source,kCGEventOtherMouseDown);
    return (TBPointerSample){inside,held,presses,CGEventSourceCounterForEventType(source,kCGEventScrollWheel),pt};
}
// A single, broad repaint is not yet a scroll. Keep its tiles pending for
// two 120 Hz intervals unless a second broad repaint confirms motion.
typedef enum { TBHold, TBExact, TBVideo } TBUpdate;
static TBUpdate tbChooseUpdate(BOOL base,BOOL guard,int total,int fresh,BOOL moving,double now,double *candidate){
    if(!base||guard||total<=184){
        *candidate=0;return TBExact;
    }
    if(moving){*candidate=0;return TBVideo;}
    if(*candidate>0){
        BOOL burst=fresh>184&&now-*candidate<.045;
        *candidate=0;
        return burst?TBVideo:TBExact;
    }
    *candidate=now;
    return TBHold;
}

// During a click, distinguish an isolated selection from a growing window.
// Compare actual changed tiles, not the compositor's redraw bounds. A second
// overlapping repaint can enter video on the very next display interval.
typedef struct {
    double first,last;
    uint64_t rows[64];
    unsigned press;
} TBOpening;

static BOOL tbOpeningDue(const TBOpening *o,double now){
    return (o->first&&now-o->first>=.020)||(o->last&&now-o->last>=.034);
}
static TBUpdate tbOpeningUpdate(TBOpening *o,BOOL base,int fresh,const uint64_t *rows,double now){
    if(!base)return TBExact;
    if(o->last){
        if(now-o->last>=.034)return TBExact;
        if(fresh>=24)o->last=now;
        return fresh?TBVideo:TBHold;
    }
    if(o->first){
        if(now-o->first>=.023)return TBExact;
        if(fresh<72)return fresh?TBExact:TBHold;
        unsigned overlap=0;
        for(int i=0;i<64;i++)overlap+=__builtin_popcountll(rows[i]&o->rows[i]);
        if(overlap<24)return TBExact;
        o->first=0;o->last=now;
        return TBVideo;
    }
    if(fresh<72)return TBExact;
    o->first=now;
    memcpy(o->rows,rows,sizeof(o->rows));
    return TBHold;
}
