#import <Cocoa/Cocoa.h>
#import "Source/PanelFit.h"
#include <assert.h>
int main(){@autoreleasepool{
    TBPanelFit *fit=[[TBPanelFit alloc]initWithOutput:CGSizeMake(2800,1752)];
    assert(fit);
    for(NSNumber *width in @[@1600,@1920,@2560,@2800,@3840]){@autoreleasepool{
        int w=width.intValue,h=w==2800?1752:w*5/8;
        CVPixelBufferRef buf=NULL;
        assert(!CVPixelBufferCreate(NULL,w,h,kCVPixelFormatType_32BGRA,(__bridge CFDictionaryRef)@{},&buf));
        CVPixelBufferLockBaseAddress(buf,0);
        for(int y=0;y<h;y++){
            uint32_t *p=(uint32_t*)((char*)CVPixelBufferGetBaseAddress(buf)+CVPixelBufferGetBytesPerRow(buf)*y);
            for(int x=0;x<w;x++)p[x]=x<w/2?0xff303030:0xffd0d0d0;
        }
        CVPixelBufferUnlockBaseAddress(buf,0);
        id frame=[fit fit:buf];assert(frame);
        CVPixelBufferRef out=(__bridge CVPixelBufferRef)frame;
        assert(CVPixelBufferGetWidth(out)==2800&&CVPixelBufferGetHeight(out)==1752);
        assert((out==buf)==(w==2800));
        assert(!CVPixelBufferLockBaseAddress(out,kCVPixelBufferLock_ReadOnly));
        for(int y=0;y<1752;y+=103){
            uint8_t *line=(uint8_t*)CVPixelBufferGetBaseAddress(out)+CVPixelBufferGetBytesPerRow(out)*y;
            assert(abs(line[20]-48)<=2&&abs(line[2794*4]-208)<=2);
            assert(line[1397*4]<65&&line[1402*4]>190);
        }
        CVPixelBufferUnlockBaseAddress(out,kCVPixelBufferLock_ReadOnly);
        CVPixelBufferRelease(buf);
    }}
    puts("Five backing sizes, edge alignment, gray levels and native bypass passed.");
}}
