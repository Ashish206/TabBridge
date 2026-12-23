#import <QuartzCore/QuartzCore.h>

static const double TBScrollStart=6.35;
// The panel never activates, and appears only on the verified virtual monitor.
static BOOL TBRunMotionCheck(CGDirectDisplayID display,int fps,BOOL crisp,Relay *relay){
    static NSPanel *panel=nil;
    if(panel||!independent(display))return NO;
    NSScreen *screen=nil;
    for(NSScreen *s in NSScreen.screens){
        if([s.deviceDescription[@"NSScreenNumber"] unsignedIntValue]==display){screen=s;break;}
    }
    if(!screen)return NO;
    NSRect area=screen.visibleFrame;
    CGFloat w=MIN(area.size.width-40,1080),h=MIN(area.size.height-50,700);
    NSRect box=NSMakeRect(floor(NSMidX(area)-w/2),floor(NSMidY(area)-h/2),w,h);
    panel=[[NSPanel alloc]initWithContentRect:box styleMask:NSWindowStyleMaskBorderless|NSWindowStyleMaskNonactivatingPanel backing:NSBackingStoreBuffered defer:NO];
    panel.ignoresMouseEvents=YES;panel.hidesOnDeactivate=NO;panel.releasedWhenClosed=NO;
    panel.level=NSFloatingWindowLevel;
    panel.collectionBehavior=NSWindowCollectionBehaviorCanJoinAllSpaces|NSWindowCollectionBehaviorFullScreenAuxiliary;
    NSView *root=panel.contentView;
    root.wantsLayer=YES;
    NSColor *backdrop=[NSColor colorWithRed:.055 green:.097 blue:.16 alpha:1];
    panel.opaque=!crisp;panel.hasShadow=NO;
    panel.backgroundColor=crisp?NSColor.clearColor:backdrop;
    root.layer.backgroundColor=NSColor.clearColor.CGColor;
    NSTextField *head=[NSTextField labelWithString:@"TabBridge    /    Motion check"];
    head.textColor=NSColor.whiteColor;head.font=[NSFont systemFontOfSize:24 weight:NSFontWeightSemibold];
    head.frame=NSMakeRect(35,h-68,w-70,36);[root addSubview:head];
    NSView *clip=[[NSView alloc]initWithFrame:NSMakeRect(0,0,w,h-85)];
    clip.wantsLayer=YES;clip.layer.masksToBounds=YES;[root addSubview:clip];
    NSView *list=[[NSView alloc]initWithFrame:NSMakeRect(0,0,w,2400)];list.wantsLayer=YES;
    [clip addSubview:list];
    NSArray *lines=@[@"Small text and fine lines",@"A window moving across the desktop",@"Scroll through a document",@"Edges, curves and colour",@"The quick brown fox jumps over the lazy dog",@"0123456789   •   Aa Bb Cc Dd Ee Ff Gg"];
    for(int i=0;i<30;i++){
        NSTextField *text=[NSTextField labelWithString:[NSString stringWithFormat:@"%02d      %@",30-i,lines[i%6]]];
        text.frame=NSMakeRect(38,80*i+20,w-80,34);
        text.font=[NSFont systemFontOfSize:18+(i%3)*2 weight:NSFontWeightMedium];
        text.textColor=i%3==1?NSColor.systemMintColor:NSColor.whiteColor;
        [list addSubview:text];
        NSBox *rule=[[NSBox alloc]initWithFrame:NSMakeRect(35,80*i+6,w-70,1)];rule.boxType=NSBoxSeparator;[list addSubview:rule];
    }
    NSTextField *chip=[NSTextField labelWithString:@"  Sample selection  "];
    if(crisp){
        chip.font=[NSFont systemFontOfSize:16 weight:NSFontWeightMedium];chip.textColor=NSColor.whiteColor;
        chip.frame=NSMakeRect(w-214,h-60,180,26);chip.drawsBackground=YES;chip.backgroundColor=NSColor.clearColor;
        [root addSubview:chip];
    }
    // The real desktop is visible through the panel. Hide the list as
    // well as the fill, otherwise the test itself can look like a trail.
    clip.hidden=crisp;
    if(crisp){
        head.stringValue=@"TabBridge    /    Watch the background after the window moves";
        head.drawsBackground=YES;head.backgroundColor=[NSColor colorWithWhite:.08 alpha:.80];
    }
    [panel orderFrontRegardless];[panel displayIfNeeded];
    CABasicAnimation *move=[CABasicAnimation animationWithKeyPath:@"transform.translation.y"];
    move.fromValue=@(-1580);move.toValue=@0;move.duration=5;
    move.preferredFrameRateRange=CAFrameRateRangeMake(fps,fps,fps);
    move.timingFunction=[CAMediaTimingFunction functionWithName:kCAMediaTimingFunctionLinear];
    if(crisp){
        // Menu opens and closes twice over the unmodified desktop.
        CALayer *menu=[CALayer layer];
        menu.frame=CGRectMake(w-300,h-245,266,164);
        menu.cornerRadius=14;menu.backgroundColor=[NSColor colorWithWhite:.16 alpha:.96].CGColor;
        menu.shadowColor=NSColor.blackColor.CGColor;menu.shadowRadius=17;menu.shadowOpacity=.52;
        menu.shadowOffset=CGSizeMake(0,-7);
        CATextLayer *caption=[CATextLayer layer];caption.contentsScale=screen.backingScaleFactor;
        caption.frame=CGRectMake(18,10,230,134);caption.fontSize=17;
        caption.string=@"Wi-Fi    /    Display test\n\nMenu shadow\n\nWatch this area";
        caption.foregroundColor=NSColor.whiteColor.CGColor;[menu addSublayer:caption];
        for(int n=0;n<4;n++)[NSTimer scheduledTimerWithTimeInterval:.18+.34*n repeats:NO block:^(NSTimer *timer){
            if(relay.ended||!independent(display))return;
            [CATransaction begin];[CATransaction setDisableActions:YES];
            if(n%2)[menu removeFromSuperlayer];else [root.layer addSublayer:menu];
            [CATransaction commit];
        }];
        // Animate a sample window inside the panel. Leave surrounding text
        // still so a real opening can be assessed independently of scrolling.
        CALayer *sample=[CALayer layer];
        sample.bounds=CGRectMake(0,0,MIN(w-60,800),MIN(h-120,440));
        sample.position=CGPointMake(w/2,h/2-20);
        sample.backgroundColor=[NSColor colorWithWhite:.16 alpha:.96].CGColor;
        sample.shadowColor=NSColor.blackColor.CGColor;sample.shadowOpacity=.55;
        sample.shadowRadius=20;sample.shadowOffset=CGSizeMake(0,-10);
        sample.cornerRadius=18;
        for(int n=0;n<5;n++){
            CATextLayer *line=[CATextLayer layer];
            line.contentsScale=screen.backingScaleFactor;
            line.frame=CGRectMake(34,sample.bounds.size.height-74-64*n,sample.bounds.size.width-60,38);
            line.fontSize=n?19:25;line.foregroundColor=n?NSColor.systemMintColor.CGColor:NSColor.whiteColor.CGColor;
            line.string=n?lines[n-1]:@"Opening a window";
            [sample addSublayer:line];
        }
        [NSTimer scheduledTimerWithTimeInterval:1.70 repeats:NO block:^(NSTimer *t){
            if(!independent(display))return;
            [CATransaction begin];[CATransaction setDisableActions:YES];
            [root.layer addSublayer:sample];
            for(NSString *path in @[@"transform.scale",@"opacity"]){
                CABasicAnimation *a=[CABasicAnimation animationWithKeyPath:path];
                a.fromValue=[path isEqual:@"opacity"]?@.22:@.68;a.toValue=@1;
                a.duration=.45;a.preferredFrameRateRange=CAFrameRateRangeMake(fps,fps,fps);
                a.timingFunction=[CAMediaTimingFunction functionWithName:kCAMediaTimingFunctionLinear];
                [sample addAnimation:a forKey:path];
            }
            [CATransaction commit];
        }];
        // A compact panel stays below the ordinary video-size cutoff.
        // Use an animation and a local timer, never inject a mouse event.
        CALayer *popup=[CALayer layer];
        popup.shadowColor=NSColor.blackColor.CGColor;popup.shadowOpacity=.42;
        popup.shadowRadius=20;popup.shadowOffset=CGSizeMake(0,-9);
        popup.bounds=CGRectMake(0,0,326,146);popup.cornerRadius=14;
        popup.position=CGPointMake(w*.32,h*.60);
        popup.backgroundColor=[NSColor colorWithWhite:.20 alpha:.98].CGColor;
        CATextLayer *title=[CATextLayer layer];
        title.contentsScale=screen.backingScaleFactor;title.fontSize=20;
        title.foregroundColor=NSColor.whiteColor.CGColor;
        title.frame=CGRectMake(22,36,280,78);title.string=@"Drag check\nSmall pop-up";
        [popup addSublayer:title];
        [NSTimer scheduledTimerWithTimeInterval:2.53 repeats:NO block:^(NSTimer *t){
            [CATransaction begin];[CATransaction setDisableActions:YES];
            [sample removeFromSuperlayer];[root.layer addSublayer:popup];[CATransaction commit];
        }];
        [NSTimer scheduledTimerWithTimeInterval:2.79 repeats:NO block:^(NSTimer *t){
            if(independent(display)&&!relay.ended)relay.testHoldStart=NSProcessInfo.processInfo.systemUptime;
        }];
        [NSTimer scheduledTimerWithTimeInterval:2.97 repeats:NO block:^(NSTimer *t){
            if(!independent(display)||relay.ended)return;
            [CATransaction begin];[CATransaction setDisableActions:YES];
            CGPoint from=popup.position;
            popup.position=CGPointMake(w*.68,h*.36);
            CABasicAnimation *a=[CABasicAnimation animationWithKeyPath:@"position"];
            a.fromValue=[NSValue valueWithPoint:from];a.toValue=[NSValue valueWithPoint:popup.position];
            a.duration=.45;a.preferredFrameRateRange=CAFrameRateRangeMake(fps,fps,fps);
            a.timingFunction=[CAMediaTimingFunction functionWithName:kCAMediaTimingFunctionLinear];
            relay.testDragStart=NSProcessInfo.processInfo.systemUptime;
            [popup addAnimation:a forKey:@"drag"];[CATransaction commit];
        }];
        [NSTimer scheduledTimerWithTimeInterval:3.74 repeats:NO block:^(NSTimer *t){
            [CATransaction begin];[CATransaction setDisableActions:YES];
            relay.selectionTestUntil=NSProcessInfo.processInfo.systemUptime+.25;
            [popup removeFromSuperlayer];[CATransaction commit];
        }];
        // Repeated small, overlapping tab-bar changes with click state.
        // This panel does not send input to Chrome or switch Mac Spaces.
        CALayer *tabs=[CALayer layer];tabs.bounds=CGRectMake(0,0,MIN(w-100,640),58);
        tabs.position=CGPointMake(w*.48,h-118);tabs.masksToBounds=YES;
        tabs.cornerRadius=12;tabs.backgroundColor=NSColor.darkGrayColor.CGColor;
        [NSTimer scheduledTimerWithTimeInterval:3.88 repeats:NO block:^(NSTimer *t){
            [CATransaction begin];[CATransaction setDisableActions:YES];
            [root.layer addSublayer:tabs];[CATransaction commit];
        }];
        for(int i=0;i<4;i++)[NSTimer scheduledTimerWithTimeInterval:4.15+.19*i repeats:NO block:^(NSTimer *t){
            if(relay.ended||!independent(display))return;
            double now=NSProcessInfo.processInfo.systemUptime;
            relay.selectionTestUntil=now+.28;relay.clickSerial++;
            if(i)relay.repeatUntil=now+.24;
            [CATransaction begin];[CATransaction setDisableActions:YES];
            CATextLayer *tab=[CATextLayer layer];
            tab.contentsScale=screen.backingScaleFactor;tab.fontSize=17;tab.cornerRadius=9;
            tab.backgroundColor=[NSColor colorWithRed:.16 green:.34 blue:.48 alpha:1].CGColor;
            tab.foregroundColor=NSColor.whiteColor.CGColor;
            tab.string=[NSString stringWithFormat:@"  New tab %d    +",i+1];
            tab.frame=CGRectMake(6+151*i,5,146,48);[tabs addSublayer:tab];
            CABasicAnimation *appear=[CABasicAnimation animationWithKeyPath:@"position.x"];
            appear.fromValue=@(tab.position.x+186);appear.toValue=@(tab.position.x);
            appear.duration=.17;appear.preferredFrameRateRange=CAFrameRateRangeMake(fps,fps,fps);
            [tab addAnimation:appear forKey:@"appear"];[CATransaction commit];
        }];
        [NSTimer scheduledTimerWithTimeInterval:5.12 repeats:NO block:^(NSTimer *t){
            [CATransaction begin];[CATransaction setDisableActions:YES];
            [tabs removeFromSuperlayer];[CATransaction commit];
        }];
        [NSTimer scheduledTimerWithTimeInterval:5.24 repeats:NO block:^(NSTimer *t){
            if(relay.ended||!independent(display)||!panel||panel.contentView!=root)return;
            [CATransaction begin];[CATransaction setDisableActions:YES];
            panel.backgroundColor=backdrop;clip.layer.backgroundColor=backdrop.CGColor;clip.hidden=NO;
            head.drawsBackground=NO;head.stringValue=@"TabBridge    /    Motion check";
            [CATransaction commit];
        }];
        [NSTimer scheduledTimerWithTimeInterval:5.50 repeats:NO block:^(NSTimer *t){
            if(relay.ended||!independent(display))return;
            CABasicAnimation *slide=[CABasicAnimation animationWithKeyPath:@"transform.translation.x"];
            slide.fromValue=@0;slide.toValue=@(w*.75);slide.duration=.25;slide.autoreverses=YES;
            slide.preferredFrameRateRange=CAFrameRateRangeMake(fps,fps,fps);
            slide.timingFunction=[CAMediaTimingFunction functionWithName:kCAMediaTimingFunctionLinear];
            [clip.layer addAnimation:slide forKey:@"slide"];
        }];
        [NSTimer scheduledTimerWithTimeInterval:TBScrollStart repeats:NO block:^(NSTimer *t){
            if(independent(display))[list.layer addAnimation:move forKey:@"scroll"];
        }];
    }else [list.layer addAnimation:move forKey:@"scroll"];

    double until=NSProcessInfo.processInfo.systemUptime+5+(crisp?TBScrollStart:0);
    [NSTimer scheduledTimerWithTimeInterval:.05 repeats:YES block:^(NSTimer *t){
        if(relay.ended||!independent(display)||NSProcessInfo.processInfo.systemUptime>=until){
            [panel orderOut:nil];[panel close];panel=nil;[t invalidate];
        }
    }];
    return YES;
}
