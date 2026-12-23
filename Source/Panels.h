#pragma once
enum { TBWidth=564, TBHeight=624 };
@interface TBPage:NSView
@property BOOL card;
@end
@implementation TBPage
-(BOOL)isFlipped{return YES;}
-(void)drawRect:(NSRect)dirty{
    if(!self.card)return;
    NSBezierPath *p=[NSBezierPath bezierPathWithRoundedRect:NSInsetRect(self.bounds,.5,.5) xRadius:16 yRadius:16];
    [[NSColor.controlBackgroundColor colorWithAlphaComponent:.64] setFill];[p fill];
    [[NSColor.separatorColor colorWithAlphaComponent:.28] setStroke];[p stroke];
}
@end
static NSTextField *tbLabel(NSView *v,NSString *title,int x,int y,int width,int height,CGFloat size,BOOL prominent){
    NSTextField *f=[NSTextField wrappingLabelWithString:title];f.frame=NSMakeRect(x,y,width,height);
    f.font=[NSFont systemFontOfSize:size weight:prominent?NSFontWeightSemibold:NSFontWeightRegular];
    f.textColor=prominent?NSColor.labelColor:NSColor.secondaryLabelColor;
    [v addSubview:f];return f;
}
static void tbRule(NSView *v,int y){
    NSBox *line=[[NSBox alloc]initWithFrame:NSMakeRect(18,y,484,1)];line.boxType=NSBoxSeparator;[v addSubview:line];
}
static TBPage *tbCard(NSView *v,int y,int height){
    TBPage *page=[[TBPage alloc]initWithFrame:NSMakeRect(22,y,520,height)];page.card=YES;[v addSubview:page];return page;
}
static NSImageView *tbSymbol(NSView *v,NSString *name,int x,int y){
    NSImageView *image=[[NSImageView alloc]initWithFrame:NSMakeRect(x,y,23,23)];
    image.image=[NSImage imageWithSystemSymbolName:name accessibilityDescription:nil];image.contentTintColor=NSColor.controlAccentColor;
    image.imageScaling=NSImageScaleProportionallyUpOrDown;[v addSubview:image];return image;
}
