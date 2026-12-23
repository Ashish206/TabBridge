#pragma once
#import <Accelerate/Accelerate.h>
// Turn the original sRGB code values into video-range NV12 in one pass.
// Keep the native luma grid and avoid a second gamma conversion.
static BOOL tbConvertRegion(uint8_t *bgra,size_t stride,int w,int h,
                            void *luma,size_t yStride,void *chroma,size_t uvStride){
    static dispatch_once_t once;
    static vImage_ARGBToYpCbCr conversion;
    static vImage_Error status;
    dispatch_once(&once,^{
        vImage_YpCbCrPixelRange range={16,128,235,240,235,16,240,16};
        status=vImageConvert_ARGBToYpCbCr_GenerateConversion(kvImage_ARGBToYpCbCrMatrix_ITU_R_709_2,&range,&conversion,kvImageARGB8888,kvImage420Yp8_CbCr8,kvImageNoFlags);
    });
    if(status)return NO;
    vImage_Buffer input={bgra,(size_t)h,(size_t)w,stride};
    vImage_Buffer y={luma,(size_t)h,(size_t)w,yStride};
    vImage_Buffer uv={chroma,(size_t)h/2,(size_t)w/2,uvStride};
    const uint8_t bgraToArgb[]={3,2,1,0};
    return vImageConvert_ARGB8888To420Yp8_CbCr8(&input,&y,&uv,&conversion,bgraToArgb,kvImageNoFlags)==kvImageNoError;
}
