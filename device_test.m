#import "Source/USB.h"
#include <assert.h>
#import "Source/DeviceBook.h"
static void testBook(void){
    NSString *suite=[@"local.test." stringByAppendingString:NSUUID.UUID.UUIDString];
    NSUserDefaults *p=[[NSUserDefaults alloc]initWithSuiteName:suite];
    NSMutableData *a=[NSMutableData dataWithLength:65],*b=[NSMutableData dataWithLength:65];
    ((unsigned char*)b.mutableBytes)[8]=3;
    tbActivate(p,@{@"wifiKey":a,@"wifiSerial":@"wifi:old",@"wifiModel":@"Tablet",@"wifiMain":@YES});
    tbRemember(p,NO);tbRemember(p,NO);assert(tbSaved(p).count==1);
    tbActivate(p,@{@"wifiKey":b,@"wifiSerial":@"other",@"wifiModel":@"Phone",@"wifiMain":@YES});
    tbRemember(p,YES);assert(tbSaved(p).count==2&&![p boolForKey:@"wifiMain"]);
    assert(!tbWiredMatch(p,@"other",@"-"));
    assert([tbWiredMatch(p,@"other",tbDeviceTag(b))[@"wifiKey"] isEqual:b]);
    assert([tbWiredMatch(p,@"any",tbDeviceTag(a))[@"wifiKey"] isEqual:a]);
    for(int i=0;i<57;i++)tbHistory(p,@"Phone",@"Connected · Wi-Fi",b);
    assert([p arrayForKey:@"history41"].count==50);
    tbActivate(p,tbFind(p,a));assert([p boolForKey:@"wifiMain"]);
    tbForgetKey(p,b);assert(tbSaved(p).count==1&&!tbFind(p,b)&&![p arrayForKey:@"history41"].count);
    assert([[p dataForKey:@"wifiKey"] isEqual:a]);tbForgetKey(p,a);assert(![p dataForKey:@"wifiKey"]);
    [p removePersistentDomainForName:suite];
    puts("Saved device migration, selection, wired identity, history limit and per-device revocation passed");
}
int main(void){@autoreleasepool{
    testBook();
    assert(tbToolSeconds(@[@"-s",@"pad",@"install",@"-r",@"Viewer.apk"])==120);
    assert(tbToolSeconds(@[@"-s",@"pad",@"shell",@"pm",@"path",@"local.tabbridge.viewer"])==12);
    assert(tbToolSeconds(@[@"-d",@"get-serialno"])==12);
    assert(tbXiaomi(@"Xiaomi")&&tbXiaomi(@"Redmi")&&tbXiaomi(@"POCO")&&!tbXiaomi(@"Samsung"));
    assert(tbInstallRestricted(@"Failure [INSTALL_FAILED_USER_RESTRICTED: Install canceled by user]"));
    assert(tbInstallRestricted(@"Install via USB is disabled")&&!tbInstallRestricted(@"INSTALL_FAILED_UPDATE_INCOMPATIBLE"));
    assert(tbViewerVersion(@"  versionCode=20 minSdk=26 targetSdk=34")&&!tbViewerVersion(@"versionCode=18")&&!tbViewerVersion(@"versionCode=200")&&!tbViewerVersion(@"versionCode=10"));
    printf("USB install timeout, Xiaomi detection, restriction messages and package version checks passed\n");
    assert(CGSizeEqualToSize(tbPanel(@"Physical size: 1080x2400"),CGSizeMake(2400,1080)));
    assert(CGSizeEqualToSize(tbPanel(@"Physical size: 1440x3200\nOverride size: 1080x2400"),CGSizeMake(2400,1080)));
    assert(!tbPanel(@"Physical size: 0x0").width);
    assert(tbPeakHz(@"DisplayDeviceInfo{Built-in Screen, supportedModes [{id=1, width=2800,height=1752,fps=59.94}, {id=2,fps=119.88}], FLAG_DEFAULT_DISPLAY}\nDisplayDeviceInfo{EXTERNAL fps=165}")==120);
    assert(tbPeakHz(@"mBaseDisplayInfo=DisplayInfo{displayId 0, supportedModes [{id=1, fps=90.0}]}")==90);
    assert(tbPeakHz(@"DisplayDeviceInfo{type INTERNAL refreshRate 60.0, vsyncRate=60}")==60);
    assert(tbPeakHz(@"DisplayDeviceInfo{type EXTERNAL fps=120}")==0);
    assert(tbRate(0,0)==60&&tbRate(60,120)==60&&tbRate(90,0)==90&&tbRate(144,0)==120&&tbRate(120,30)==30);
    assert(tbRate(0,90)==90&&tbRate(59,0)==30);
    assert(tbVideoWidth(CGSizeMake(2800,1752),120)==1920);
    assert(tbRetina(CGSizeMake(2800,1752),0)&&!tbRetina(CGSizeMake(1280,720),0));
    assert([tbDeviceKey(@"A") isEqual:tbDeviceKey(@"A")]&&![tbDeviceKey(@"A") isEqual:tbDeviceKey(@"B")]);
    CGSize tab=CGSizeMake(2800,1752);
    TBDesktop low=tbDesktop(tab,1280,0),full=tbDesktop(tab,0,2),medium=tbDesktop(tab,1920,2);
    assert(low.hidpi&&low.points.width==1280&&low.backing.width==2560&&CGSizeEqualToSize(low.output,tab));
    assert(full.hidpi&&full.points.width==1400&&CGSizeEqualToSize(full.output,full.backing));
    assert(medium.hidpi&&medium.points.width==960&&medium.backing.width==1920&&CGSizeEqualToSize(medium.output,tab));
    int sizes[][2]={{2800,1752},{2400,1080},{1280,720},{960,540},{854,480},{1920,1200},{2880,1800},{2208,1840},{2176,1812},{4096,2160},{7680,4320},{3840,3840},{2560,1600},{3264,2160},{3200,1440},{2341,1081},{3120,1440},{2560,720},{640,360},{800,600}};
    int cases=0;
    for(unsigned i=0;i<sizeof(sizes)/sizeof(sizes[0]);i++){
        CGSize panel=CGSizeMake(sizes[i][0],sizes[i][1]);
        int previous=99999;
        for(NSNumber *width in tbWidths(panel)){
            CGSize size=tbCanvas(panel,width.intValue);
            assert(size.width<previous);previous=(int)size.width;
            assert(size.width<=4096&&size.height<=4096&&size.height>=478);
            assert(!((int)size.width%2)&&!((int)size.height%2));
            assert(fabs(size.height-size.width*panel.height/panel.width)<=1.01);
            for(int scale=0;scale<3;scale++){
                TBDesktop plan=tbDesktop(panel,width.intValue,scale);
                assert(CGSizeEqualToSize(plan.output,tbCanvas(panel,0)));
                assert(plan.backing.width<=4096&&plan.backing.height<=4096);
                assert(plan.points.width==size.width/(tbRetina(size,scale)?2:1));
                assert(plan.points.height==size.height/(tbRetina(size,scale)?2:1));
                assert(plan.backing.width==plan.points.width*(plan.hidpi?2:1));
            }
            for(int fps=30;fps<=120;fps+=30){
                int video=tbVideoWidth(size,fps);
                assert(video>0&&video<=size.width&&!(video%2));cases++;
            }
        }
    }
    printf("20 screen shapes, %d resolution/rate pairs, Android size, mode parsing and overrides passed\n",cases);
}}
