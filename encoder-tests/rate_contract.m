#import "../Source/MonitorEncoder.h"
static void compileContract(void) {
    MonitorEncoder *standard=[[MonitorEncoder alloc] initWithWidth:2800 height:1752];
    MonitorEncoder *fast=[[MonitorEncoder alloc] initWithWidth:2800 height:1752 fps:120];
    MonitorEncoder *compat=[[MonitorEncoder alloc] initWithWidth:2560 height:1600 fps:120];
    BOOL key=NO;
    for(MonitorEncoder *enc in @[(id)standard,(id)fast,(id)compat])
        (void)[enc encode:NULL forceKeyframe:YES isKeyframe:&key];
}
int main(void){
    @autoreleasepool {
        (void)compileContract;
        assert(![[MonitorEncoder alloc] initWithWidth:2581 height:1600 fps:120]);
        assert(![[MonitorEncoder alloc] initWithWidth:2560 height:1600 fps:0]);
        assert(![[MonitorEncoder alloc] initWithWidth:2560 height:1600 fps:91]);
    }
    return 0;
}
