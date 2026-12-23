// Load the packaged CFPlugIn via its advertised UUID without installing it.
#include <CoreAudio/AudioServerPlugIn.h>
#include <CoreFoundation/CFPlugInCOM.h>
#include <assert.h>
#include <stdio.h>
#include <string.h>
int main(int argc,char **argv){
    assert(argc==2);
    CFURLRef path=CFURLCreateFromFileSystemRepresentation(NULL,(const UInt8*)argv[1],strlen(argv[1]),true);
    CFPlugInRef plugin=CFPlugInCreate(NULL,path);assert(plugin);
    CFArrayRef factories=CFPlugInFindFactoriesForPlugInTypeInPlugIn(kAudioServerPlugInTypeUUID,plugin);
    assert(factories&&CFArrayGetCount(factories)==1);
    IUnknownVTbl **base=CFPlugInInstanceCreate(NULL,CFArrayGetValueAtIndex(factories,0),kAudioServerPlugInTypeUUID);
    assert(base);
    AudioServerPlugInDriverRef r=NULL;
    assert(!(*base)->QueryInterface(base,CFUUIDGetUUIDBytes(kAudioServerPlugInDriverInterfaceUUID),(void**)&r));
    assert(r&&*r);
    AudioServerPlugInHostInterface host={0};AudioServerPlugInHostInterface *hp=&host;
    assert(!(*r)->Initialize(r,hp));
    AudioObjectPropertyAddress a={kAudioPlugInPropertyDeviceList,kAudioObjectPropertyScopeGlobal,0};
    UInt32 n=0;AudioObjectID ids[2];assert(!(*r)->GetPropertyData(r,1,0,&a,0,NULL,sizeof ids,&n,ids)&&n==sizeof ids);
    for(int k=0;k<2;k++){
        a.mSelector=kAudioDevicePropertyDeviceUID;
        CFStringRef uid=NULL;assert(!(*r)->GetPropertyData(r,ids[k],0,&a,0,NULL,sizeof uid,&n,&uid)&&uid);
        a.mSelector=kAudioPlugInPropertyTranslateUIDToDevice;
        AudioObjectID id=0;assert(!(*r)->GetPropertyData(r,1,0,&a,sizeof uid,&uid,sizeof id,&n,&id)&&id==ids[k]);
        CFRelease(uid);
    }
    (*r)->Release(r);(*base)->Release(base);
    CFRelease(factories);CFRelease(plugin);CFRelease(path);
    puts("Driver bundle factory, COM interface and device lookup passed.");
}
