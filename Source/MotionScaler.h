#pragma once
#import "Crop.h"
#import <VideoToolbox/VideoToolbox.h>

// Only the moving AVC picture is scaled. Keep the original SCK surface to
// restore native desktop pixels and keep pointer coordinates unchanged.
@interface TBMotionScaler:NSObject {
    VTPixelTransferSessionRef _transfer;
    CVPixelBufferPoolRef _buffers;
}
-(instancetype)initWithWidth:(int)width height:(int)height;
-(id)scale:(CVPixelBufferRef)pixel;
@end
@implementation TBMotionScaler
-(instancetype)initWithWidth:(int)width height:(int)height{
    if(!(self=[super init]))return nil;
    NSDictionary *attributes=@{(id)kCVPixelBufferWidthKey:@(width),(id)kCVPixelBufferHeightKey:@(height),
        (id)kCVPixelBufferPixelFormatTypeKey:@(kCVPixelFormatType_420YpCbCr8BiPlanarVideoRange),(id)kCVPixelBufferIOSurfacePropertiesKey:@{}};
    if(VTPixelTransferSessionCreate(NULL,&_transfer)||
       CVPixelBufferPoolCreate(NULL,NULL,(__bridge CFDictionaryRef)attributes,&_buffers))return nil;
    VTSessionSetProperty(_transfer,kVTPixelTransferPropertyKey_RealTime,kCFBooleanTrue);
    VTSessionSetProperty(_transfer,kVTPixelTransferPropertyKey_DestinationYCbCrMatrix,kCVImageBufferYCbCrMatrix_ITU_R_709_2);
    VTSessionSetProperty(_transfer,kVTPixelTransferPropertyKey_DestinationTransferFunction,kCVImageBufferTransferFunction_sRGB);
    VTSessionSetProperty(_transfer,kVTPixelTransferPropertyKey_DestinationColorPrimaries,kCVImageBufferColorPrimaries_ITU_R_709_2);
    return self;
}
-(id)scale:(CVPixelBufferRef)pixel{
    CVPixelBufferRef dest=NULL;
    if(CVPixelBufferPoolCreatePixelBuffer(NULL,_buffers,&dest))return nil;
    OSStatus err=VTPixelTransferSessionTransferImage(_transfer,pixel,dest);
    if(err){CVPixelBufferRelease(dest);return nil;}
    return CFBridgingRelease(dest);
}
// Native rendering uses the same luma grid at the sender and receiver.
-(id)crop:(CVPixelBufferRef)pixel x:(int)x y:(int)y width:(int)w height:(int)h{
    if(x<0||y<0||x+w>CVPixelBufferGetWidth(pixel)||y+h>CVPixelBufferGetHeight(pixel))return nil;
    CVPixelBufferRef dest=NULL;
    if(CVPixelBufferPoolCreatePixelBuffer(NULL,_buffers,&dest))return nil;
    BOOL ok=NO;
    if(!CVPixelBufferLockBaseAddress(pixel,kCVPixelBufferLock_ReadOnly)){
        if(!CVPixelBufferLockBaseAddress(dest,0)){
            size_t stride=CVPixelBufferGetBytesPerRow(pixel);
            uint8_t *base=CVPixelBufferGetBaseAddress(pixel);
            ok=tbConvertRegion(base+y*stride+4*x,stride,w,h,
              CVPixelBufferGetBaseAddressOfPlane(dest,0),CVPixelBufferGetBytesPerRowOfPlane(dest,0),
              CVPixelBufferGetBaseAddressOfPlane(dest,1),CVPixelBufferGetBytesPerRowOfPlane(dest,1));
            CVPixelBufferUnlockBaseAddress(dest,0);
        }
        CVPixelBufferUnlockBaseAddress(pixel,kCVPixelBufferLock_ReadOnly);
    }
    if(!ok){CVPixelBufferRelease(dest);return nil;}
    CVBufferSetAttachment(dest,kCVImageBufferTransferFunctionKey,kCVImageBufferTransferFunction_sRGB,kCVAttachmentMode_ShouldPropagate);
    CVBufferSetAttachment(dest,kCVImageBufferColorPrimariesKey,kCVImageBufferColorPrimaries_ITU_R_709_2,kCVAttachmentMode_ShouldPropagate);
    CVBufferSetAttachment(dest,kCVImageBufferYCbCrMatrixKey,kCVImageBufferYCbCrMatrix_ITU_R_709_2,kCVAttachmentMode_ShouldPropagate);
    return CFBridgingRelease(dest);
}
-(void)dealloc{
    if(_transfer){VTPixelTransferSessionInvalidate(_transfer);CFRelease(_transfer);}
    if(_buffers)CVPixelBufferPoolRelease(_buffers);
}
@end
