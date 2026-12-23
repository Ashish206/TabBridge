#pragma once
// 64 x 64 native tiles, up to 4096 x 4096. A video packet covers the union
// of changes since the last lossless image, even if decoded frames are skipped.
typedef struct {
    uint64_t rows[64];
    int count;
} TBChanges;
static void tbMark(TBChanges *d,int x,int y){
    uint64_t bit=1ULL<<x;
    if(!(d->rows[y]&bit)){d->rows[y]|=bit;d->count++;}
}
static void tbMerge(TBChanges *a,const TBChanges *b){
    for(int j=0;j<64;j++){
        a->count+=__builtin_popcountll(b->rows[j]&~a->rows[j]);
        a->rows[j]|=b->rows[j];
    }
}
static TBChanges tbCompare(const uint8_t *p,size_t pitch,const uint8_t *last,size_t before,int w,int h){
    TBChanges d={0};
    for(int y=0;y<h;y+=64){
        int dy=MIN(64,h-y);
        if(pitch==before&&pitch==w*4&&!memcmp(p+y*pitch,last+y*before,dy*pitch))continue;
        for(int x=0;x<w;x+=64){
            size_t n=4*MIN(64,w-x);
            for(int j=y;j<y+dy;j++){
                if(memcmp(p+pitch*j+4*x,last+before*j+4*x,n)){tbMark(&d,x/64,y/64);break;}
            }
        }
    }
    return d;
}
static TBChanges tbChangedPixels(CVPixelBufferRef img,CVPixelBufferRef prev){
    int w=(int)CVPixelBufferGetWidth(img),h=(int)CVPixelBufferGetHeight(img);
    TBChanges changes={0};
    if(prev&&CVPixelBufferGetWidth(prev)==w&&CVPixelBufferGetHeight(prev)==h&&
       !CVPixelBufferLockBaseAddress(img,kCVPixelBufferLock_ReadOnly)){
        if(!CVPixelBufferLockBaseAddress(prev,kCVPixelBufferLock_ReadOnly)){
            changes=tbCompare(CVPixelBufferGetBaseAddress(img),CVPixelBufferGetBytesPerRow(img),
                CVPixelBufferGetBaseAddress(prev),CVPixelBufferGetBytesPerRow(prev),w,h);
            CVPixelBufferUnlockBaseAddress(prev,kCVPixelBufferLock_ReadOnly);
            CVPixelBufferUnlockBaseAddress(img,kCVPixelBufferLock_ReadOnly);
            return changes;
        }
        CVPixelBufferUnlockBaseAddress(img,kCVPixelBufferLock_ReadOnly);
    }
    for(int y=0;y<h;y+=64)for(int x=0;x<w;x+=64)tbMark(&changes,x/64,y/64);
    return changes;
}
// Encode only the desktop area needed for tiles that have changed.
// A fixed-size crop avoids resampling moving text. When it no longer
// contains all changed pixels we switch to a scaled view of the desktop.
typedef struct {int x,y;BOOL native;} TBWindow;
static TBWindow tbWindow(const TBChanges *d,int w,int h,int vw,int vh,TBWindow old){
    int l=w,r=0,t=h,b=0;
    for(int j=0;j<64;j++){
        uint64_t row=d->rows[j];if(!row)continue;
        l=MIN(l,__builtin_ctzll(row)*64);r=MAX(r,(64-__builtin_clzll(row))*64);
        t=MIN(t,j*64);b=(j+1)*64;
    }
    r=MIN(w,r);b=MIN(h,b);
    if(!d->count||r-l>vw||b-t>vh||vw>w||vh>h)return (TBWindow){0};
    if(old.native&&old.x<=l&&old.x+vw>=r&&old.y<=t&&old.y+vh>=b)return old;
    int x=MIN(w-vw,MAX(0,(l+r-vw)/2)),y=MIN(h-vh,MAX(0,(t+b-vh)/2));
    return (TBWindow){x&~1,y&~1,YES};
}
// Fixed-length bit mask with a native crop origin or a full-frame sentinel.
static NSData *tbMask(const TBChanges *d,TBWindow source,int w,int h){
    int stride=(w+511)/512;
    NSMutableData *mask=[NSMutableData dataWithLength:4+stride*((h+63)/64)];
    uint8_t *p=mask.mutableBytes;
    uint32_t origin=htonl(source.native?(((unsigned)source.x<<16)|source.y):UINT32_MAX);
    memcpy(p,&origin,4);
    for(int j=0;j<(h+63)/64;j++)for(int k=0;k<stride;k++)p[4+j*stride+k]=(uint8_t)(d->rows[j]>>(8*k));
    return mask;
}
static NSData *tbLossless(CVPixelBufferRef image,const TBChanges *d,unsigned seq){
    if(CVPixelBufferLockBaseAddress(image,kCVPixelBufferLock_ReadOnly))return nil;
    int w=(int)CVPixelBufferGetWidth(image),h=(int)CVPixelBufferGetHeight(image);
    int cols=(w+63)/64,rows=(h+63)/64,n=0,ids[4096];
    for(int y=0;y<rows;y++)for(int x=0;x<cols;x++)if(d->rows[y]&(1ULL<<x))ids[n++]=y*cols+x;
    NSData *packet=packRGB(CVPixelBufferGetBaseAddress(image),w,h,(int)CVPixelBufferGetBytesPerRow(image),seq,ids,n,n*4>cols*rows*3);
    CVPixelBufferUnlockBaseAddress(image,kCVPixelBufferLock_ReadOnly);
    // This patch can supersede pending video because it covers the entire
    // affected region. RGB1 (ordinary incremental tiles) stays sequential.
    if(packet.length>=20)((uint8_t *)[(NSMutableData *)packet mutableBytes])[3]='2';
    return packet;
}

