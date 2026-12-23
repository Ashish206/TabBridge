#pragma once
#import <Cocoa/Cocoa.h>
#import <CommonCrypto/CommonDigest.h>

// Android's current logical override takes precedence over physical pixels.
// The signed viewer uses landscape, including on portrait-first phones.
static CGSize tbPanel(NSString *response){
    NSRegularExpression *re=[NSRegularExpression regularExpressionWithPattern:@"(?i)(physical|override)\\s+size\\s*:\\s*(\\d{2,5})\\s*[x×]\\s*(\\d{2,5})" options:0 error:nil];
    CGSize result=CGSizeZero;
    for(NSTextCheckingResult *m in [re matchesInString:response options:0 range:NSMakeRange(0,response.length)]){
        int a=[[response substringWithRange:[m rangeAtIndex:2]] intValue];
        int b=[[response substringWithRange:[m rangeAtIndex:3]] intValue];
        if(MIN(a,b)<160||MAX(a,b)>32768||MAX(a,b)>5*MIN(a,b))continue;
        result=CGSizeMake(MAX(a,b),MIN(a,b));
        if([[response substringWithRange:[m rangeAtIndex:1]] caseInsensitiveCompare:@"override"]==NSOrderedSame)break;
    }
    return result;
}
static int tbPeakHz(NSString *response){
    NSRegularExpression *hz=[NSRegularExpression regularExpressionWithPattern:@"(?i)\\b(?:fps|refreshRate|vsyncRate|renderFrameRate|modeRate)\\s*[=: ]\\s*(\\d{2,3}(?:[.]\\d+)?)" options:0 error:nil];
    int best=0,rank=0;
    for(NSString *line in [response componentsSeparatedByString:@"\n"]){
        if([line containsString:@"EXTERNAL"]||[line containsString:@"VIRTUAL"])continue;
        int level=([line containsString:@"FLAG_DEFAULT_DISPLAY"]||[line containsString:@"displayId 0,"]||[line containsString:@"displayId=0,"])?3:
            ([line containsString:@"INTERNAL"]||[line containsString:@"Built-in"])?2:[line containsString:@"DisplayDeviceInfo{"]?1:0;
        if(!level||level<rank)continue;
        int top=0;
        for(NSTextCheckingResult *m in [hz matchesInString:line options:0 range:NSMakeRange(0,line.length)]){
            double rate=[[line substringWithRange:[m rangeAtIndex:1]] doubleValue];
            if(rate>=29&&rate<=500)top=MAX(top,(int)lround(rate));
        }
        if(top){if(level>rank)best=0;rank=level;best=MAX(best,top);}
    }
    return best;
}
static int tbRate(int peak,int choice){
    int cap=peak?MIN(120,peak):(choice?120:60);
    if(choice)cap=MIN(cap,choice);
    return cap>=120?120:cap>=90?90:cap>=60?60:30;
}
static int tbEven(double n){return MAX(2,2*(int)lround(n/2));}
static CGSize tbCanvas(CGSize panel,int target){
    if(panel.width<=0||panel.height<=0)panel=CGSizeMake(1600,900);
    double ratio=panel.width/panel.height;
    // The tile bitmap handles up to 64 by 64 tiles of 64 pixels.
    double upper=MIN(4096.,sqrt(9000000.*ratio));
    double lower=MAX(800.,480.*ratio);
    int w=tbEven(MIN(upper,MAX(lower,target>0?MIN(panel.width,target):panel.width)));
    return CGSizeMake(w,MIN(4096,tbEven(w/ratio)));
}
static NSArray<NSNumber*> *tbWidths(CGSize panel){
    NSMutableArray *a=[NSMutableArray arrayWithObject:@0];
    CGSize native=tbCanvas(panel,0);
    for(NSNumber *candidate in @[@3840,@3200,@2880,@2560,@2304,@2048,@1920,@1600,@1440,@1280,@1024,@960,@800]){
        CGSize s=tbCanvas(panel,candidate.intValue);
        if(s.width<native.width&&s.width==candidate.intValue)[a addObject:candidate];
    }
    return a;
}
static BOOL tbRetina(CGSize size,int scale){
    if(scale==1)return NO;
    if(scale==2)return size.width>=1280&&size.height>=960;
    return size.width>=1600&&size.height>=1000;
}
static int tbVideoWidth(CGSize size,int fps){
    double budget=fps>60?2350000.:3600000.;
    int limit=tbEven(sqrt(budget*size.width/size.height));
    return MIN((int)size.width,MIN(fps>60?1920:2560,limit));
}
static NSString *tbDeviceKey(NSString *serial){
    // Keep a separate local preference dictionary per USB device.
    NSData *value=[serial dataUsingEncoding:NSUTF8StringEncoding];
    unsigned char bytes[CC_SHA256_DIGEST_LENGTH];
    CC_SHA256(value.bytes,(CC_LONG)value.length,bytes);
    NSMutableString *key=[NSMutableString stringWithString:@"screenOptions3."];
    for(int i=0;i<16;i++)[key appendFormat:@"%02x",bytes[i]];
    return key;
}

// Keep the selected workspace in Mac points. Backing pixels are independent
// from both the desktop's point size and the tablet's final drawable size.
typedef struct {CGSize backing,output,points;BOOL hidpi;} TBDesktop;
static TBDesktop tbDesktop(CGSize panel,int target,int scale){
    CGSize requested=tbCanvas(panel,target),native=tbCanvas(panel,0);
    BOOL retina=tbRetina(requested,scale);
    CGSize points=retina?CGSizeMake(requested.width/2,requested.height/2):requested;
    TBDesktop d={requested,requested,points,retina};
    if(!target||requested.width>=native.width)return d;
    d.output=native;
    if(!retina&&points.width<=2048&&points.height<=2048&&points.width*points.height<=3000000){
        d.backing=CGSizeMake(points.width*2,points.height*2);
        d.hidpi=YES;
    }
    return d;
}
