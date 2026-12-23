#import "../Source/MonitorEncoder.h"
// two.h264 is a two-frame 2800×1752 High Profile H.264 reference with no B frames.
static NSData *fromAnnex(NSData *stream, uint8_t kind){
    const uint8_t *p=stream.bytes;
    for(NSUInteger j=0;j+4<stream.length;j++){
        if(p[j]||p[j+1]||p[j+2]!=1||(p[j+3]&31)!=kind)continue;
        NSUInteger end=j+4;
        while(end+3<stream.length&&(p[end]||p[end+1]||p[end+2]!=1))end++;
        if(end+3>=stream.length)end=stream.length;
        while(end>j+3&&p[end-1]==0)end--;
        return [stream subdataWithRange:NSMakeRange(j+3,end-j-3)];
    }
    return nil;
}
int main(void){@autoreleasepool{
    NSData *sample=[NSData dataWithContentsOfFile:@"two.h264"];
    NSData *sps=fromAnnex(sample,7), *pps=fromAnnex(sample,8);
    const uint8_t *params[]={sps.bytes,pps.bytes};size_t lengths[]={sps.length,pps.length};
    CMVideoFormatDescriptionRef fmt=NULL;
    assert(!CMVideoFormatDescriptionCreateFromH264ParameterSets(NULL,2,params,lengths,4,&fmt));
    NSMutableData *result=[NSMutableData data];
    for(int i=0;i<2;i++){
        NSData *slice=fromAnnex(sample,!i?5:1);
        uint32_t length=CFSwapInt32HostToBig((uint32_t)slice.length);
        NSMutableData *avc=[NSMutableData dataWithBytes:&length length:4];
        [avc appendData:slice];
        CMBlockBufferRef block=NULL;
        assert(!CMBlockBufferCreateWithMemoryBlock(NULL,avc.mutableBytes,avc.length,kCFAllocatorNull,NULL,0,avc.length,0,&block));
        CMSampleBufferRef buffer=NULL;
        size_t bytes=avc.length;
        assert(!CMSampleBufferCreateReady(NULL,block,fmt,1,0,NULL,1,&bytes,&buffer));
        BOOL key=NO;
        NSData *unit=TBAnnexUnit(buffer,&key);
        assert(unit&&key==!i);
        [result appendData:unit];
        CFRelease(buffer);CFRelease(block);
    }
    CFRelease(fmt);
    assert([result writeToFile:@"roundtrip.h264" atomically:NO]);
}return 0;}
