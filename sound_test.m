#import <Cocoa/Cocoa.h>
#import "Source/Sound.h"
#import "Source/AudioRoute.h"
#include <assert.h>
int main(){@autoreleasepool{
    TBMicBuffer b={0};int16_t mono[MicPacket]={16384,-8192};
    float stereo[2*MicPacket]={0};AudioBufferList bus={.mNumberBuffers=1,.mBuffers={{2,sizeof stereo,stereo}}};
    tbMicPush(&b,mono);tbMicRender(&b,&bus);assert(stereo[0]==.5f&&stereo[1]==.5f&&stereo[2]==-.25f&&stereo[3]==-.25f&&!b.count);
    tbMicRender(&b,&bus);assert(stereo[0]==0&&stereo[2]==0);
    for(int i=0;i<16;i++)tbMicPush(&b,mono);assert(b.count==MicCapacity);
    puts("Mic channel conversion, underrun silence and backlog bound passed.");
    TBQueue q={0};TBPCM packet;
    float samples[6]={.5f,-.5f,0,1,2,-2};
    AudioBufferList list={.mNumberBuffers=1,.mBuffers={{2,sizeof samples,samples}}};
    assert(tbQueueSound(&q,&list)&&tbPopSound(&q,&packet));
    assert(packet.bytes==12&&packet.samples[0]==16384&&packet.samples[1]==-16384&&packet.samples[2]==0);
    assert(packet.samples[3]==32767&&packet.samples[4]==32767&&packet.samples[5]==-32767);
    assert(!tbPopSound(&q,&packet));
    float l[2]={.125,.625},r[2]={-.25,-.75};
    struct {UInt32 count;AudioBuffer channels[2];} channels={2,{{1,sizeof l,l},{1,sizeof r,r}}};
    assert(tbQueueSound(&q,(const AudioBufferList*)&channels)&&tbPopSound(&q,&packet));
    assert(packet.samples[0]==4096&&packet.samples[1]==-8192&&packet.samples[2]==20479&&packet.samples[3]==-24575);
    for(int i=0;i<20;i++){samples[0]=i/20.f;assert(tbQueueSound(&q,&list));}
    assert(q.count==6&&tbPopSound(&q,&packet)&&packet.samples[0]==tbSample(.7f));
    puts("Stereo PCM, planar and interleaved samples, clipping, silence and late-packet eviction passed.");
}}