// ScreenCaptureKit supplies pixel rectangles for redrawn or moved areas.
// Use them during continuous motion, retaining every change between frames.
static TBChanges tbRegions(NSArray *rectangles,int w,int h){
    TBChanges out={0};
    if([rectangles isKindOfClass:NSArray.class]){
        for(id item in rectangles){
            if(![item isKindOfClass:NSValue.class]||strcmp([item objCType],@encode(CGRect)))continue;
            CGRect b=CGRectIntersection([item rectValue],CGRectMake(0,0,w,h));
            if(CGRectIsEmpty(b)||CGRectIsNull(b))continue;
            int x0=(int)floor(CGRectGetMinX(b))/64,y0=(int)floor(CGRectGetMinY(b))/64;
            int x1=MIN(64,(int)ceil(CGRectGetMaxX(b)/64)),y1=MIN(64,(int)ceil(CGRectGetMaxY(b)/64));
            for(int y=y0;y<y1;y++)for(int x=x0;x<x1;x++)tbMark(&out,x,y);
        }
    }
    return out;
}

// AVC2 uses one byte per 4x4 cell. 255 means byte-identical to the last
// exact desktop, 0 selects the new video, 1...254 carry an exact neutral
// value (0...253). No receiver-side estimate of similarity is involved.
static uint8_t tbCell(const uint8_t *p,size_t ps,const uint8_t *base,size_t bs,int nx,int ny){
    uint32_t first;memcpy(&first,p,4);
    if(nx==4&&ny==4){
        uint32x4_t same=vdupq_n_u32(0),flat=same,level=vdupq_n_u32(first);
        for(int i=0;i<4;i++){
            uint32x4_t a=vreinterpretq_u32_u8(vld1q_u8(p+i*ps));
            uint32x4_t b=vreinterpretq_u32_u8(vld1q_u8(base+i*bs));
            same=vorrq_u32(same,veorq_u32(a,b));
            flat=vorrq_u32(flat,veorq_u32(a,level));
        }
        if(!vmaxvq_u32(same))return 255;
        if(vmaxvq_u32(flat))return 0;
    }else{
        BOOL same=YES,flat=YES;
        for(int i=0;i<ny;i++){
            if(memcmp(p+i*ps,base+i*bs,4*nx))same=NO;
            for(int j=0;j<nx;j++)if(memcmp(p+i*ps+4*j,&first,4))flat=NO;
        }
        if(same)return 255;
        if(!flat)return 0;
    }
    return p[0]==p[1]&&p[1]==p[2]&&p[0]<254?p[0]+1:0;
}
static NSData *tbVerifiedCells(CVPixelBufferRef image,CVPixelBufferRef base,const TBChanges *d){
    if(!image||!base||!d->count)return nil;
    int w=(int)CVPixelBufferGetWidth(image),h=(int)CVPixelBufferGetHeight(image);
    if(w<1||h<1||w>4096||h>4096||CVPixelBufferGetWidth(base)!=w||CVPixelBufferGetHeight(base)!=h||
       CVPixelBufferGetPixelFormatType(image)!=kCVPixelFormatType_32BGRA||
       CVPixelBufferGetPixelFormatType(base)!=kCVPixelFormatType_32BGRA)return nil;
    if(CVPixelBufferLockBaseAddress(image,kCVPixelBufferLock_ReadOnly))return nil;
    if(CVPixelBufferLockBaseAddress(base,kCVPixelBufferLock_ReadOnly)){
        CVPixelBufferUnlockBaseAddress(image,kCVPixelBufferLock_ReadOnly);return nil;
    }
    const uint8_t *p=CVPixelBufferGetBaseAddress(image),*b=CVPixelBufferGetBaseAddress(base);
    size_t ps=CVPixelBufferGetBytesPerRow(image),bs=CVPixelBufferGetBytesPerRow(base);
    int cols=(w+3)/4;
    NSMutableData *raw=[NSMutableData dataWithLength:cols*((h+3)/4)];
    uint8_t *out=raw.mutableBytes;
    for(int j=0;j<(h+63)/64;j++){
        for(uint64_t bits=d->rows[j];bits;bits&=bits-1){
            int x0=__builtin_ctzll(bits)*64,y0=j*64;
            for(int y=y0;y<MIN(y0+64,h);y+=4)for(int x=x0;x<MIN(x0+64,w);x+=4){
                out[(y/4)*cols+x/4]=tbCell(p+y*ps+4*x,ps,b+y*bs+4*x,bs,MIN(4,w-x),MIN(4,h-y));
            }
        }
    }
    CVPixelBufferUnlockBaseAddress(base,kCVPixelBufferLock_ReadOnly);
    CVPixelBufferUnlockBaseAddress(image,kCVPixelBufferLock_ReadOnly);
    // Skip expensive metadata for noisy scenes. Without a map the client
    // always paints the current frame; it never reuses the preceding map.
    uLongf n=MIN(32768UL,compressBound(raw.length));
    NSMutableData *z=[NSMutableData dataWithLength:n];
    if(compress2(z.mutableBytes,&n,raw.bytes,raw.length,Z_BEST_SPEED)!=Z_OK)return nil;
    z.length=n;return z;
}

