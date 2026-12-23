#pragma once
// A single explicit invitation. Neither discovery nor a connected socket
// grants desktop access. The user compares the same transcript on both ends.
@interface TBNearby : NSObject
@property(atomic) double expires;
@property(atomic,copy) NSString *code,*model;
@property(atomic,copy) NSData *point;
@property(atomic) int width,height,rate;
@property(atomic) BOOL approved,closed,matched;
@end
@implementation TBNearby
-(BOOL)openAt:(double)now{return !self.closed&&now<self.expires;}
-(BOOL)claim:(NSString*)op challenge:(NSString*)challenge pin:(NSString*)pin key:(NSData*)key now:(double)now{
    NSArray *a=[op componentsSeparatedByString:@" "];
    if(a.count!=7||![a[0] isEqual:@"DIRECT40"]||![a[1] isEqual:pin]||pin.length!=64||
       key.length!=65||![a[2] isEqual:[key base64EncodedStringWithOptions:0]])return NO;
    int w=[a[3] intValue],h=[a[4] intValue],rate=[a[5] intValue];
    if(w<h||w>16384||h<160||w>5*h||rate<24||rate>240)return NO;
    if([a[6] length]>32||![a[6] length]||[a[6] rangeOfCharacterFromSet:
        [NSCharacterSet characterSetWithCharactersInString:@"abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789._-"].invertedSet].location!=NSNotFound)return NO;
    // The TLS challenge already includes the wire newline. Hash exactly the bytes verified by tbVerify.
    if(![challenge hasSuffix:@"\n"])return NO;
    NSData *message=[[challenge stringByAppendingString:op] dataUsingEncoding:NSASCIIStringEncoding];
    unsigned char sha[32];CC_SHA256(message.bytes,(CC_LONG)message.length,sha);
    NSString *hex=tbHex([NSData dataWithBytes:sha length:6]).uppercaseString;
    @synchronized(self){
        if(![self openAt:now]||self.point)return NO;
        self.point=key;self.width=w;self.height=h;self.rate=rate;self.model=a[6];
        self.expires=now+90;
        self.code=[NSString stringWithFormat:@"%@  %@  %@",[hex substringToIndex:4],[hex substringWithRange:NSMakeRange(4,4)],[hex substringFromIndex:8]];
        return YES;
    }
}
-(BOOL)ready:(double)now{return [self openAt:now]&&self.point.length==65&&self.approved&&self.matched;}
@end
