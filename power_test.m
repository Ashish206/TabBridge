#import <Cocoa/Cocoa.h>
#import <IOKit/ps/IOPowerSources.h>
#import <IOKit/ps/IOPSKeys.h>
#import <IOKit/pwr_mgt/IOPMLib.h>
#include <assert.h>
#import "Source/WindowFit.h"
// Replace hardware queries and display writes for a deterministic session.
static BOOL mockAC,mockClosed,available;
static CGDirectDisplayID primary;
static BOOL choose(CGDirectDisplayID target){primary=target;return YES;}
static BOOL active(CGDirectDisplayID d){return d==2||(d==1&&available);}
#define CGDisplayIsActive active
#define CGMainDisplayID() primary
#define tbAC() mockAC
#define tbClosed() mockClosed
#define tbMakePrimary(id) choose(id)
#define IOPMAssertionCreateWithName(t,l,n,s) (void)(*(s)=1)
#define IOPMAssertionRelease(i) (void)(i)
#import "Source/DisplayRole.h"
int main(){ @autoreleasepool {
    NSRect screens[]={NSMakeRect(-960,32,960,540),NSMakeRect(0,0,1440,850),NSMakeRect(1440,-60,480,270)};
    for(int i=0;i<3;i++){
        NSRect fit=tbFitControls(NSMakeRect(-500,210,520,738),screens[i]);
        assert(NSContainsRect(screens[i],fit));
        assert(NSEqualRects(fit,tbFitControls(fit,screens[i])));
    }
    puts("Settings fit 960, full-size and narrow visible areas on either side.");
    for(int charger=0;charger<=1;charger++)for(int lid=0;lid<=1;lid++){
        assert(tbMainWanted(YES,charger,lid));
        assert(tbMainWanted(NO,charger,lid)==(charger&&lid));
    }
    TBPower *p=[TBPower new];p.original=1;p.selected=NO;
    primary=1;available=YES;mockAC=YES;[p keep:2];assert(primary==1);
    mockClosed=YES;[p keep:2];assert(primary==2);
    mockClosed=NO;available=NO;[p keep:2];assert(primary==2);
    available=YES;[p keep:2];assert(primary==1);
    p.selected=YES;[p keep:2];assert(primary==2);
    p.selected=NO;[p keep:2];assert(primary==1);
    primary=2;[p keep:2];assert(p.selected);
    primary=1;[p keep:2];assert(!p.selected);
    mockClosed=YES;primary=2;available=NO;[p keep:2];
    available=YES;mockClosed=NO;[p keep:2];assert(primary==1);
    mockAC=NO;mockClosed=YES;[p keep:2];assert(primary==1);
    mockAC=YES;[p keep:2];assert(primary==2);
    [p stop];assert(primary==1);
    puts("AC, lid-only switching, delayed built-in return, manual roles and disconnect passed.");
}}