// A complete RGB3 message contains disjoint horizontal bands of the current
// source, including the revealed background. No previous video is sampled.
// Network order: count, then (x:y, width:height)*, then one zlib RGBA stream.
static NSData *tbPackBands(CVPixelBufferRef image,const TBChanges *dirty,unsigned seq,size_t limit){
    if(!dirty->count||CVPixelBufferGetPixelFormatType(image)!=kCVPixelFormatType_32BGRA)return nil;
    int w=(int)CVPixelBufferGetWidth(image),h=(int)CVPixelBufferGetHeight(image);
    if(w<1||h<1||w>4096||h>4096||w*(int64_t)h>9100000)return nil;
    if(CVPixelBufferLockBaseAddress(image,kCVPixelBufferLock_ReadOnly))return nil;
    uint8_t *src=CVPixelBufferGetBaseAddress(image);
    size_t stride=CVPixelBufferGetBytesPerRow(image);
    NSMutableData *out=[NSMutableData dataWithCapacity:4096];
    [out appendBytes:"RGB3" length:4];word(out,seq);word(out,w);word(out,h);word(out,0);
    size_t cap=MIN((size_t)w*h,(size_t)dirty->count*4096)*4;
    NSMutableData *raw=[NSMutableData dataWithLength:cap];
    unsigned count=0;size_t offset=0;
    for(int j=0;j<(h+63)/64;j++){
        uint64_t row=dirty->rows[j];
        for(int i=0;i<(w+63)/64;){
            if(!(row&(1ULL<<i))){i++;continue;}
            int left=i++*64,y=j*64;
            while(i<(w+63)/64&&(row&(1ULL<<i)))i++;
            int width=MIN(i*64,w)-left,height=MIN(64,h-y);
            word(out,(left<<16)|y);word(out,(width<<16)|height);count++;
            for(int k=0;k<height;k++){
                const uint8_t *p=src+(y+k)*stride+left*4;
                uint8_t *q=(uint8_t*)raw.mutableBytes+offset;
                int x=0;
                for(;x+16<=width;x+=16){
                    uint8x16x4_t v=vld4q_u8(p+4*x);
                    uint8x16_t b=v.val[0];v.val[0]=v.val[2];v.val[2]=b;
                    v.val[3]=vdupq_n_u8(255);vst4q_u8(q+4*x,v);
                }
                for(;x<width;x++){
                    q[4*x]=p[4*x+2];q[4*x+1]=p[4*x+1];q[4*x+2]=p[4*x];q[4*x+3]=255;
                }
                offset+=width*4;
            }
        }
    }
    CVPixelBufferUnlockBaseAddress(image,kCVPixelBufferLock_ReadOnly);
    if(!count||!offset)return nil;
    uint32_t n=htonl(count);memcpy((uint8_t*)out.mutableBytes+16,&n,4);
    NSUInteger header=out.length;
    if(limit<=header)return nil;
    uLongf available=MIN(compressBound(offset),limit-header);
    out.length=header+available;
    if(compress2((uint8_t*)out.mutableBytes+header,&available,raw.bytes,offset,Z_BEST_SPEED)!=Z_OK)return nil;
    out.length=header+available;
    return out;
}

// Limit work BEFORE allocating or reading pixel memory. Stop deflate as soon
// as its write budget is exhausted. Never send the prefix of a band packet.
static NSData *tbInteractiveBands(CVPixelBufferRef image,const TBChanges *d,unsigned seq,int fps,BOOL wifi){
    int limit=wifi?20:fps>60?32:48;
    if(d->count>limit)return nil;
    return tbPackBands(image,d,seq,wifi?16384:32768);
}
static inline NSData *tbExactBands(CVPixelBufferRef im,const TBChanges *d,unsigned seq){
    return tbPackBands(im,d,seq,32UL*1024*1024);
}
