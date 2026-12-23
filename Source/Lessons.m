// Render the six offline Help diagrams at 2×. Coordinates are in points.
#import <Cocoa/Cocoa.h>
static NSColor *c(int v){return [NSColor colorWithSRGBRed:(v>>16)/255. green:((v>>8)&255)/255. blue:(v&255)/255. alpha:1];}
enum {bg=0x0d2038,navy=0x1a3653,sky=0x8ed4fe,mint=0x69ecd6,white=0xf5f9ff,grey=0xa6bdd5,ink=0x071828,blue=0x225c86};
static void box(int x,int y,int w,int h,int r,int v){
    [c(v) setFill];[[NSBezierPath bezierPathWithRoundedRect:NSMakeRect(x,y,w,h) xRadius:r yRadius:r]fill];
}
static void type(NSString *str,int x,int y,int w,int size,int color){
    NSMutableParagraphStyle *s=[NSMutableParagraphStyle new];s.alignment=NSTextAlignmentCenter;
    [str drawInRect:NSMakeRect(x,y,w,size*2) withAttributes:@{NSFontAttributeName:[NSFont systemFontOfSize:size weight:NSFontWeightSemibold],NSForegroundColorAttributeName:c(color),NSParagraphStyleAttributeName:s}];
}
static void laptop(int x,int w){
    box(x,23,w,117,10,grey);box(x+3,26,w-6,112,8,ink);box(x+8,31,w-16,101,5,navy);
    box(x-12,139,w+24,7,3,grey);box(x+w/2-17,139,34,4,2,navy);
}
static void pad(int x,int w){
    box(x,30,w,110,12,grey);box(x+2,32,w-4,106,11,ink);box(x+9,38,w-18,94,6,navy);
    box(x+w/2-14,134,28,2,1,grey);
}
static void arrow(int x,int y){type(@"→",x,y,60,31,mint);}
static void pill(NSString *s,int x,int y,int w){box(x,y,w,24,8,mint);type(s,x,y+4,w,12,ink);}
int main(void){@autoreleasepool{
    for(int n=1;n<=6;n++){
        NSBitmapImageRep *bitmap=[[NSBitmapImageRep alloc]initWithBitmapDataPlanes:NULL pixelsWide:1040 pixelsHigh:336 bitsPerSample:8 samplesPerPixel:4 hasAlpha:YES isPlanar:NO colorSpaceName:NSDeviceRGBColorSpace bytesPerRow:0 bitsPerPixel:32];
        NSGraphicsContext *base=[NSGraphicsContext graphicsContextWithBitmapImageRep:bitmap];
        [NSGraphicsContext setCurrentContext:[NSGraphicsContext graphicsContextWithCGContext:base.CGContext flipped:YES]];
        CGContextTranslateCTM(base.CGContext,0,336);CGContextScaleCTM(base.CGContext,2,-2);
        box(0,0,520,168,18,bg);
        if(n==1){
            laptop(28,196);pad(294,200);
            type(@"MAC",38,39,176,11,sky);type(@"ANDROID",304,44,180,11,sky);
            type(@"AB12  CD34  EF56",36,60,180,19,white);type(@"AB12  CD34  EF56",304,62,180,19,white);
            pill(@"Codes match · Pair",55,94,142);pill(@"Codes match",331,94,126);
            type(@"=",227,59,64,29,mint);
        }else if(n==2){
            box(34,17,452,134,15,navy);type(@"My Devices",44,32,126,16,white);pill(@"+ Add device",350,29,118);
            box(51,65,418,33,8,blue);type(@"✓   Tablet",59,72,94,14,mint);type(@"Selected",180,73,110,13,white);
            pill(@"Connect",366,69,91);
            type(@"Phone",65,111,90,14,white);type(@"Saved",180,111,110,13,grey);type(@"Connect",366,111,91,13,sky);
        }else if(n==3){
            laptop(28,181);pad(315,178);
            type(@"Setup",37,48,163,15,white);pill(@"Install Viewer…",51,81,135);
            type(@"USB debugging",324,52,160,14,white);box(381,82,47,25,13,mint);box(404,85,19,19,10,ink);
            box(206,80,113,5,2,mint);box(210,73,24,18,4,grey);box(289,73,24,18,4,grey);
            type(@"USB-C",224,100,75,12,mint);
        }else if(n==4){
            laptop(48,188);pad(285,185);
            box(68,45,148,72,7,blue);box(68,45,148,14,5,sky);type(@"1",73,67,138,30,white);
            box(303,49,148,72,7,0x12665f);box(303,49,148,14,5,mint);type(@"2",307,70,140,30,white);
            arrow(231,60);
        }else if(n==5){
            for(int i=0;i<3;i++){
                int x=15+i*166;box(x,15,158,138,14,navy);
                for(int j=0;j<=i;j++){
                    int cx=x+69-i*15+j*30;
                    box(cx,49,21,39,11,mint);box(cx+4,53,13,15,7,0x187a75);
                }
                type((@[@"Tap",@"Scroll",@"Spaces"])[i],x,101,158,15,white);
                type((@[@"1 finger",@"2 fingers",@"3 fingers"])[i],x,121,158,12,sky);
                type((@[@"↓",@"↕",@"↔"])[i],x,15,158,23,sky);
            }
        }else{
            box(16,25,213,118,12,navy);box(291,25,213,118,12,navy);
            type(@"Audio & Touch",18,44,209,15,white);pill(@"Install audio driver…",40,82,165);
            arrow(230,60);type(@"Sound",292,37,211,14,white);
            for(int j=0;j<2;j++){box(304,65+j*32,186,26,7,blue);type(j?@"Input":@"Output",308,70+j*32,65,12,white);type(@"✓ TabBridge",375,70+j*32,105,12,mint);}
        }
        [base flushGraphics];
        NSData *png=[bitmap representationUsingType:NSBitmapImageFileTypePNG properties:@{}];
        if(![png writeToFile:[NSString stringWithFormat:@"Android/lesson%d.png",n] atomically:YES])return 1;
    }
    return 0;
}}
