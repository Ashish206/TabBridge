#pragma once
#import <Foundation/Foundation.h>
// A slow frame is not evidence of a slow link. Require sustained pressure
// before stepping down, and recover more slowly to prevent oscillation.
typedef struct {int tier,slow,good;} TBPressure;
static int tbAdjust(TBPressure *p, BOOL enabled, double writeMs,double ackMs,int samples){
    if(!enabled){*p=(TBPressure){0};return 0;}
    if(samples<5){p->slow=p->good=0;return p->tier;}
    if(writeMs>14||ackMs>110){
        p->good=0;
        if(++p->slow>=2){p->tier=MIN(2,p->tier+1);p->slow=0;}
    }else if(writeMs<7&&ackMs<72){
        p->slow=0;
        if(++p->good>=5){p->tier=MAX(0,p->tier-1);p->good=0;}
    }else p->slow=p->good=0;
    return p->tier;
}
// TabBridge distributes signed bundles in downloads/ on the default branch.
static NSString *tbPublishedVersion(NSData *data){
    if(!data.length||data.length>65536)return nil;
    NSString *text=[[NSString alloc]initWithData:data encoding:NSUTF8StringEncoding];
    if(!text)return nil;
    NSRegularExpression *re=[NSRegularExpression regularExpressionWithPattern:@"(?m)^[a-f0-9]{64} +TabBridge-([0-9]{1,9}[.][0-9]{1,9}[.][0-9]{1,9})-Mac[.]dmg\\r?$" options:0 error:nil];
    NSString *best=nil;
    for(NSTextCheckingResult *m in [re matchesInString:text options:0 range:NSMakeRange(0,text.length)]){
        NSString *v=[text substringWithRange:[m rangeAtIndex:1]];
        if(!best||[v compare:best options:NSNumericSearch]==NSOrderedDescending)best=v;
    }
    return best;
}
static BOOL tbNewRelease(NSString *tag,NSString *local){
    if(![tag isKindOfClass:NSString.class]||tag.length>31)return NO;
    if([tag hasPrefix:@"v"])tag=[tag substringFromIndex:1];
    if(![[NSPredicate predicateWithFormat:@"SELF MATCHES %@",@"[0-9]{1,9}[.][0-9]{1,9}[.][0-9]{1,9}"] evaluateWithObject:tag])return NO;
    return [tag compare:local options:NSNumericSearch]==NSOrderedDescending;
}
static BOOL tbCanResume(NSString *prior,NSString *candidate,NSData *owner,NSData *selected,double until,double now){
    return prior.length==36&&[prior isEqual:candidate]&&owner.length==65&&[owner isEqual:selected]&&now<until;
}
