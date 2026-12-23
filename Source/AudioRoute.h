#pragma once
#import <CoreAudio/CoreAudio.h>
#import <os/lock.h>
#define TBOut kAudioHardwarePropertyDefaultOutputDevice
#define TBIn kAudioHardwarePropertyDefaultInputDevice
static AudioObjectPropertyAddress tbProp(UInt32 key){
    return (AudioObjectPropertyAddress){key,kAudioObjectPropertyScopeGlobal,kAudioObjectPropertyElementMain};
}
static AudioDeviceID tbAudioID(CFStringRef uid){
    AudioObjectPropertyAddress a=tbProp(kAudioHardwarePropertyTranslateUIDToDevice);
    AudioDeviceID d=0;UInt32 n=sizeof d;
    return AudioObjectGetPropertyData(kAudioObjectSystemObject,&a,sizeof uid,&uid,&n,&d)?0:d;
}
static AudioDeviceID tbTablet(void){return tbAudioID(CFSTR("local.tabbridge.audio"));}
static AudioDeviceID tbDefault(UInt32 key){
    AudioObjectPropertyAddress a=tbProp(key);AudioDeviceID d=0;UInt32 n=sizeof d;
    return AudioObjectGetPropertyData(kAudioObjectSystemObject,&a,0,NULL,&n,&d)?0:d;
}
static BOOL tbSelect(UInt32 key,AudioDeviceID d){
    AudioObjectPropertyAddress a=tbProp(key);
    return d&&!AudioObjectSetPropertyData(kAudioObjectSystemObject,&a,0,NULL,sizeof d,&d);
}
static void tbRestore(UInt32 key,AudioDeviceID previous){
    AudioDeviceID tablet=tbTablet();
    if(!tablet||tbDefault(key)!=tablet)return;
    if(previous&&previous!=tablet&&tbSelect(key,previous))return;
    AudioObjectPropertyAddress a=tbProp(kAudioHardwarePropertyDevices);
    UInt32 n=0;
    if(AudioObjectGetPropertyDataSize(kAudioObjectSystemObject,&a,0,NULL,&n)||!n)return;
    NSMutableData *list=[NSMutableData dataWithLength:n];
    if(AudioObjectGetPropertyData(kAudioObjectSystemObject,&a,0,NULL,&n,list.mutableBytes))return;
    for(unsigned i=0;i<n/sizeof(AudioDeviceID);i++){
        AudioDeviceID dev=((AudioDeviceID*)list.bytes)[i];
        UInt32 transport=0,sz=sizeof transport;
        a=tbProp(kAudioDevicePropertyTransportType);
        if(AudioObjectGetPropertyData(dev,&a,0,NULL,&sz,&transport)||transport!=kAudioDeviceTransportTypeBuiltIn)continue;
        a=tbProp(kAudioDevicePropertyStreams);a.mScope=key==TBIn?kAudioObjectPropertyScopeInput:kAudioObjectPropertyScopeOutput;
        if(!AudioObjectGetPropertyDataSize(dev,&a,0,NULL,&sz)&&sz&&tbSelect(key,dev))return;
    }
}
// Mono PCM16 from the viewer. Small bounded queue, stereo float output for HAL.
enum { MicCapacity=3840,MicPacket=480 };
typedef struct {
    os_unfair_lock lock;
    UInt32 first,count;
    int16_t pcm[MicCapacity];
} TBMicBuffer;
static void tbMicPush(TBMicBuffer *b,const int16_t *samples){
    os_unfair_lock_lock(&b->lock);
    for(int i=0;i<MicPacket;i++){
        b->pcm[(b->first+b->count)%MicCapacity]=samples[i];
        if(b->count==MicCapacity)b->first=(b->first+1)%MicCapacity;else b->count++;
    }
    os_unfair_lock_unlock(&b->lock);
}
static void tbMicRender(TBMicBuffer *b,AudioBufferList *out){
    if(!out)return;
    UInt32 frames=UINT32_MAX;
    for(UInt32 i=0;i<out->mNumberBuffers;i++){
        AudioBuffer *buf=&out->mBuffers[i];
        if(!buf->mData||!buf->mNumberChannels)continue;
        memset(buf->mData,0,buf->mDataByteSize);
        frames=MIN(frames,buf->mDataByteSize/4/buf->mNumberChannels);
    }
    if(frames==UINT32_MAX||!os_unfair_lock_trylock(&b->lock))return;
    for(UInt32 f=0;f<frames&&b->count;f++){
        float sample=b->pcm[b->first]/32768.f;b->first=(b->first+1)%MicCapacity;b->count--;
        for(UInt32 i=0;i<out->mNumberBuffers;i++){
            AudioBuffer *buf=&out->mBuffers[i];float *dst=buf->mData;
            if(dst)for(UInt32 j=0;j<buf->mNumberChannels;j++)dst[f*buf->mNumberChannels+j]=sample;
        }
    }
    os_unfair_lock_unlock(&b->lock);
}
@interface TBMic:NSObject{
    AudioDeviceID _feed;
    AudioDeviceIOProcID _proc;
    TBMicBuffer _buffer;
}
@property(copy) NSString *failure;
@end
@implementation TBMic
-(BOOL)start{
    _feed=tbAudioID(CFSTR("local.tabbridge.feed"));
    if(!_feed){self.failure=@"Mic feed unavailable. Check the audio driver.";return NO;}
    TBMicBuffer *b=&_buffer;
    OSStatus error=AudioDeviceCreateIOProcIDWithBlock(&_proc,_feed,NULL,^(const AudioTimeStamp *time,const AudioBufferList *in,const AudioTimeStamp *input,AudioBufferList *out,const AudioTimeStamp *output){
        tbMicRender(b,out);
    });
    if(!error)error=AudioDeviceStart(_feed,_proc);
    if(error)self.failure=[NSString stringWithFormat:@"Could not start mic feed (%d).",(int)error];
    return error==noErr;
}
-(void)push:(const int16_t*)pcm{tbMicPush(&_buffer,pcm);}
-(void)stop{
    if(_proc){AudioDeviceStop(_feed,_proc);AudioDeviceDestroyIOProcID(_feed,_proc);_proc=NULL;}
}
-(void)dealloc{[self stop];}
@end
