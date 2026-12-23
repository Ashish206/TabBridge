#import "Source/Display.h"
#import <arpa/inet.h>
#import "Source/Sharp.h"
int main(){@autoreleasepool{
    int w=2800,h=1752;
    NSMutableData *data=[NSMutableData dataWithLength:w*h*4];
    Raster *last=nil;
    for(int j=0;j<4;j++){
        unsigned char *p=data.mutableBytes;
        for(int y=0;y<h;y++)for(int x=0;x<w;x++){
            if(j==1&&x>1200&&x<2750)continue;
            if(j==2&&x<2795&&y<1750)continue;
            if(j==3)continue;
            int o=(y*w+x)*4;
            p[o]=(x^y)+j;p[o+1]=x/2+j;p[o+2]=(x+y+j)*137;p[o+3]=255;
        }
        Raster *f=[Raster new];f.width=w;f.height=h;f.pixels=[data copy];
        double t=NSProcessInfo.processInfo.systemUptime;
        NSData *packet=difference(f,last,j+1);
        printf("%d bytes in %.2fms\n",(int)packet.length,(NSProcessInfo.processInfo.systemUptime-t)*1000);
        if(j==3){if(packet)return 2;break;}
        [packet writeToFile:[NSString stringWithFormat:@"test%d.bin",j] atomically:NO];
        last=f;
    }
}return 0;}
