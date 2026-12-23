// Fixed-format Core Audio plug-in. No networking, disk access, or kernel code.
// The public device is a sink for the Mac's output (read by a device tap in
// the app) and a microphone input. The hidden output feeds only that input.
#include <CoreAudio/AudioServerPlugIn.h>
#include <CoreFoundation/CFPlugInCOM.h>
#include <mach/mach_time.h>
#include <os/lock.h>
#include <stdatomic.h>
#include <string.h>
typedef AudioServerPlugInDriverRef Ref;
typedef AudioObjectID ID;
typedef const AudioObjectPropertyAddress *Addr;
enum { Plugin=1, Public=2, Feed=3, Input=4, Output=5, Source=6, Period=512, Capacity=4096 };
static AudioServerPlugInDriverInterface methods, *vtable=&methods;
static atomic_uint refs=1,running[4];
static double ticks;
static UInt64 epoch;
static os_unfair_lock mutex=OS_UNFAIR_LOCK_INIT;
static float fifo[Capacity][2];
static unsigned first,available;
static const AudioStreamBasicDescription format={48000,kAudioFormatLinearPCM,kAudioFormatFlagsNativeFloatPacked,8,1,8,2,32,0};
static CFStringRef uid(ID d){return d==Public?CFSTR("local.tabbridge.audio"):CFSTR("local.tabbridge.feed");}
__attribute__((visibility("default"))) void *TabBridgeFactory(CFAllocatorRef a,CFUUIDRef t){
    return t&&CFEqual(t,kAudioServerPlugInTypeUUID)?&vtable:NULL;
}
static ULONG retain(void *p){return ++refs;}
static ULONG release(void *p){unsigned r=refs;while(r>1&&!atomic_compare_exchange_weak(&refs,&r,r-1)){}return r>1?r-1:1;}
static HRESULT query(void *p,REFIID u,LPVOID *out){
    if(!out)return E_POINTER;
    *out=NULL;CFUUIDRef t=CFUUIDCreateFromUUIDBytes(NULL,u);
    if(!t)return E_NOINTERFACE;
    if(CFEqual(t,IUnknownUUID)||CFEqual(t,kAudioServerPlugInDriverInterfaceUUID)){*out=&vtable;retain(p);}
    CFRelease(t);return *out?S_OK:E_NOINTERFACE;
}
static OSStatus initialize(Ref r,AudioServerPlugInHostRef host){
    mach_timebase_info_data_t t;mach_timebase_info(&t);
    ticks=1e9*t.denom/t.numer/48000.;epoch=mach_absolute_time();return 0;
}
static OSStatus create(Ref r,CFDictionaryRef d,const AudioServerPlugInClientInfo *c,ID *o){return kAudioHardwareUnsupportedOperationError;}
static OSStatus destroy(Ref r,ID d){return kAudioHardwareUnsupportedOperationError;}
static OSStatus client(Ref r,ID d,const AudioServerPlugInClientInfo *c){return d==Public||d==Feed?0:kAudioHardwareBadObjectError;}
static OSStatus change(Ref r,ID d,UInt64 action,void *info){return client(r,d,NULL);}
static OSStatus prop(ID d,Addr a,UInt32 qlen,const void *q,UInt32 len,UInt32 *size,void *out){
    if(!a||!size||d<Plugin||d>Source)return kAudioHardwareBadObjectError;
    *size=0;
    Boolean dev=d==Feed||d==Public,stream=d>=Input;
    Boolean input=a->mScope!=kAudioObjectPropertyScopeOutput,output=a->mScope!=kAudioObjectPropertyScopeInput;
    UInt32 n=0,objects[2],number=0;CFStringRef str=NULL;Float64 hz=48000;
    AudioValueRange rate={48000,48000};AudioStreamRangedDescription ranged={format,rate};
    const void *src=&number;UInt32 bytes=sizeof number;
    switch(a->mSelector){
        case kAudioObjectPropertyBaseClass:number=kAudioObjectClassID;break;
        case kAudioObjectPropertyClass:number=dev?kAudioDeviceClassID:stream?kAudioStreamClassID:kAudioPlugInClassID;break;
        case kAudioObjectPropertyOwner:number=dev?Plugin:stream?(d==Source?Feed:Public):0;break;
        case kAudioObjectPropertyManufacturer:str=CFSTR("TabBridge");break;
        case kAudioObjectPropertyName:str=d==Feed||d==Source?CFSTR("TabBridge Mic Feed"):d==Input?CFSTR("Tablet microphone"):d==Output?CFSTR("Tablet speakers"):CFSTR("TabBridge");break;
        case kAudioObjectPropertyOwnedObjects:
        case kAudioDevicePropertyStreams:
        case kAudioPlugInPropertyDeviceList:
            if((a->mSelector==kAudioDevicePropertyStreams&&!dev)||(a->mSelector==kAudioPlugInPropertyDeviceList&&d!=Plugin))goto unknown;
            if(d==Plugin){objects[n++]=Public;objects[n++]=Feed;}
            if(d==Public&&input)objects[n++]=Input;
            if(dev&&output)objects[n++]=d==Public?Output:Source;
            bytes=n*sizeof(ID);src=objects;
            if(out&&len<bytes)bytes=(len/sizeof(ID))*sizeof(ID);
            break;
        default:
        if(d==Plugin)switch(a->mSelector){
            case kAudioPlugInPropertyResourceBundle:str=CFSTR("");break;
            case kAudioPlugInPropertyTranslateUIDToDevice:
                if(q&&qlen==sizeof(CFStringRef)){
                    CFStringRef name=*(CFStringRef const*)q;
                    if(name)number=CFEqual(name,uid(Public))?Public:CFEqual(name,uid(Feed))?Feed:0;
                }break;
            default:goto unknown;
        }else if(dev)switch(a->mSelector){
            case kAudioDevicePropertyDeviceUID:case kAudioDevicePropertyModelUID:str=uid(d);break;
            case kAudioDevicePropertyTransportType:number=kAudioDeviceTransportTypeVirtual;break;
            case kAudioDevicePropertyRelatedDevices:number=d;break;
            case kAudioDevicePropertyDeviceIsAlive:case kAudioDevicePropertyClockIsStable:number=1;break;
            case kAudioDevicePropertyDeviceIsRunning:number=running[d]>0;break;
            case kAudioDevicePropertyDeviceCanBeDefaultDevice:case kAudioDevicePropertyDeviceCanBeDefaultSystemDevice:number=d==Public;break;
            case kAudioDevicePropertyIsHidden:number=d==Feed;break;
            case kAudioDevicePropertyClockDomain:case kAudioDevicePropertyLatency:case kAudioDevicePropertySafetyOffset:number=0;break;
            case kAudioDevicePropertyZeroTimeStampPeriod:number=Period;break;
            case kAudioObjectPropertyControlList:bytes=0;break;
            case kAudioDevicePropertyNominalSampleRate:src=&hz;bytes=sizeof hz;break;
            case kAudioDevicePropertyAvailableNominalSampleRates:src=&rate;bytes=sizeof rate;break;
            default:goto unknown;
        }else switch(a->mSelector){
            case kAudioStreamPropertyIsActive:case kAudioStreamPropertyStartingChannel:number=1;break;
            case kAudioStreamPropertyDirection:number=d==Input;break;
            case kAudioStreamPropertyTerminalType:number=d==Input?kAudioStreamTerminalTypeMicrophone:kAudioStreamTerminalTypeSpeaker;break;
            case kAudioStreamPropertyLatency:number=0;break;
            case kAudioStreamPropertyVirtualFormat:case kAudioStreamPropertyPhysicalFormat:src=&format;bytes=sizeof format;break;
            case kAudioStreamPropertyAvailableVirtualFormats:case kAudioStreamPropertyAvailablePhysicalFormats:src=&ranged;bytes=sizeof ranged;break;
            default:goto unknown;
        }
    }
    if(str){src=&str;bytes=sizeof str;}
    if(out){
        if(len<bytes)return kAudioHardwareBadPropertySizeError;
        if(str)CFRetain(str);
        if(bytes)memcpy(out,src,bytes);
    }
    *size=bytes;return 0;
unknown:return kAudioHardwareUnknownPropertyError;
}
static Boolean has(Ref r,ID d,pid_t p,Addr a){UInt32 n;return !prop(d,a,0,NULL,0,&n,NULL);}
static OSStatus settable(Ref r,ID d,pid_t p,Addr a,Boolean *b){
    if(!has(r,d,p,a))return kAudioHardwareUnknownPropertyError;
    *b=false;return 0;
}
static OSStatus sizeOf(Ref r,ID d,pid_t p,Addr a,UInt32 sz,const void *q,UInt32 *n){return prop(d,a,sz,q,0,n,NULL);}
static OSStatus get(Ref r,ID d,pid_t p,Addr a,UInt32 sz,const void *q,UInt32 cap,UInt32 *n,void *out){return prop(d,a,sz,q,cap,n,out);}
static OSStatus set(Ref r,ID d,pid_t p,Addr a,UInt32 sz,const void *q,UInt32 len,const void *in){
    if(!a||!in)return kAudioHardwareIllegalOperationError;
    if(a->mSelector==kAudioDevicePropertyNominalSampleRate&&len==sizeof(double)&&*(const double*)in==48000)return 0;
    if((a->mSelector==kAudioStreamPropertyPhysicalFormat||a->mSelector==kAudioStreamPropertyVirtualFormat)&&len==sizeof format&&!memcmp(in,&format,len))return 0;
    return kAudioHardwareUnsupportedOperationError;
}
static OSStatus start(Ref r,ID d,UInt32 c){
    if(client(r,d,NULL))return kAudioHardwareBadObjectError;
    os_unfair_lock_lock(&mutex);if(running[d]++==0)first=available=0;os_unfair_lock_unlock(&mutex);
    return 0;
}
static OSStatus stop(Ref r,ID d,UInt32 c){
    if(client(r,d,NULL))return kAudioHardwareBadObjectError;
    os_unfair_lock_lock(&mutex);
    if(running[d]&&--running[d]==0){first=available=0;memset(fifo,0,sizeof fifo);}
    os_unfair_lock_unlock(&mutex);return 0;
}
static OSStatus zero(Ref r,ID d,UInt32 c,Float64 *sample,UInt64 *host,UInt64 *seed){
    *sample=(UInt64)((mach_absolute_time()-epoch)/(ticks*Period))*Period;
    *host=epoch+(UInt64)(*sample*ticks);*seed=1;return 0;
}
static OSStatus will(Ref r,ID d,UInt32 c,UInt32 op,Boolean *yes,Boolean *inPlace){
    *yes=(op==kAudioServerPlugInIOOperationWriteMix||(op==kAudioServerPlugInIOOperationReadInput&&d==Public));
    *inPlace=true;return 0;
}
typedef const AudioServerPlugInIOCycleInfo *Cycle;
static OSStatus edge(Ref r,ID d,UInt32 c,UInt32 op,UInt32 frames,Cycle cycle){return 0;}
static OSStatus process(Ref r,ID d,ID s,UInt32 c,UInt32 op,UInt32 frames,Cycle cycle,void *buffer,void *aux){
    if(!buffer)return kAudioHardwareIllegalOperationError;
    Boolean read=d==Public&&s==Input&&op==kAudioServerPlugInIOOperationReadInput;
    if(read)memset(buffer,0,(size_t)frames*8);
    else if(d!=Feed||s!=Source||op!=kAudioServerPlugInIOOperationWriteMix)return 0;
    if(!os_unfair_lock_trylock(&mutex))return 0;
    if(running[Feed]&&running[Public]){
        float (*audio)[2]=buffer;
        if(read){
            for(unsigned i=0;i<frames&&available;i++){
                memcpy(audio[i],fifo[first],8);first=(first+1)%Capacity;available--;
            }
        }else{
            for(unsigned i=frames>Capacity?frames-Capacity:0;i<frames;i++){
                memcpy(fifo[(first+available)%Capacity],audio[i],8);
                if(available==Capacity)first=(first+1)%Capacity;else available++;
            }
        }
    }
    os_unfair_lock_unlock(&mutex);return 0;
}
static AudioServerPlugInDriverInterface methods={
    NULL,query,retain,release,initialize,create,destroy,client,client,change,change,
    has,settable,sizeOf,get,set,start,stop,zero,will,edge,process,edge
};
