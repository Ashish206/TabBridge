#import <Foundation/Foundation.h>
#import "Source/ClickGuard.h"
#include <assert.h>
int main(void){
    TBClickState c={0};TBPointerSample sample={YES,NO,0,0,{100,100}};
    tbClickUpdate(&c,sample,1);assert(!c.until);
    sample.presses++;tbClickUpdate(&c,sample,1.1);
    assert(c.until>1.7); // tap between samples
    double hold=0;
    for(int size=1;size<=1232;size++){
        assert(tbChooseUpdate(YES,c.until>1.7,size,size,NO,1.7,&hold)==TBExact);
        assert(tbChooseUpdate(YES,c.until>1.7,size,size,YES,1.7,&hold)==TBExact);
    }
    sample.down=YES;sample.presses++;tbClickUpdate(&c,sample,2);
    sample.pt.x+=.25;tbClickUpdate(&c,sample,3);assert(c.until>3.5);
    sample.down=NO;tbClickUpdate(&c,sample,3.2);assert(c.until>3.8);
    sample.scrolls++;tbClickUpdate(&c,sample,3.3);assert(c.until==0);
    sample.down=YES;sample.presses++;tbClickUpdate(&c,sample,4);
    sample.pt.y+=9;tbClickUpdate(&c,sample,4.02);assert(c.until==0);
    sample.down=NO;tbClickUpdate(&c,sample,4.03);assert(c.until==0&&c.dragUntil<4.05);
    sample.onDisplay=NO;sample.presses++;tbClickUpdate(&c,sample,5);assert(c.until==0);
    assert(!c.dragUntil);
    puts("1 point drag, stationary hold, release and off-display reset passed");
    assert(tbChooseUpdate(YES,NO,650,650,NO,5.1,&hold)==TBHold);
    assert(tbChooseUpdate(YES,NO,651,1,NO,5.11,&hold)==TBExact);
    assert(tbChooseUpdate(YES,NO,650,650,NO,5.2,&hold)==TBHold);
    assert(tbChooseUpdate(YES,NO,790,600,NO,5.208,&hold)==TBVideo);
    assert(tbChooseUpdate(YES,NO,790,600,YES,5.216,&hold)==TBVideo);
    uint64_t tiles[64]={0},far[64]={0};
    for(int j=0;j<12;j++){tiles[j]=0xffff;far[j]=0xffff000000ULL;}
    TBOpening o={0};
    assert(tbOpeningUpdate(&o,NO,192,tiles,10)==TBExact);
    assert(tbOpeningUpdate(&o,YES,6,tiles,10.1)==TBExact);
    assert(tbOpeningUpdate(&o,YES,192,tiles,10.2)==TBHold);
    assert(!tbOpeningDue(&o,10.212)&&tbOpeningDue(&o,10.221));
    assert(tbOpeningUpdate(&o,YES,192,far,10.216)==TBExact);
    for(int hz=60;hz<=120;hz+=60){
        o=(TBOpening){0};
        assert(tbOpeningUpdate(&o,YES,192,tiles,11)==TBHold);
        int videos=0;
        for(int frame=1;frame<hz*.45;frame++){
            double t=11+(double)frame/hz;
            if(tbOpeningUpdate(&o,YES,192,tiles,t)==TBVideo)videos++;
        }
        assert(videos==hz*.45-1);
        assert(!tbOpeningDue(&o,o.last+.02)&&tbOpeningDue(&o,o.last+.035));
        assert(tbOpeningUpdate(&o,YES,0,tiles,o.last+.035)==TBExact);
        printf("%d Hz opening: %d video opportunities, then native restore\n",hz,videos);
    }
    for(int size=1;size<=1232;size++){
        o=(TBOpening){0};
        TBUpdate next=tbOpeningUpdate(&o,YES,size,tiles,12);
        assert(next==TBExact||(next==TBHold&&tbOpeningDue(&o,12.021)&&
               tbOpeningUpdate(&o,YES,0,tiles,12.025)==TBExact));
    }
    puts("All 1232 click sizes, taps, release, drag, scroll, remote clicks and isolated redraws passed");
}
