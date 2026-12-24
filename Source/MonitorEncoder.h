#pragma once
#import <Foundation/Foundation.h>
#import <VideoToolbox/VideoToolbox.h>
#import <CoreMedia/CoreMedia.h>
#import <CoreVideo/CoreVideo.h>

// Completion order is independent of callback timing. VideoToolbox may
// invoke a callback before submit returns, even on the submitting thread.
typedef void (^TBEncodedFrameHandler)(NSData *payload, BOOL isKey);
@interface TBPendingAccessUnit : NSObject
@property(nonatomic,copy) TBEncodedFrameHandler completion;
@property(nonatomic,strong) NSData *bytes;
@property(nonatomic) BOOL ready, idr;
@end
@implementation TBPendingAccessUnit
@end

static void TBDeliverReadyUnits(NSMutableArray<TBPendingAccessUnit *> *pending) {
    while(pending.firstObject.ready){
        TBPendingAccessUnit *unit=pending.firstObject;
        [pending removeObjectAtIndex:0];
        TBEncodedFrameHandler callback=unit.completion;
        unit.completion=nil;
        callback(unit.bytes,unit.bytes!=nil&&unit.idr);
    }
}

// The caller owns one encoder per consumer and serializes encode calls.
// Every returned access unit must reach its decoder in order. Skip source
// frames BEFORE compression. After dropping encoded bytes, request an IDR.
@interface MonitorEncoder : NSObject {
    VTCompressionSessionRef _session;
    int _fullRate;
    int32_t _width, _height, _fps;
    int64_t _frameNumber;
    BOOL _needsIDR;
    OSType _pixelFormat;
    dispatch_queue_t _delivery;
    NSMutableArray<TBPendingAccessUnit *> *_pending;
}
-(void)budget:(int)level;
@property(nonatomic,readonly) BOOL hardware;
@property(nonatomic,readonly) OSStatus lastStatus;
-(instancetype)initWithWidth:(int32_t)width height:(int32_t)height;
-(instancetype)initWithWidth:(int32_t)width height:(int32_t)height fps:(int)fps;
-(instancetype)initWithWidth:(int32_t)width height:(int32_t)height fps:(int)fps pixelFormat:(OSType)pixelFormat;
-(NSData *)encode:(CVPixelBufferRef)pixel forceKeyframe:(BOOL)force isKeyframe:(BOOL *)isKey;
// Serialize submit and drain on the sender thread. Limit in-flight frames
// there and never hold a lock needed by a completion while draining.
// Once accepted, the callback fires exactly once on a private serial queue.
// A nil payload means that the caller should recover with an IDR or fallback.
-(BOOL)submit:(CVPixelBufferRef)pixel forceKeyframe:(BOOL)force completion:(TBEncodedFrameHandler)block;
-(void)drain;
@end

