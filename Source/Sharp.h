#import <zlib.h>
#import <arm_neon.h>

// Each client maintains its own previous delivered state. A change is measured
// against that state, so intermediate captures can be discarded safely.
@interface Raster:NSObject
@property int width,height;
@property(strong) NSData *pixels;
@end
@implementation Raster @end

static Raster *copyRaster(CVPixelBufferRef image){
    size_t w=CVPixelBufferGetWidth(image),h=CVPixelBufferGetHeight(image);
    if(!w||!h||w>4096||h>4096||CVPixelBufferGetPixelFormatType(image)!=kCVPixelFormatType_32BGRA)return nil;
    if(CVPixelBufferLockBaseAddress(image,kCVPixelBufferLock_ReadOnly))return nil;
    size_t pitch=CVPixelBufferGetBytesPerRow(image);
    const uint8_t *base=CVPixelBufferGetBaseAddress(image);
    NSMutableData *data=[NSMutableData dataWithLength:w*h*4];
    if(pitch==4*w)memcpy(data.mutableBytes,base,data.length);
    else for(size_t y=0;y<h;y++)memcpy((uint8_t*)data.mutableBytes+y*4*w,base+y*pitch,4*w);
    CVPixelBufferUnlockBaseAddress(image,kCVPixelBufferLock_ReadOnly);
    Raster *result=[Raster new];result.width=(int)w;result.height=(int)h;result.pixels=data;return result;
}
static void word(NSMutableData *buf,uint32_t value){
    uint32_t be=htonl(value); [buf appendBytes:&be length:4];
}
static void chunk(NSMutableData *buf,const char *type,const void *bytes,uint32_t len){
    word(buf,len);[buf appendBytes:type length:4];
    uLong crc=crc32(0,(const Bytef*)type,4);
    if(len){[buf appendBytes:bytes length:len];crc=crc32(crc,bytes,len);}
    word(buf,(uint32_t)crc);
}
// Convert opaque sRGB BGRA to full resolution RGB and apply the reversible
// PNG Sub filter. No YUV conversion, chroma subsampling or quantization.
static void rowRGB(uint8_t *dst,const uint8_t *src,int w){
    *dst++=1;int x=0;
    uint8x16_t last[3]={vdupq_n_u8(0),vdupq_n_u8(0),vdupq_n_u8(0)};
    for(;x+16<=w;x+=16){
        uint8x16x4_t v=vld4q_u8(src+4*x);
        uint8x16x3_t out;
        for(int i=0;i<3;i++){
            uint8x16_t c=v.val[2-i];
            out.val[i]=vsubq_u8(c,vextq_u8(last[i],c,15));
            last[i]=c;
        }
        vst3q_u8(dst+3*x,out);
    }
    for(;x<w;x++)for(int i=0;i<3;i++){
        int k=4*x+2-i;dst[x*3+i]=src[k]-(x?src[k-4]:0);
    }
}
static void appendPNG(NSMutableData *out,const uint8_t *raw,int w,int h,int pitch){
    size_t line=1+3*w;
    NSMutableData *scan=[NSMutableData dataWithLength:line*h];
    uint8_t *dst=scan.mutableBytes;
    for(int y=0;y<h;y++)rowRGB(dst+y*line,raw+(size_t)y*pitch,w);
    uLongf size=compressBound(scan.length);
    NSMutableData *packed=[NSMutableData dataWithLength:size];
    if(compress2(packed.mutableBytes,&size,scan.bytes,scan.length,Z_BEST_SPEED)!=Z_OK)return;
    const uint8_t sig[]={137,80,78,71,13,10,26,10};
    [out appendBytes:sig length:8];
    uint8_t header[]={0,0,w>>8,w&255,0,0,h>>8,h&255,8,2,0,0,0};
    chunk(out,"IHDR",header,13);
    uint8_t intent=0;chunk(out,"sRGB",&intent,1);
    chunk(out,"IDAT",packed.bytes,(uint32_t)size);chunk(out,"IEND",NULL,0);
}
enum { tile=64 };
// Wire format: "RGB1", sequence, width, height, tile count, then pairs
// of 16-bit x/y coordinates and one lossless PNG. Zero tiles means a full image.
static NSData *packRGB(const uint8_t *p,int w,int h,int pitch,uint32_t sequence,const int *ids,int n,BOOL full){
    int cols=(w+tile-1)/tile;
    NSMutableData *out=[NSMutableData dataWithCapacity:32768];
    [out appendBytes:"RGB1" length:4];word(out,sequence);word(out,w);word(out,h);word(out,full?0:n);
    if(full){appendPNG(out,p,w,h,pitch);return out;}
    int stride=MIN(32,n)*tile,lines=((n+31)/32)*tile;
    NSMutableData *atlas=[NSMutableData dataWithLength:(size_t)stride*lines*4];
    for(int k=0;k<n;k++){
        int x=ids[k]%cols*tile,y=ids[k]/cols*tile,dx=MIN(tile,w-x),dy=MIN(tile,h-y);
        word(out,((uint32_t)x<<16)|y);
        int u=k%32*tile,v=k/32*tile;
        uint8_t *dst=(uint8_t*)atlas.mutableBytes+4*(v*stride+u);
        for(int j=0;j<dy;j++)memcpy(dst+j*stride*4,p+pitch*(y+j)+4*x,4*dx);
    }
    appendPNG(out,atlas.bytes,stride,lines,4*stride);return out;
}

static NSData *differenceLimited(Raster *src,Raster *prev,uint32_t sequence,int limit){
    int w=src.width,h=src.height,cols=(w+tile-1)/tile,rows=(h+tile-1)/tile;
    const uint8_t *p=src.pixels.bytes,*before=prev.pixels.bytes;
    int ids[4096],n=0;
    BOOL full=!before||prev.width!=w||prev.height!=h;
    if(!full){
        for(int y=0;y<h;y+=tile){
            int dy=MIN(tile,h-y);
            if(!memcmp(before+4*w*y,p+4*w*y,(size_t)dy*4*w))continue;
            for(int x=0;x<w;x+=tile){
                int dx=MIN(tile,w-x);
                for(int j=0;j<dy;j++){
                    int pos=((y+j)*w+x)*4;
                    if(memcmp(before+pos,p+pos,dx*4)){ids[n++]=y/tile*cols+x/tile;if(limit&&n>limit)return [NSData data];break;}
                }
            }
        }
        if(!n)return nil;
        full=n*4>cols*rows*3;
    }
    return packRGB(p,w,h,4*w,sequence,ids,n,full);
}

static NSData *difference(Raster *src,Raster *prev,uint32_t sequence){
    return differenceLimited(src,prev,sequence,0);
}
