#pragma once
#import <CoreAudio/CoreAudio.h>
#import <CoreAudio/CATapDescription.h>
#import <CoreAudio/AudioHardwareTapping.h>
#import <os/lock.h>

// Signed 16-bit interleaved stereo. The audio callback never blocks on I/O,
// allocation, the UI or the video encoder. Bound and discard stale samples.
enum { TBChunkFrames=2048, TBSlots=6 };
typedef struct {
    uint32_t bytes;
    int16_t samples[2*TBChunkFrames];
} TBPCM;
typedef struct {
    os_unfair_lock lock;
    unsigned head,count;
    TBPCM packets[TBSlots];
} TBQueue;
static int16_t tbSample(float a){
    return (int16_t)lrintf(fmaxf(-1.f,fminf(1.f,a))*32767.f);
}
static BOOL tbQueueSound(TBQueue *q,const AudioBufferList *list){
    if(!list||!list->mNumberBuffers)return NO;
    const AudioBuffer *left=&list->mBuffers[0];
    const AudioBuffer *right=left->mNumberChannels==1&&list->mNumberBuffers>=2?&list->mBuffers[1]:left;
    const float *l=left->mData,*r=right->mData;
    int ls=left->mNumberChannels,rs=right->mNumberChannels;
    if(!l||!r||!ls||!rs)return NO;
    int total=MIN(left->mDataByteSize/(4*ls),right->mDataByteSize/(4*rs));
    if(!total||!os_unfair_lock_trylock(&q->lock))return NO;
    if(ls>1)r++;
    for(int at=0;at<total;at+=TBChunkFrames){
        unsigned slot=(q->head+q->count)%TBSlots;
        if(q->count==TBSlots)q->head=(q->head+1)%TBSlots;else q->count++;
        TBPCM *packet=&q->packets[slot];
        int n=MIN(TBChunkFrames,total-at);packet->bytes=n*4;
        for(int i=0;i<n;i++){
            packet->samples[i*2]=tbSample(l[(at+i)*ls]);
            packet->samples[i*2+1]=tbSample(r[(at+i)*rs]);
        }
    }
    os_unfair_lock_unlock(&q->lock);return YES;
}
static BOOL tbPopSound(TBQueue *q,TBPCM *packet){
    os_unfair_lock_lock(&q->lock);
    BOOL available=q->count>0;
    if(available){
        TBPCM *next=&q->packets[q->head];memcpy(packet,next,sizeof(uint32_t)+next->bytes);
        q->head=(q->head+1)%TBSlots;q->count--;
    }
    os_unfair_lock_unlock(&q->lock);return available;
}

