#pragma once
// A tab strip can animate within a few tiles. Observe the actual desktop
// changes, independently of which keyboard shortcut or gesture caused them.
typedef struct {
    double recent,begin,last;
    uint64_t rows[64];
} TBMotionRun;

static BOOL tbSceneChange(const TBChanges *d,int w,int h){
    const int cols=(w+63)/64,rows=(h+63)/64;
    if(d->count*5>=cols*rows*2)return YES;
    if(d->count<MAX(36,cols*rows/14))return NO;
    uint64_t columns=0;int bands=0;
    for(int j=0;j<rows;j++){
        if(d->rows[j]){bands++;columns|=d->rows[j];}
    }
    return bands*2>=rows&&__builtin_popcountll(columns)*3>=cols*2;
}

static BOOL tbRunUpdate(TBMotionRun *m,const TBChanges *d,int w,int h,double now,BOOL guarded,BOOL repeat){
    if(!d->count)return NO;
    BOOL close=m->recent>0&&now-m->recent<.044;
    int common=0;
    if(close)for(int i=0;i<64;i++)common+=__builtin_popcountll(m->rows[i]&d->rows[i]);
    BOOL repeated=d->count>=5&&common>=3;
    // Let a single selection go through the normal native path. Large
    // desktop transitions can be sent on their very first changed capture.
    BOOL active=m->last>0&&now-m->last<(repeat?.145:.082);
    BOOL start=(!guarded&&tbSceneChange(d,w,h))||repeated||(repeat&&d->count>=5);
    if(d->count>=5){
        m->recent=now;
        memcpy(m->rows,d->rows,sizeof(m->rows));
    }
    if(!active&&!start)return NO;
    if(!active)m->begin=now;
    // A blinking caret must not keep the desktop in video indefinitely.
    if(d->count>=3)m->last=now;
    return YES;
}

// Only the sender may commit a repair. Background work has no access to
// the socket or sequence counters and cannot paint over later motion.
@interface TBPendingRepair : NSObject
@property(atomic,strong) NSData *data;
@property(atomic) BOOL done;
@property BOOL stale;
@end
@implementation TBPendingRepair
@end
