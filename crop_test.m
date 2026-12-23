#import <Foundation/Foundation.h>
#import "Source/Crop.h"
#include <assert.h>
int main(void){@autoreleasepool{
    int w=2304,h=1440,pitch=2800*4;
    uint8_t *input=malloc(pitch*h),*y=malloc(w*h),*uv=malloc(w*h/2);
    for(int j=0;j<h;j++)for(int x=0;x<2800;x++){
        uint8_t *p=input+j*pitch+4*x;p[0]=p[1]=p[2]=(x/8)%256;p[3]=255;
    }
    double start=NSProcessInfo.processInfo.systemUptime;
    for(int i=0;i<100;i++)assert(tbConvertRegion(input+64,pitch,w,h,y,w,uv,w));
    printf("Conversion %.2f ms per frame\n",(NSProcessInfo.processInfo.systemUptime-start)*10);
    int max=0;
    for(int j=0;j<h;j++)for(int x=0;x<w;x++){
        int expected=input[j*pitch+4*x+64];
        int restored=(int)round((y[j*w+x]-16)*255.0/219.0);
        max=MAX(max,abs(restored-expected));
        assert(uv[(j/2)*w+x]==128);
    }
    printf("Neutral ramp max error %d of 255\n",max);assert(max<=1);
    for(int i=0;i<3;i++){
        for(int j=0;j<h;j++)for(int x=0;x<w;x++){
            uint8_t *p=input+j*pitch+4*x;p[0]=p[1]=p[2]=0;p[i]=255;
        }
        assert(tbConvertRegion(input,pitch,w,h,y,w,uv,w));
        int goal[]={32,173,63};assert(abs(y[0]-goal[i])<=1);
    }
    free(input);free(y);free(uv);
}}