@interface TBSound:NSObject {
    AudioObjectID _tap,_device;
    AudioDeviceIOProcID _proc;
    TBQueue _queue;
    dispatch_semaphore_t _ready;
    BOOL _running;
}
@property BOOL deviceOnly,excludesSelf;
@property int rate;
@property(copy) NSString *error;
@end
@implementation TBSound
-(void)close{
    if(_running){AudioDeviceStop(_device,_proc);_running=NO;}
    if(_proc){AudioDeviceDestroyIOProcID(_device,_proc);_proc=NULL;}
    if(_device){AudioHardwareDestroyAggregateDevice(_device);_device=0;}
    if(@available(macOS 14.2,*)){
        if(_tap){AudioHardwareDestroyProcessTap(_tap);_tap=0;}
    }
}
-(void)dealloc{[self close];}
-(BOOL)fail:(NSString*)step status:(OSStatus)s{
    self.error=[NSString stringWithFormat:@"%@ (%d)",step,(int)s];[self close];return NO;
}
-(BOOL)prepare{
    if(@available(macOS 14.2,*)){
        // An idle virtual sink does not reliably clock a device-specific
        // process tap. Use the system stereo mix gated by the selected output.
        // Exclude TabBridge itself so the hidden mic feed cannot echo.
        pid_t pid=getpid();AudioObjectID own=0;UInt32 bytes=sizeof own;
        AudioObjectPropertyAddress lookup={kAudioHardwarePropertyTranslatePIDToProcessObject,kAudioObjectPropertyScopeGlobal,kAudioObjectPropertyElementMain};
        AudioObjectGetPropertyData(kAudioObjectSystemObject,&lookup,sizeof pid,&pid,&bytes,&own);
        self.excludesSelf=own!=0;
        CATapDescription *tap=[[CATapDescription alloc]initStereoGlobalTapButExcludeProcesses:own?@[@(own)]:@[]];
        tap.name=@"TabBridge audio";tap.privateTap=YES;tap.UUID=NSUUID.UUID;
        tap.muteBehavior=self.deviceOnly?CATapUnmuted:CATapMutedWhenTapped;
        OSStatus s=AudioHardwareCreateProcessTap(tap,&_tap);
        if(s)return [self fail:@"Audio access" status:s];
        AudioStreamBasicDescription fmt={0};UInt32 size=sizeof fmt;
        AudioObjectPropertyAddress prop={kAudioTapPropertyFormat,kAudioObjectPropertyScopeGlobal,kAudioObjectPropertyElementMain};
        s=AudioObjectGetPropertyData(_tap,&prop,0,NULL,&size,&fmt);
        if(s||fmt.mFormatID!=kAudioFormatLinearPCM||!(fmt.mFormatFlags&kAudioFormatFlagIsFloat)||fmt.mBitsPerChannel!=32)
            return [self fail:@"Audio format" status:s];
        NSDictionary *config=@{ @kAudioAggregateDeviceNameKey:@"TabBridge private sound",
            @kAudioAggregateDeviceUIDKey:NSUUID.UUID.UUIDString,
            @kAudioAggregateDeviceIsPrivateKey:@YES,@kAudioAggregateDeviceIsStackedKey:@NO,
            @kAudioAggregateDeviceTapAutoStartKey:@YES,
            @kAudioAggregateDeviceTapListKey:@[@{@kAudioSubTapUIDKey:tap.UUID.UUIDString,@kAudioSubTapDriftCompensationKey:@YES}]};
        s=AudioHardwareCreateAggregateDevice((__bridge CFDictionaryRef)config,&_device);
        if(s)return [self fail:@"Audio output" status:s];
        prop=(AudioObjectPropertyAddress){kAudioDevicePropertyNominalSampleRate,kAudioObjectPropertyScopeGlobal,kAudioObjectPropertyElementMain};
        Float64 hz=0;size=sizeof hz;
        if(AudioObjectGetPropertyData(_device,&prop,0,NULL,&size,&hz)||!hz)hz=fmt.mSampleRate;
        if(hz<8000||hz>192000)return [self fail:@"Sample rate" status:-1];
        self.rate=(int)lrint(hz);
        _ready=dispatch_semaphore_create(0);
        TBQueue *queue=&_queue;dispatch_semaphore_t ready=_ready;
        s=AudioDeviceCreateIOProcIDWithBlock(&_proc,_device,NULL,^(const AudioTimeStamp *now,const AudioBufferList *input,const AudioTimeStamp *stamp,AudioBufferList *out,const AudioTimeStamp *outStamp){
            if(tbQueueSound(queue,input))dispatch_semaphore_signal(ready);
        });
        if(s)return [self fail:@"Audio connection" status:s];
        return YES;
    }
    self.error=@"Audio needs macOS 14.2+";return NO;
}
-(BOOL)start{
    OSStatus s=AudioDeviceStart(_device,_proc);
    if(s)return [self fail:@"Audio start" status:s];
    _running=YES;return YES;
}
-(BOOL)next:(TBPCM*)packet{
    if(tbPopSound(&_queue,packet)){dispatch_semaphore_wait(_ready,DISPATCH_TIME_NOW);return YES;}
    dispatch_semaphore_wait(_ready,dispatch_time(DISPATCH_TIME_NOW,40*NSEC_PER_MSEC));
    return tbPopSound(&_queue,packet);
}
@end
