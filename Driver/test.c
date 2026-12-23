#include "Audio.c"
#include <assert.h>
#include <stdio.h>
int main(void){
    Ref r=TabBridgeFactory(NULL,kAudioServerPlugInTypeUUID);
    assert(r&&*r==&methods);
    mach_timebase_info_data_t t;mach_timebase_info(&t);ticks=1e9*t.denom/t.numer/48000.;epoch=mach_absolute_time();
    UInt32 n,ids[2];AudioObjectPropertyAddress a={kAudioDevicePropertyStreams,kAudioObjectPropertyScopeGlobal,0};
    assert(!get(r,Public,0,&a,0,NULL,8,&n,ids)&&n==8&&ids[0]==Input&&ids[1]==Output);
    a.mScope=kAudioObjectPropertyScopeInput;
    assert(!get(r,Feed,0,&a,0,NULL,8,&n,ids)&&n==0);
    a.mSelector=kAudioDevicePropertyIsHidden;assert(!get(r,Feed,0,&a,0,NULL,8,&n,ids)&&ids[0]==1);
    double s;UInt64 h,seed;zero(r,Public,0,&s,&h,&seed);assert(h<=mach_absolute_time()&&seed==1);
    assert(!start(r,Feed,0)&&!start(r,Public,0));
    float signal[4]={.5,.5,-.25,-.25},result[6]={1,1,1,1,1,1};
    process(r,Feed,Source,0,kAudioServerPlugInIOOperationWriteMix,2,NULL,signal,NULL);
    process(r,Public,Input,0,kAudioServerPlugInIOOperationReadInput,3,NULL,result,NULL);
    assert(!memcmp(result,signal,16)&&!result[4]&&!result[5]);
    for(int i=0;i<3000;i++)process(r,Feed,Source,0,kAudioServerPlugInIOOperationWriteMix,2,NULL,signal,NULL);
    assert(available==Capacity);stop(r,Feed,0);
    process(r,Public,Input,0,kAudioServerPlugInIOOperationReadInput,3,NULL,result,NULL);
    for(int i=0;i<6;i++)assert(result[i]==0);
    puts("HAL properties, clock, microphone FIFO, overflow and stop silence passed.");
}
