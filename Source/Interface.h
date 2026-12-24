// AppKit controls share one scrollable page so small displays can reach every row.
-(NSButton*)action:(NSString*)name on:(NSView*)view x:(int)x y:(int)y w:(int)width call:(SEL)call{
    NSButton *b=[NSButton buttonWithTitle:name target:self action:call];
    b.bezelStyle=NSBezelStyleRounded;b.controlSize=NSControlSizeRegular;b.frame=NSMakeRect(x,y,width,32);[view addSubview:b];return b;
}
-(NSPopUpButton*)choices:(NSArray*)items name:(NSString*)name on:(NSView*)page x:(int)x y:(int)y w:(int)width call:(SEL)call{
    NSPopUpButton *b=[[NSPopUpButton alloc]initWithFrame:NSMakeRect(x,y,width,30) pullsDown:NO];
    [b addItemsWithTitles:items];b.target=self;b.action=call;[b setAccessibilityLabel:name];[page addSubview:b];return b;
}
-(NSSwitch*)toggle:(NSString*)title on:(NSView*)page x:(int)x y:(int)y call:(SEL)call{
    NSSwitch *b=[[NSSwitch alloc]initWithFrame:NSMakeRect(x,y,42,26)];b.target=self;b.action=call;
    [b setAccessibilityLabel:title];[page addSubview:b];return b;
}
-(void)pickSection{
    NSInteger idx=self.sections.selectedSegment;
    for(NSInteger k=0;k<self.pages.count;k++)self.pages[k].hidden=k!=idx;
}
-(void)buildControls{
    TBPage *doc=[[TBPage alloc]initWithFrame:NSMakeRect(0,0,TBWidth,TBHeight)];
    self.window.contentView=doc;
    NSImageView *icon=[[NSImageView alloc]initWithFrame:NSMakeRect(19,13,58,58)];
    icon.image=NSApp.applicationIconImage;icon.imageScaling=NSImageScaleProportionallyUpOrDown;[doc addSubview:icon];
    tbLabel(doc,@"TabBridge",86,16,220,30,22,YES);
    self.deviceLabel=tbLabel(doc,@"Android display",86,46,292,19,12,NO);
    self.deviceLabel.lineBreakMode=NSLineBreakByTruncatingTail;
    self.transport=[self choices:@[@"USB-C",@"Wi-Fi"] name:@"Connection" on:doc x:385 y:26 w:110 call:@selector(changeTransport)];
    self.transport.toolTip=@"Select a connection and use the button at the bottom. Leave the cable in until the new picture appears.";
    if([prefs boolForKey:@"wifiEnabled"])[self.transport selectItemAtIndex:1];
    NSButton *info=[NSButton buttonWithImage:[NSImage imageWithSystemSymbolName:@"info.circle" accessibilityDescription:@"How to use TabBridge"] target:self action:@selector(guide)];
    info.bordered=NO;info.frame=NSMakeRect(505,22,36,36);info.contentTintColor=NSColor.controlAccentColor;
    info.symbolConfiguration=[NSImageSymbolConfiguration configurationWithPointSize:20 weight:NSFontWeightMedium];
    info.toolTip=@"How to use TabBridge";[info setAccessibilityLabel:info.toolTip];[doc addSubview:info];
    self.sections=[NSSegmentedControl segmentedControlWithLabels:@[@"Home",@"Display",@"Audio & Touch",@"Setup",@"Support"] trackingMode:NSSegmentSwitchTrackingSelectOne target:self action:@selector(pickSection)];
    self.sections.controlSize=NSControlSizeLarge;self.sections.frame=NSMakeRect(20,81,524,34);
    self.sections.segmentDistribution=NSSegmentDistributionFill;
    self.sections.selectedSegment=0;[doc addSubview:self.sections];
    TBPage *screen=tbCard(doc,128,268),*audio=tbCard(doc,128,268),*setup=tbCard(doc,128,268);
    TBPage *home=tbCard(doc,128,268),*supportPage=tbCard(doc,128,268);
    self.pages=@[home,screen,audio,setup,supportPage];
    tbSymbol(home,@"rectangle.connected.to.line.below",19,19);
    self.headline=tbLabel(home,@"Set up your display",56,14,434,28,18,YES);
    self.homeHint=tbLabel(home,@"",56,46,436,48,13,NO);
    self.devicesButton=[self action:@"My Devices…" on:home x:50 y:93 w:146 call:@selector(openDevices)];
    [self action:@"Setup…" on:home x:201 y:93 w:115 call:@selector(goSetup)];
    self.smartUSB=[self action:@"Switch to USB-C" on:home x:322 y:93 w:179 call:@selector(offerUSB)];
    self.smartUSB.hidden=YES;
    tbRule(home,139);tbSymbol(home,@"waveform.path.ecg",19,157);
    self.health=tbLabel(home,@"Performance",56,152,438,49,13,YES);
    [self action:@"Performance…" on:home x:50 y:211 w:152 call:@selector(performance)];
    self.textShare=[self action:@"Enable shared clipboard…" on:home x:228 y:211 w:273 call:@selector(shareText)];
    tbSymbol(supportPage,@"lifepreserver",18,17);tbLabel(supportPage,@"Help & feedback",53,15,400,25,16,YES);
    [self action:@"Quick guide" on:supportPage x:13 y:49 w:137 call:@selector(guide)];
    [self action:@"Troubleshoot…" on:supportPage x:152 y:49 w:170 call:@selector(troubleshoot)];
    [self action:@"Report a bug…" on:supportPage x:324 y:49 w:181 call:@selector(bugReport)];
    tbRule(supportPage,96);
    tbLabel(supportPage,@"Check GitHub weekly",20,109,372,22,14,YES);
    tbLabel(supportPage,@"Only checks for releases. You choose when to install.",20,133,416,21,12,NO);
    self.weekly=[self toggle:@"Check GitHub weekly" on:supportPage x:460 y:119 call:@selector(savePreferences)];
    self.weekly.state=[prefs boolForKey:@"checkWeekly"];
    self.checkRelease=[self action:@"Check for updates" on:supportPage x:314 y:171 w:191 call:@selector(checkNow)];
    self.updateLabel=tbLabel(supportPage,@"Mac 1.1.0  ·  Bundled Viewer 1.1.0",20,170,291,42,12,YES);
    self.deviceVersion=tbLabel(supportPage,@"",20,218,478,30,12,NO);

    for(int k=0;k<3;k++)tbLabel(screen,@[@"Resolution",@"Frame rate",@"UI scale"][k],(int[]){20,234,379}[k],15,(int[]){200,125,120}[k],18,12,YES);
    self.mode=[self choices:@[] name:@"Resolution" on:screen x:15 y:35 w:205 call:@selector(changed)];
    self.rates=[self choices:@[] name:@"Frame rate" on:screen x:229 y:35 w:136 call:@selector(changed)];
    self.scale=[self choices:@[@"Auto",@"1×",@"2×"] name:@"UI scale" on:screen x:374 y:35 w:131 call:@selector(changed)];
    self.mode.toolTip=@"Choose desktop size. Output is fitted to the Android panel.";
    self.rates.toolTip=@"Target rate. Actual frame rate depends on content, device and network.";
    self.scale.toolTip=@"Auto chooses a usable rendering density.";
    tbRule(screen,77);
    tbLabel(screen,@"Display role",20,94,144,20,13,YES);
    self.dock=[self choices:@[@"Extended display",@"Main display"] name:@"Display role" on:screen x:158 y:87 w:178 call:@selector(powerChange)];
    self.dock.toolTip=@"Extended keeps your Mac primary. A closed lid on AC requests the device as main while macOS stays awake.";
    self.side=[self choices:@[@"On the right",@"On the left"] name:@"Position" on:screen x:344 y:87 w:161 call:@selector(changed)];
    self.side.toolTip=@"The edge of your Mac that leads to the device.";
    tbLabel(screen,@"Renderer",20,133,130,21,13,YES);
    self.renderer=[self choices:@[@"WebView",@"Native (Experimental)"] name:@"Renderer" on:screen x:158 y:126 w:347 call:@selector(changed)];
    tbRule(screen,165);
    tbLabel(screen,@"Crisp & Clear",20,178,142,21,13,YES);
    self.quality=[self toggle:@"Adaptive quality" on:screen x:460 y:174 call:@selector(savePreferences)];
    self.quality.state=![prefs boolForKey:@"fixedRate"];
    self.quality.toolTip=@"Reduce video bitrate and motion rate on slow links. Restore them as the link recovers.";
    tbLabel(screen,@"Adaptive quality",281,178,163,21,13,YES);
    tbLabel(screen,@"Restore still detail",20,199,200,19,12,NO);
    tbLabel(screen,@"Adjust to link speed",281,199,206,19,12,NO);
    self.crispBox=[self toggle:@"Crisp & Clear" on:screen x:188 y:174 call:@selector(changed)];
    self.resetButton=[self action:@"Auto settings" on:screen x:13 y:224 w:132 call:@selector(resetSettings)];
    [self action:@"Mac Displays…" on:screen x:350 y:224 w:156 call:@selector(displays)];
    tbSymbol(audio,@"speaker.wave.2.fill",18,20);tbLabel(audio,@"Android audio",53,13,210,21,14,YES);
    self.soundStatus=tbLabel(audio,@"Mac speakers",53,34,380,19,12,NO);
    self.tabletAudio=[self toggle:@"Android audio" on:audio x:460 y:19 call:@selector(setAudio)];
    self.tabletAudio.toolTip=@"Send system playback and notifications to the Viewer. Change volume on Android.";
    tbRule(audio,65);tbSymbol(audio,@"mic.fill",18,86);
    tbLabel(audio,@"Android microphone",53,76,300,22,14,YES);
    self.askMic=[self action:@"Ask on device…" on:audio x:348 y:72 w:158 call:@selector(requestMic)];
    self.askMic.enabled=NO;
    self.micStatus=tbLabel(audio,@"Select TabBridge in Sound → Input",53,103,451,20,12,NO);
    tbRule(audio,130);tbSymbol(audio,@"hand.tap.fill",18,151);
    tbLabel(audio,@"Touch control",53,141,270,21,14,YES);
    self.touchStatus=tbLabel(audio,@"Tap three fingers for the keyboard and mic.",53,163,393,22,12,NO);
    self.fixTouch=[self action:@"Fix permission…" on:audio x:292 y:140 w:159 call:@selector(fixPermission)];
    self.touchBox=[self toggle:@"Touch" on:audio x:460 y:148 call:@selector(touchChange)];
    self.touchBox.state=[prefs boolForKey:@"allowTouch"];
    tbRule(audio,195);
    self.driverButton=[self action:tbTablet()?@"Audio driver installed":@"Install audio driver…" on:audio x:14 y:212 w:230 call:@selector(installDriver)];
    self.driverButton.enabled=!tbTablet();
    [self action:@"Sound settings…" on:audio x:332 y:212 w:174 call:@selector(soundSettings)];
    self.tools=tbLabel(setup,@"",20,19,264,22,13,YES);
    self.setup=[self action:@"Check device" on:setup x:298 y:10 w:208 call:@selector(setupUSB)];
    tbLabel(setup,@"Install Viewer",20,61,166,23,13,NO);
    self.tvButton=[self action:@"Install on TV…" on:setup x:336 y:52 w:170 call:@selector(openTV)];
    self.tvButton.toolTip=@"Find an Android TV on your Wi-Fi and install Viewer using debugging.";
    self.viewer=[self action:@"USB device…" on:setup x:177 y:52 w:156 call:@selector(installViewer)];
    self.viewer.toolTip=@"Open USB debugging instructions. Unlock Android, connect a data cable and approve this Mac before installing.";
    tbLabel(setup,@"Mac permissions",20,103,266,22,13,NO);
    self.permission=[self action:@"Screen recording…" on:setup x:298 y:94 w:208 call:@selector(request)];
    tbRule(setup,138);
    self.linkName=tbLabel(setup,@"USB auto reconnect",20,153,430,22,13,YES);
    self.paired=[prefs stringForKey:@"authorizedCable"];
    self.autoLink=[self toggle:@"Reconnect this device over USB" on:setup x:460 y:148 call:@selector(changeReconnect)];
    self.autoLink.state=![prefs boolForKey:@"noAuto"];
    self.primary=[self toggle:@"Share main screen" on:setup x:460 y:148 call:@selector(mainChange)];
    self.primary.state=[prefs boolForKey:@"wifiMain"];
    tbLabel(setup,@"Open at login",20,190,238,24,13,YES);
    self.login=[self toggle:@"Open at login" on:setup x:460 y:185 call:@selector(loginChange)];
    self.login.state=SMAppService.mainAppService.status==SMAppServiceStatusEnabled;
    [self action:@"My Devices…" on:setup x:13 y:223 w:152 call:@selector(openDevices)];
    self.devicesButton.toolTip=@"Add, reconnect or forget a Wi-Fi device. View local connection history.";
    self.test=[self action:@"Test USB" on:setup x:170 y:223 w:112 call:@selector(testUSB)];
    tbLabel(setup,@"Stay in menu bar",300,229,148,23,13,YES);
    self.background=[self toggle:@"Keep running after closing the window" on:setup x:460 y:225 call:@selector(savePreferences)];
    self.background.state=![prefs boolForKey:@"quitOnClose"];
    TBPage *status=tbCard(doc,409,145);
    self.statusIcon=tbSymbol(status,@"display",17,14);
    self.status=tbLabel(status,@"",50,14,453,24,16,YES);
    self.status.lineBreakMode=NSLineBreakByTruncatingTail;
    self.detail=tbLabel(status,@"",20,44,480,96,13,NO);self.detail.selectable=YES;
    self.checkMotion=[self action:@"Test motion" on:doc x:17 y:574 w:137 call:@selector(checkAnimation)];
    self.applyButton=[self action:@"Apply & reconnect" on:doc x:161 y:574 w:193 call:@selector(applySettings)];
    self.connect=[self action:@"Connect" on:doc x:359 y:574 w:188 call:@selector(toggle)];
    self.connect.keyEquivalent=@"\r";
    self.power=[TBPower new];self.power.selected=NO;
    [self pickSection];[self configureOptions:nil];
}
-(void)guide{
    if(self.window.attachedSheet)return;
    NSSize size=NSMakeSize(MIN(560,self.window.screen.visibleFrame.size.width-24),MIN(620,self.window.screen.visibleFrame.size.height-85));
    NSPanel *panel=[[NSPanel alloc]initWithContentRect:NSMakeRect(0,0,size.width,size.height) styleMask:NSWindowStyleMaskTitled|NSWindowStyleMaskClosable backing:NSBackingStoreBuffered defer:NO];
    panel.title=@"How to use TabBridge";panel.releasedWhenClosed=NO;
    TBPage *page=[[TBPage alloc]initWithFrame:NSMakeRect(0,0,size.width,size.height)];panel.contentView=page;
    NSString *body=[NSString stringWithContentsOfURL:[NSBundle.mainBundle URLForResource:@"Guide" withExtension:@"txt"] encoding:NSUTF8StringEncoding error:nil];
    NSMutableArray *lessons=[NSMutableArray array],*topics=[NSMutableArray array];
    for(NSString *line in [body componentsSeparatedByString:@"\n"]){
        if([line hasPrefix:@"# "]){[topics addObject:[line substringFromIndex:2]];[lessons addObject:[NSMutableArray array]];}
        else if([line containsString:@"|"])[lessons.lastObject addObject:line];
    }
    self.lessons=lessons;if(!lessons.count)return;
    self.helpTopics=[self choices:topics name:@"Help topic" on:page x:14 y:12 w:size.width-143 call:@selector(renderLesson)];
    self.helpScroll=[[NSScrollView alloc]initWithFrame:NSMakeRect(0,52,size.width,size.height-107)];
    self.helpScroll.hasVerticalScroller=YES;self.helpScroll.autohidesScrollers=YES;self.helpScroll.drawsBackground=NO;[page addSubview:self.helpScroll];
    self.previousLesson=[self action:@"‹" on:page x:size.width-118 y:10 w:46 call:@selector(turnPage:)];
    self.nextLesson=[self action:@"›" on:page x:size.width-64 y:10 w:46 call:@selector(turnPage:)];
    self.previousLesson.toolTip=@"Previous topic";self.nextLesson.toolTip=@"Next topic";
    tbLabel(page,@"TabBridge   /   Quick guide",20,size.height-36,size.width-145,22,12,YES);
    [self action:@"Done" on:page x:size.width-121 y:size.height-44 w:104 call:@selector(closeGuide)].keyEquivalent=@"\r";
    [self renderLesson];[self.window beginSheet:panel completionHandler:nil];
}
-(void)turnPage:(NSButton*)button{
    NSInteger pos=self.helpTopics.indexOfSelectedItem+(button==self.nextLesson?1:-1);
    if(pos<0||pos>=self.lessons.count)return;
    [self.helpTopics selectItemAtIndex:pos];[self renderLesson];
}
-(void)renderLesson{
    NSInteger idx=self.helpTopics.indexOfSelectedItem;
    self.previousLesson.enabled=idx>0;self.nextLesson.enabled=idx+1<self.lessons.count;
    int w=self.helpScroll.contentSize.width-15,h=idx>=6?0:(w-36)*168/520,y=h+18,i=0;
    TBPage *doc=[[TBPage alloc]initWithFrame:NSMakeRect(0,0,w,200)];
    NSImageView *pic=[[NSImageView alloc]initWithFrame:NSMakeRect(18,2,w-36,h)];
    if(idx<6)pic.image=[[NSImage alloc]initWithContentsOfURL:[NSBundle.mainBundle URLForResource:[NSString stringWithFormat:@"lesson%ld",idx+1] withExtension:@"png"]];
    pic.imageScaling=NSImageScaleProportionallyUpOrDown;[pic setAccessibilityLabel:self.helpTopics.titleOfSelectedItem];[doc addSubview:pic];
    for(NSString *line in self.lessons[idx]){
        NSArray *p=[line componentsSeparatedByString:@"|"];i++;
        tbSymbol(doc,[NSString stringWithFormat:@"%d.circle.fill",i],19,y);
        NSTextField *head=tbLabel(doc,p[0],53,y,w-76,22,15,YES);
        head.preferredMaxLayoutWidth=w-76;
        head.lineBreakMode=NSLineBreakByWordWrapping;head.maximumNumberOfLines=0;
        [head setFrameSize:NSMakeSize(w-76,ceil([head.cell cellSizeForBounds:NSMakeRect(0,0,w-76,10000)].height)+3)];y+=MAX(25,head.frame.size.height+4);
        NSTextField *desc=tbLabel(doc,p[1],53,y,w-76,22,14,NO);
        desc.preferredMaxLayoutWidth=w-76;
        desc.lineBreakMode=NSLineBreakByWordWrapping;desc.maximumNumberOfLines=0;
        [desc setFrameSize:NSMakeSize(w-76,ceil([desc.cell cellSizeForBounds:NSMakeRect(0,0,w-76,10000)].height)+3)];y+=desc.frame.size.height+19;
    }
    [doc setFrameSize:NSMakeSize(w,y)];self.helpScroll.documentView=doc;[doc scrollPoint:NSZeroPoint];
}
-(void)closeGuide{if(self.window.attachedSheet)[self.window endSheet:self.window.attachedSheet];}
