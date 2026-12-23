#pragma once
// A new route is a candidate until its own video generation is drawn.
// All dates are monotonic. Neither a probe nor an old display ack can commit.
@interface TBHandoff : NSObject
@property(nonatomic,readonly) BOOL toWifi;
@property(nonatomic,readonly,copy) NSString *ticket,*proof,*command;
@property(atomic) BOOL sent,probed,rejected;
@property(atomic) double expires;
-(instancetype)initWifi:(BOOL)wifi address:(NSString *)endpoint now:(double)now;
@end
@implementation TBHandoff
-(instancetype)initWifi:(BOOL)wifi address:(NSString *)endpoint now:(double)now{
    if((self=[super init])){
        _toWifi=wifi;_ticket=NSUUID.UUID.UUIDString;_proof=NSUUID.UUID.UUIDString;
        _expires=now+12;
        _command=[NSString stringWithFormat:@"ROUTE %@ %@ %@ %@",wifi?@"WIFI":@"USB",endpoint,_ticket,_proof];
    }
    return self;
}
-(NSString*)offerFromWifi:(BOOL)source now:(double)now{
    @synchronized(self){
        if(self.sent||self.rejected||self.toWifi==source||now>=self.expires)return nil;
        self.sent=YES;return self.command;
    }
}
-(NSString*)probe:(NSString*)ticket wifi:(BOOL)wifi now:(double)now{
    @synchronized(self){
        if(!self.sent||self.rejected||self.probed||wifi!=self.toWifi||![ticket isEqual:self.ticket]||now>=self.expires)return nil;
        self.probed=YES;self.expires=now+19;
        return self.proof;
    }
}
@end

// Sent only over the existing USB control connection. The signed enrollment
// and the matching USB acknowledgement must both succeed before switching.
@interface TBPairOffer:NSObject
@property(copy) NSString *ticket,*command;
@property double deadline;
@property(atomic) BOOL sent,confirmed,rejected;
@end
@implementation TBPairOffer
-(NSString*)take:(double)now{
    @synchronized(self){
        if(self.sent||self.rejected||now>=self.deadline)return nil;
        self.sent=YES;return self.command;
    }
}
-(BOOL)reply:(NSString*)line now:(double)now{
    @synchronized(self){
        if(!self.sent||self.rejected||self.confirmed||now>=self.deadline)return NO;
        if([line isEqual:[@"PAIRED39 " stringByAppendingString:self.ticket]])self.confirmed=YES;
        else if([line isEqual:[@"CANCEL39 " stringByAppendingString:self.ticket]]||
                [line isEqual:[@"FAILED39 " stringByAppendingString:self.ticket]])self.rejected=YES;
        else return NO;
        return YES;
    }
}
@end
