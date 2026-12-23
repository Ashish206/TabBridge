#import "Source/Display.h"
#import <arpa/inet.h>
#import "Source/Sharp.h"
#import "Source/Regions.h"
#include <assert.h>
int main(void){@autoreleasepool{
    const int w=2800,h=1752;
    CVPixelBufferRef a,b;
    assert(!CVPixelBufferCreate(NULL,w,h,kCVPixelFormatType_32BGRA,NULL,&a));
    assert(!CVPixelBufferCreate(NULL,w,h,kCVPixelFormatType_32BGRA,NULL,&b));
    for(int i=0;i<2;i++){
        CVPixelBufferRef im=i?b:a;
        CVPixelBufferLockBaseAddress(im,0);
        uint8_t* base=CVPixelBufferGetBaseAddress(im);size_t pitch=CVPixelBufferGetBytesPerRow(im);
        memset(base,99,pitch*h);
        if(i)for(int y=234;y<624;y++)memset(base+y*pitch+4*192,193,4*900);
        CVPixelBufferUnlockBaseAddress(im,0);
    }
    TBChanges d=tbChangedPixels(b,a);
    assert(d.count==105);
    TBChanges drawn=tbRegions(@[[NSValue valueWithRect:NSMakeRect(192,234,900,390)]],w,h);
    assert(!memcmp(drawn.rows,d.rows,sizeof(d.rows)));
    TBChanges edge=tbRegions(@[[NSValue valueWithRect:NSMakeRect(w-1,h-1,40,40)]],w,h);
    assert(edge.count==1&&edge.rows[27]==(1ULL<<43));
    TBWindow win=tbWindow(&d,w,h,2304,1440,(TBWindow){0});assert(win.native);
    NSData *data=tbLossless(b,&d,3);assert(!memcmp(data.bytes,"RGB2",4));
    [data writeToFile:@"menu.bin" atomically:YES];
    TBChanges large={0};tbMark(&large,43,27);tbMerge(&large,&d);
    assert(!tbWindow(&large,w,h,2304,1440,win).native);
    NSData *m=tbMask(&large,(TBWindow){0},w,h);assert(m.length==172&&(((uint8_t*)m.bytes)[171]&8));
    assert(tbChangedPixels(b,b).count==0);
    for(int j=0;j<28;j++)for(int i=0;i<44;i++){
        TBChanges single={0};tbMark(&single,i,j);
        TBWindow v=tbWindow(&single,w,h,2304,1440,(TBWindow){0});
        assert(v.native&&v.x<=i*64&&v.y<=j*64&&v.x+2304>=MIN(w,(i+1)*64)&&v.y+1440>=MIN(h,(j+1)*64));
    }
    // A one-code change must survive even when the previous frame was nearly black.
    uint8_t dark[64],shade[64];
    for(int level=0;level<254;level++){
        memset(dark,level,64);memcpy(shade,dark,64);
        assert(tbCell(dark,16,shade,16,4,4)==255);
        for(int j=0;j<16;j++){
            shade[j*4]^=1;assert(tbCell(shade,16,dark,16,4,4)==0);
            shade[j*4]^=1;
        }
        memset(shade,level+1,64);
        assert(tbCell(dark,16,shade,16,4,4)==level+1);
        assert(tbCell(dark,16,shade,16,2,1)==level+1);
    }
    // Moving popup over a dim, textured wallpaper. Each frame is checked
    // against the original, including gaps when the decoder drops frames.
    TBChanges drag={0};
    for(int y=0;y<16;y++)for(int x=0;x<24;x++)tbMark(&drag,x,y);
    int cols=(w+3)/4;uLongf len=cols*((h+3)/4);
    uint8_t *cells=malloc(len);
    double begin=NSProcessInfo.processInfo.systemUptime;
    for(int step=0;step<30;step++){@autoreleasepool{
        assert(!CVPixelBufferLockBaseAddress(b,0));
        uint8_t *pixels=CVPixelBufferGetBaseAddress(b);size_t pitch=CVPixelBufferGetBytesPerRow(b);
        for(int y=0;y<1024;y++){
            memset(pixels+y*pitch,99,1536*4);
            if(y>=step*20&&y<step*20+400)memset(pixels+y*pitch+4*480,98,600*4);
            pixels[y*pitch+4*48]=98;
        }
        CVPixelBufferUnlockBaseAddress(b,0);
        NSData *packed=tbVerifiedCells(b,a,&drag);assert(packed);
        uLongf actual=len;
        assert(uncompress(cells,&actual,packed.bytes,packed.length)==Z_OK&&actual==len);
        assert(cells[(step*5)*cols+120]==99);
        assert(cells[(step*5)*cols+12]==0);
        if(step)assert(cells[(step*5-1)*cols+120]==255);
        assert(cells[cols*350+120]==0);
    }}
    printf("30 dim popup positions, 4064 one-level changes, partial edges and compressed maps passed (%.2f ms incl. test setup and inflate)\n",(NSProcessInfo.processInfo.systemUptime-begin)*1000/30);
    free(cells);
    // Round-trip this exact sender through the production Java reader.
    // Non-multiple width/height exercise both clipped edges and row stride.
    CVPixelBufferRef desk[2];
    const int dw=390,dh=258;
    for(int i=0;i<2;i++)assert(!CVPixelBufferCreate(NULL,dw,dh,kCVPixelFormatType_32BGRA,NULL,&desk[i]));
    NSMutableData *trace=[NSMutableData data];
    for(int step=0;step<=16;step++){
        CVPixelBufferRef frame=desk[step%2];
        CVPixelBufferLockBaseAddress(frame,0);
        for(int y=0;y<dh;y++){
            uint8_t *line=(uint8_t*)CVPixelBufferGetBaseAddress(frame)+y*CVPixelBufferGetBytesPerRow(frame);
            for(int x=0;x<dw;x++){
                int dx=x-(step<=2?280:step*17),dy=y-(step<=2?0:(step*23)%180);
                BOOL panel=step!=2&&step!=16&&dx>=0&&dy>=0&&dx<110&&dy<94;
                BOOL shadow=step!=2&&step!=16&&dx>=-8&&dx<118&&dy>=-8&&dy<102;
                for(int c=0;c<3;c++)line[x*4+c]=panel?55+c:5+c+(x*3+y*7)%16-(int)shadow;
                line[x*4+3]=255;
            }
        }
        CVPixelBufferUnlockBaseAddress(frame,0);
        TBChanges update=tbChangedPixels(frame,step?desk[(step-1)%2]:NULL);
        if(!update.count)continue;
        NSData *frameData=tbExactBands(frame,&update,step+1);assert(frameData);
        word(trace,(uint32_t)frameData.length);[trace appendData:frameData];
    }
    assert([trace writeToFile:@"trail.bin" atomically:YES]);
    CVPixelBufferRelease(desk[0]);CVPixelBufferRelease(desk[1]);
    CVPixelBufferRelease(a);CVPixelBufferRelease(b);
    puts("105-tile selection, mask union, 1232 native crop positions and idle equality passed");
}}
