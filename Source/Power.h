#pragma once
#import <IOKit/ps/IOPowerSources.h>
#import <IOKit/ps/IOPSKeys.h>
#import <IOKit/pwr_mgt/IOPMLib.h>

static BOOL tbAC(void){
    CFTypeRef info=IOPSCopyPowerSourcesInfo();
    if(!info)return NO;
    CFStringRef power=IOPSGetProvidingPowerSourceType(info);
    BOOL plugged=power&&CFEqual(power,CFSTR(kIOPSACPowerValue));
    CFRelease(info);return plugged;
}
// Move the desktop origin without changing the relative placement of other
// displays. ForSession changes never overwrite the user's saved layout.
static BOOL tbMakePrimary(CGDirectDisplayID target){
    if(!target||!CGDisplayIsActive(target)||CGDisplayIsInMirrorSet(target))return NO;
    if(CGMainDisplayID()==target)return YES;
    CGDirectDisplayID ids[32];uint32_t count=0;
    if(CGGetActiveDisplayList(32,ids,&count)||!count)return NO;
    CGPoint origin=CGDisplayBounds(target).origin;
    CGDisplayConfigRef config=NULL;
    if(CGBeginDisplayConfiguration(&config))return NO;
    for(uint32_t k=0;k<count;k++){
        if(ids[k]==target||CGDisplayMirrorsDisplay(ids[k]))continue;
        CGPoint p=CGDisplayBounds(ids[k]).origin;
        if(CGConfigureDisplayOrigin(config,ids[k],(int)lround(p.x-origin.x),(int)lround(p.y-origin.y))){
            CGCancelDisplayConfiguration(config);return NO;
        }
    }
    if(CGConfigureDisplayOrigin(config,target,0,0)){
        CGCancelDisplayConfiguration(config);return NO;
    }
    return CGCompleteDisplayConfiguration(config,kCGConfigureForSession)==kCGErrorSuccess;
}
// Read the hardware lid state. An unavailable sensor is treated as open.
static BOOL tbClosed(void){
    io_service_t root=IOServiceGetMatchingService(kIOMainPortDefault,IOServiceMatching("IOPMrootDomain"));
    if(!root)return NO;
    CFTypeRef state=IORegistryEntryCreateCFProperty(root,CFSTR("AppleClamshellState"),NULL,0);
    IOObjectRelease(root);
    BOOL closed=state&&CFEqual(state,kCFBooleanTrue);
    if(state)CFRelease(state);return closed;
}
#import "DisplayRole.h"
