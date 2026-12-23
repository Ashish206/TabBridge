#import <Cocoa/Cocoa.h>
#import <ScreenCaptureKit/ScreenCaptureKit.h>
#import <CoreImage/CoreImage.h>

// Local declarations for the non-public virtual monitor interface.
// Look up the classes dynamically so a missing API produces a useful error.
@interface CGVirtualDisplayDescriptor:NSObject
@property(copy) NSString *name;
@property(strong) dispatch_queue_t queue;
@property unsigned vendorID, productID, serialNum, maxPixelsWide, maxPixelsHigh;
@property CGSize sizeInMillimeters;
@property CGPoint whitePoint, redPrimary, greenPrimary, bluePrimary;
@end
@interface CGVirtualDisplayMode:NSObject
-(instancetype)initWithWidth:(unsigned)w height:(unsigned)h refreshRate:(double)hz;
@end
@interface CGVirtualDisplaySettings:NSObject
@property(copy) NSArray *modes;
@property unsigned hiDPI;
@end
@interface CGVirtualDisplay:NSObject
-(instancetype)initWithDescriptor:(CGVirtualDisplayDescriptor*)descriptor;
-(BOOL)applySettings:(CGVirtualDisplaySettings*)settings;
@property(readonly) CGDirectDisplayID displayID;
@end

static CGVirtualDisplay *makeDisplay(unsigned width,unsigned height,BOOL retina,int fps){
    CGVirtualDisplayDescriptor *d=[NSClassFromString(@"CGVirtualDisplayDescriptor") new];
    d.queue=dispatch_get_main_queue();
    d.name=@"TabBridge";
    d.vendorID=0x5442; d.productID=0x0901; d.serialNum=9000+width+height*5000+retina*25000000+(fps/30)*50000000u;
    d.maxPixelsWide=width; d.maxPixelsHigh=height;
    d.sizeInMillimeters=CGSizeMake(267,267.*height/width);
    d.whitePoint=CGPointMake(.3127,.3290); d.redPrimary=CGPointMake(.64,.33);
    d.greenPrimary=CGPointMake(.30,.60); d.bluePrimary=CGPointMake(.15,.06);
    CGVirtualDisplayMode *mode=[[NSClassFromString(@"CGVirtualDisplayMode") alloc] initWithWidth:width/(retina?2:1) height:height/(retina?2:1) refreshRate:fps];
    CGVirtualDisplaySettings *s=[NSClassFromString(@"CGVirtualDisplaySettings") new];
    if(!d||!mode||!s)return nil;
    s.modes=@[mode]; s.hiDPI=retina;
    CGVirtualDisplay *v=[[NSClassFromString(@"CGVirtualDisplay") alloc] initWithDescriptor:d];
    if(![v applySettings:s])return nil;
    return v;
}
static BOOL tbActiveDesktop(CGDirectDisplayID i) {
    return i&&CGDisplayIsActive(i)&&!CGDisplayIsInMirrorSet(i)&&!CGDisplayMirrorsDisplay(i);
}
static BOOL independent(CGDirectDisplayID i) {
    return i && i!=CGMainDisplayID() && CGDisplayIsActive(i) && !CGDisplayIsInMirrorSet(i) && !CGDisplayMirrorsDisplay(i);
}
// macOS may initially make the new monitor the source of a mirror set.
// Detach only displays paired with this virtual ID, then restore the old main.
static BOOL separateDisplay(CGDirectDisplayID i) {
    if(!i)return NO;
    CGDirectDisplayID ids[32];uint32_t count=0;
    CGGetOnlineDisplayList(32,ids,&count);
    CGDisplayConfigRef config=NULL;
    if(CGBeginDisplayConfiguration(&config))return NO;
    BOOL changed=NO;
    for(unsigned j=0;j<count;j++){
        CGDirectDisplayID source=CGDisplayMirrorsDisplay(ids[j]);
        if(source && (source==i||ids[j]==i)){
            if(CGConfigureDisplayMirrorOfDisplay(config,ids[j],kCGNullDirectDisplay)){
                CGCancelDisplayConfiguration(config);return NO;
            }
            changed=YES;
        }
    }
    if(!changed){CGCancelDisplayConfiguration(config);return YES;}
    return CGCompleteDisplayConfiguration(config,kCGConfigureForSession)==kCGErrorSuccess;
}
static BOOL positionDisplay(CGDirectDisplayID i,CGDirectDisplayID original,BOOL left) {
    if(!i||!original||i==original||!CGDisplayIsActive(original))return NO;
    CGRect bounds=CGDisplayBounds(original);
    CGPoint origin=bounds.origin;
    CGDirectDisplayID ids[32]; uint32_t count=0;
    CGGetActiveDisplayList(32,ids,&count);
    for(unsigned j=0;j<count;j++)if(ids[j]!=i)bounds=CGRectUnion(bounds,CGDisplayBounds(ids[j]));
    CGDisplayConfigRef config=NULL;
    if(CGBeginDisplayConfiguration(&config))return NO;
    int x=(left?CGRectGetMinX(bounds)-CGDisplayBounds(i).size.width:CGRectGetMaxX(bounds))-origin.x;
    if(CGConfigureDisplayOrigin(config,original,0,0)||CGConfigureDisplayOrigin(config,i,x,0)){
        CGCancelDisplayConfiguration(config);return NO;
    }
    return CGCompleteDisplayConfiguration(config,kCGConfigureForSession)==kCGErrorSuccess;
}

static BOOL setDesktopSize(CGDirectDisplayID i, unsigned pixels, unsigned rows, BOOL retina, int fps) {
    unsigned logical=retina?pixels/2:pixels;
    NSDictionary *opts=@{(__bridge NSString*)kCGDisplayShowDuplicateLowResolutionModes:@YES};
    NSArray *modes=CFBridgingRelease(CGDisplayCopyAllDisplayModes(i,(__bridge CFDictionaryRef)opts));
    CGDisplayModeRef best=NULL; double bestCost=INFINITY;
    for(id entry in modes){
        CGDisplayModeRef m=(__bridge CGDisplayModeRef)entry;
        if(CGDisplayModeGetWidth(m)==logical&&CGDisplayModeGetHeight(m)==(retina?rows/2:rows)){
            if(CGDisplayModeGetPixelWidth(m)!=pixels || CGDisplayModeGetPixelHeight(m)!=rows)continue;
            double cost=fabs(CGDisplayModeGetRefreshRate(m)-fps);
            if(cost<bestCost){best=m;bestCost=cost;}
        }
    }
    if(!best)return NO;
    return CGDisplaySetDisplayMode(i,best,NULL)==kCGErrorSuccess;
}