// Convert the length-prefixed AVC block into a single WebCodecs Annex B
// access unit. Get the parameter sets from this exact sample's description.
static NSData *TBAnnexUnit(CMSampleBufferRef sample, BOOL *isKey) {
    if(!sample || !CMSampleBufferDataIsReady(sample))return nil;
    CMBlockBufferRef block=CMSampleBufferGetDataBuffer(sample);
    CMVideoFormatDescriptionRef fmt=CMSampleBufferGetFormatDescription(sample);
    if(!block||!fmt)return nil;
    const size_t bytes=CMBlockBufferGetDataLength(block);
    size_t setCount=0;
    int field=0;
    if(!bytes||CMVideoFormatDescriptionGetH264ParameterSetAtIndex(fmt,0,NULL,NULL,&setCount,&field)
        ||(field!=1&&field!=2&&field!=4))return nil;
    NSMutableData *encoded=[NSMutableData dataWithLength:bytes];
    if(CMBlockBufferCopyDataBytes(block,0,bytes,encoded.mutableBytes))return nil;
    const uint8_t *p=encoded.bytes;
    static const uint8_t prefix[4]={0,0,0,1};
    BOOL idr=NO, picture=NO;
    size_t nals=0;
    for(size_t offset=0;offset<bytes;nals++){
        if(bytes-offset<(size_t)field)return nil;
        uint32_t n=0;
        for(int j=0;j<field;j++)n=(n<<8)|p[offset++];
        if(!n||n>bytes-offset)return nil;
        uint8_t type=p[offset]&0x1f;
        if(type==5)idr=YES;
        if(type==1||type==5)picture=YES;
        offset+=n;
    }
    if(!picture)return nil;
    *isKey=idr;
    // Most frames are P-frames with four-byte lengths. Rewrite the length
    // words in the private copy to avoid allocating a second data buffer.
    if(!idr&&field==4){
        uint8_t *q=encoded.mutableBytes;
        for(size_t offset=0;offset<bytes;){
            uint32_t word=0;memcpy(&word,q+offset,4);
            memcpy(q+offset,prefix,4);offset+=4+CFSwapInt32BigToHost(word);
        }
        return encoded;
    }
    NSMutableData *out=[NSMutableData dataWithCapacity:bytes+nals*(4-field)+256];
    if(idr){
        if(setCount<2)return nil;
        for(size_t i=0;i<setCount;i++){
            const uint8_t *set=NULL;size_t n=0;
            if(CMVideoFormatDescriptionGetH264ParameterSetAtIndex(fmt,i,&set,&n,NULL,NULL)||!n)return nil;
            [out appendBytes:prefix length:4];[out appendBytes:set length:n];
        }
    }
    for(size_t offset=0;offset<bytes;){
        uint32_t n=0;
        for(int j=0;j<field;j++)n=(n<<8)|p[offset++];
        [out appendBytes:prefix length:4];[out appendBytes:p+offset length:n];offset+=n;
    }
    return out;
}
@implementation MonitorEncoder
-(void)budget:(int)level{
    if(!_session||!_fullRate)return;
    int bps=(int)(_fullRate*(level==2?.48:level==1?.74:1.));
    VTSessionSetProperty(_session,kVTCompressionPropertyKey_AverageBitRate,(__bridge CFNumberRef)@(bps));
}
-(void)closeSession {
    if(_session){VTCompressionSessionInvalidate(_session);CFRelease(_session);_session=NULL;}
}
-(void)dealloc { if(_delivery)[self drain]; [self closeSession]; }
-(OSStatus)configure:(BOOL)lowLatency {
    NSMutableDictionary *spec=[@{(__bridge NSString *)kVTVideoEncoderSpecification_RequireHardwareAcceleratedVideoEncoder:@YES} mutableCopy];
    if(lowLatency)spec[(__bridge NSString*)kVTVideoEncoderSpecification_EnableLowLatencyRateControl]=@YES;
    NSDictionary *attrs=@{(__bridge NSString *)kCVPixelBufferPixelFormatTypeKey:@(_pixelFormat),
                          (__bridge NSString *)kCVPixelBufferWidthKey:@(_width),
                          (__bridge NSString *)kCVPixelBufferHeightKey:@(_height),
                          (__bridge NSString *)kCVPixelBufferIOSurfacePropertiesKey:@{}};
    OSStatus e=VTCompressionSessionCreate(NULL,_width,_height,kCMVideoCodecType_H264,
        (__bridge CFDictionaryRef)spec,(__bridge CFDictionaryRef)attrs,NULL,NULL,NULL,&_session);
    if(e)return e;
    VTSessionSetProperty(_session,kVTCompressionPropertyKey_RealTime,kCFBooleanTrue);
    VTSessionSetProperty(_session,kVTCompressionPropertyKey_PrioritizeEncodingSpeedOverQuality,kCFBooleanTrue);
    VTSessionSetProperty(_session,kVTCompressionPropertyKey_ExpectedFrameRate,(__bridge CFNumberRef)@(_fps));
    if(_fps>60){
        if(@available(macOS 15.0,*)){
            VTSessionSetProperty(_session,kVTCompressionPropertyKey_MaximumRealTimeFrameRate,
                                 (__bridge CFNumberRef)@(_fps));
        }
    }
    // Low latency rate control automatically chooses High Profile, forbids
    // B-frames and lookahead, and can reject explicit GOP/profile settings.
    if(!lowLatency){
        e=VTSessionSetProperty(_session,kVTCompressionPropertyKey_ProfileLevel,kVTProfileLevel_H264_High_AutoLevel);
        if(e)return e;
        e=VTSessionSetProperty(_session,kVTCompressionPropertyKey_AllowFrameReordering,kCFBooleanFalse);
        if(e)return e;
        VTSessionSetProperty(_session,kVTCompressionPropertyKey_MaxFrameDelayCount,(__bridge CFNumberRef)@1);
    }
    // At 120 Hz adjacent desktop frames share more detail. Increase the
    // budget by 60% instead of doubling traffic. Native S9+ targets 78.5 Mbps.
    const int64_t pixels=(int64_t)_width*_height;
    int bps=_fps>60?(int)MIN(80000000LL,MAX(22000000LL,16LL*pixels)):
                      (int)MIN(60000000LL,MAX(14000000LL,10LL*pixels));
    _fullRate=bps;
    e=VTSessionSetProperty(_session,kVTCompressionPropertyKey_AverageBitRate,(__bridge CFNumberRef)@(bps));
    if(e)return e;
    VTSessionSetProperty(_session,kVTCompressionPropertyKey_ColorPrimaries,kCVImageBufferColorPrimaries_ITU_R_709_2);
    VTSessionSetProperty(_session,kVTCompressionPropertyKey_TransferFunction,kCVImageBufferTransferFunction_sRGB);
    VTSessionSetProperty(_session,kVTCompressionPropertyKey_YCbCrMatrix,kCVImageBufferYCbCrMatrix_ITU_R_709_2);
    return VTCompressionSessionPrepareToEncodeFrames(_session);
}
-(instancetype)initWithWidth:(int32_t)width height:(int32_t)height {
    return [self initWithWidth:width height:height fps:60];
}
-(instancetype)initWithWidth:(int32_t)width height:(int32_t)height fps:(int)fps {
    return [self initWithWidth:width height:height fps:fps pixelFormat:kCVPixelFormatType_32BGRA];
}
-(instancetype)initWithWidth:(int32_t)width height:(int32_t)height fps:(int)fps pixelFormat:(OSType)pixelFormat {
    if(!(self=[super init]))return nil;
    if(pixelFormat!=kCVPixelFormatType_32BGRA&&pixelFormat!=kCVPixelFormatType_420YpCbCr8BiPlanarVideoRange)return nil;
    _pixelFormat=pixelFormat;
    if(width<=0||height<=0||width%2||height%2||width>16384||height>16384)return nil;
    if(fps!=30&&fps!=60&&fps!=90&&fps!=120)return nil;
    _width=width;_height=height;_fps=fps;
    _lastStatus=[self configure:YES];
    if(_lastStatus){
        [self closeSession];
        _lastStatus=[self configure:NO];
    }
    if(_lastStatus){NSLog(@"TabBridge video encoder unavailable (%d)",(int)_lastStatus);return nil;}
    _hardware=YES;_needsIDR=YES;
    _pending=[NSMutableArray arrayWithCapacity:3];
    _delivery=dispatch_queue_create("TabBridge.AVC.delivery",dispatch_queue_attr_make_with_qos_class(DISPATCH_QUEUE_SERIAL,QOS_CLASS_USER_INITIATED,0));
    void *identity=(__bridge void *)_delivery;
    dispatch_queue_set_specific(_delivery,identity,identity,NULL);
    return self;
}
-(BOOL)submit:(CVPixelBufferRef)pixel forceKeyframe:(BOOL)force completion:(TBEncodedFrameHandler)block {
    if(!block||!pixel||!_session||CVPixelBufferGetWidth(pixel)!=(size_t)_width||
       CVPixelBufferGetHeight(pixel)!=(size_t)_height||CVPixelBufferGetPixelFormatType(pixel)!=_pixelFormat){
        _lastStatus=kVTParameterErr;
        return NO;
    }
    BOOL requireKey=_needsIDR||force||(_frameNumber%(3*_fps)==0);
    NSDictionary *properties=requireKey?@{(__bridge NSString *)kVTEncodeFrameOptionKey_ForceKeyFrame:@YES}:nil;
    CMTime pts=CMTimeMake(_frameNumber++,_fps);
    TBPendingAccessUnit *unit=[TBPendingAccessUnit new];
    unit.completion=block;
    dispatch_queue_t delivery=_delivery;
    NSMutableArray *pending=_pending;
    VTEncodeInfoFlags flags=0;
    _lastStatus=VTCompressionSessionEncodeFrameWithOutputHandler(_session,pixel,pts,CMTimeMake(1,_fps),
        (__bridge CFDictionaryRef)properties,&flags,^(OSStatus status,VTEncodeInfoFlags info,CMSampleBufferRef sample){
        @autoreleasepool{
            BOOL idr=NO;
            NSData *encoded=nil;
            if(!status&&!(info&kVTEncodeInfo_FrameDropped))encoded=TBAnnexUnit(sample,&idr);
            if(requireKey&&!idr)encoded=nil;
            dispatch_async(delivery,^{
                unit.bytes=encoded;unit.idr=idr;unit.ready=YES;
                TBDeliverReadyUnits(pending);
            });
        }
    });
    // Rejected frames never enter the delivery queue, so even a synchronous
    // drop notification cannot fire a caller completion after returning NO.
    if(_lastStatus||(flags&kVTEncodeInfo_FrameDropped)){
        if(!_lastStatus)_lastStatus=kVTVideoEncoderMalfunctionErr;
        _needsIDR=YES;return NO;
    }
    _needsIDR=NO;
    dispatch_async(delivery,^{
        [pending addObject:unit];
        TBDeliverReadyUnits(pending);
    });
    return YES;
}
-(void)drain {
    if(!_session||!_delivery)return;
    OSStatus e=VTCompressionSessionCompleteFrames(_session,kCMTimeInvalid);
    if(e){_lastStatus=e;_needsIDR=YES;}
    // The completion barrier above ensures that all output handlers have
    // scheduled their results. Account for outstanding slots on a VT error.
    NSMutableArray<TBPendingAccessUnit *> *pending=_pending;
    dispatch_block_t finish=^{
        for(TBPendingAccessUnit *unit in pending)unit.ready=YES;
        TBDeliverReadyUnits(pending);
    };
    if(dispatch_get_specific((__bridge void *)_delivery))dispatch_async(_delivery,finish);
    else dispatch_sync(_delivery,finish);
}
-(NSData *)encode:(CVPixelBufferRef)pixel forceKeyframe:(BOOL)force isKeyframe:(BOOL *)isKey {
    if(isKey)*isKey=NO;
    if(!pixel||CVPixelBufferGetWidth(pixel)!=(size_t)_width||CVPixelBufferGetHeight(pixel)!=(size_t)_height){
        _lastStatus=kVTParameterErr;return nil;
    }
    BOOL requireKey=_needsIDR||force||(_frameNumber%(3*_fps)==0);
    NSDictionary *options=requireKey?@{(__bridge NSString *)kVTEncodeFrameOptionKey_ForceKeyFrame:@YES}:nil;
    // A fixed frame interval keeps rate control stable after idle periods.
    CMTime pts=CMTimeMake(_frameNumber++,_fps);
    __block NSData *payload=nil;
    __block BOOL idr=NO;
    __block OSStatus status=kVTVideoEncoderMalfunctionErr;
    _lastStatus=VTCompressionSessionEncodeFrameWithOutputHandler(_session,pixel,pts,CMTimeMake(1,_fps),
         (__bridge CFDictionaryRef)options,NULL,^(OSStatus code,VTEncodeInfoFlags flags,CMSampleBufferRef sample){
        @autoreleasepool{
            status=code;
            if(code==noErr&&!(flags&kVTEncodeInfo_FrameDropped))payload=TBAnnexUnit(sample,&idr);
            if(!payload&&!status)status=kVTVideoEncoderMalfunctionErr;
        }
    });
    if(!_lastStatus)_lastStatus=VTCompressionSessionCompleteFrames(_session,pts);
    if(!_lastStatus)_lastStatus=status;
    if(_lastStatus||(requireKey&&!idr)){
        _needsIDR=YES;
        if(!_lastStatus)_lastStatus=kVTVideoEncoderMalfunctionErr;
        return nil;
    }
    _needsIDR=NO;
    if(isKey)*isKey=idr;
    return payload;
}
@end
