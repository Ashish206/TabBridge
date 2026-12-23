#pragma once
#import <CoreImage/CoreImage.h>
#import <VideoToolbox/VideoToolbox.h>

// Resample once before computing motion masks, so video, lossless patches and
// touch all use the same grid. The native-size path never enters this filter.
@interface TBPanelFit:NSObject {
    CVPixelBufferPoolRef _pool;
    VTPixelTransferSessionRef _fallback;
    CIContext *_ci;
    CGSize _out;
    BOOL _software;
}
-(instancetype)initWithOutput:(CGSize)size;
-(id)fit:(CVPixelBufferRef)image;
@end
@implementation TBPanelFit
-(instancetype)initWithOutput:(CGSize)size{
    if(!(self=[super init]))return nil;
    _out=size;
    NSDictionary *attrs=@{(id)kCVPixelBufferWidthKey:@((int)size.width),
        (id)kCVPixelBufferHeightKey:@((int)size.height),
        (id)kCVPixelBufferPixelFormatTypeKey:@(kCVPixelFormatType_32BGRA),
        (id)kCVPixelBufferIOSurfacePropertiesKey:@{},(id)kCVPixelBufferMetalCompatibilityKey:@YES};
    if(CVPixelBufferPoolCreate(NULL,NULL,(__bridge CFDictionaryRef)attrs,&_pool))return nil;
    VTPixelTransferSessionCreate(NULL,&_fallback);
    _ci=[CIContext contextWithOptions:@{kCIContextCacheIntermediates:@NO,kCIContextWorkingColorSpace:NSNull.null,kCIContextOutputColorSpace:NSNull.null}];
    return self;
}
-(id)fit:(CVPixelBufferRef)image{
    size_t w=CVPixelBufferGetWidth(image),h=CVPixelBufferGetHeight(image);
    if(w==_out.width&&h==_out.height)return (__bridge id)image;
    if(!w||!h||!_pool)return nil;
    CVPixelBufferRef dest=NULL;
    if(CVPixelBufferPoolCreatePixelBuffer(NULL,_pool,&dest)){
        // Software fallback for hosts without IOSurface sharing.
        if(_software)return nil;
        _software=YES;
        CVPixelBufferPoolRelease(_pool);_pool=NULL;
        NSDictionary *attrs=@{(id)kCVPixelBufferWidthKey:@((int)_out.width),
            (id)kCVPixelBufferHeightKey:@((int)_out.height),
            (id)kCVPixelBufferPixelFormatTypeKey:@(kCVPixelFormatType_32BGRA)};
        if(CVPixelBufferPoolCreate(NULL,NULL,(__bridge CFDictionaryRef)attrs,&_pool)||
            CVPixelBufferPoolCreatePixelBuffer(NULL,_pool,&dest))return nil;
        _ci=[CIContext contextWithOptions:@{kCIContextUseSoftwareRenderer:@YES,kCIContextWorkingColorSpace:NSNull.null,kCIContextOutputColorSpace:NSNull.null}];
    }
    id frame=CFBridgingRelease(dest);
    CGFloat sx=_out.width/w,sy=_out.height/h;
    CGRect target=(CGRect){CGPointZero,_out};
    if(_ci){
        @try{
            CIImage *src=[CIImage imageWithCVPixelBuffer:image options:@{kCIImageColorSpace:NSNull.null}];
            CIImage *scaled=[[src imageByClampingToExtent] imageByApplyingFilter:@"CILanczosScaleTransform"
                withInputParameters:@{@"inputScale":@(sy),@"inputAspectRatio":@(sx/sy)}];
            // Restrained luminance sharpening only when enlarging the picture.
            if(sx>1.01)scaled=[scaled imageByApplyingFilter:@"CISharpenLuminance"
                withInputParameters:@{@"inputSharpness":@(MIN(.45,.20+.28*(sx-1)))}];
            if(scaled){
                [_ci render:[scaled imageByCroppingToRect:target] toCVPixelBuffer:dest bounds:target colorSpace:NULL];
                return frame;
            }
        }@catch(NSException *e){_ci=nil;}
    }
    if(_fallback&&!VTPixelTransferSessionTransferImage(_fallback,image,dest))return frame;
    return nil;
}
-(void)dealloc{
    if(_pool)CVPixelBufferPoolRelease(_pool);
    if(_fallback){VTPixelTransferSessionInvalidate(_fallback);CFRelease(_fallback);}
}
@end
