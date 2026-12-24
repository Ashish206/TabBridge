// Included in Bridge. Presentation stays on the AppKit thread.
-(void)showDesk{
    [NSApp activateIgnoringOtherApps:YES];[self.window makeKeyAndOrderFront:nil];[self.window deminiaturize:nil];
}
-(void)goSetup{self.sections.selectedSegment=3;[self pickSection];}
-(void)fixPermission{
    AXIsProcessTrustedWithOptions((__bridge CFDictionaryRef)@{(__bridge id)kAXTrustedCheckOptionPrompt:@YES});
    [NSWorkspace.sharedWorkspace openURL:[NSURL URLWithString:@"x-apple.systempreferences:com.apple.preference.security?Privacy_Accessibility"]];
}
-(void)savePreferences{
    [prefs setBool:!self.quality.state forKey:@"fixedRate"];self.relay.autoQuality=self.quality.state&&!self.testing;
    [prefs setBool:!self.background.state forKey:@"quitOnClose"];
    [prefs setBool:self.weekly.state forKey:@"checkWeekly"];
}
-(void)offerUSB{
    if(!self.relay.wireless||self.switching||!self.transport.enabled)return;
    [self.transport selectItemAtIndex:0];[self changeTransport];[self startRoute];
}
-(void)cableHint:(Relay*)r{
    double now=NSProcessInfo.processInfo.systemUptime;
    if(!r.wireless||!self.live||self.switching||self.cableBusy||now<self.nextProbe||!adbPath())return;
    self.cableBusy=YES;self.nextProbe=now+4;
    dispatch_async(self.worker,^{
        NSString *serial=cableID();
        onMain(^{
            self.cableBusy=NO;
            if(self.relay!=r||!r.wireless)return;
            r.cableReady=serial.length&&([self.serial hasPrefix:@"wifi:"]||[self.serial isEqual:serial]);
        });
    });
}
-(void)trayAction{
    [self showDesk];
    if(!self.window.attachedSheet&&self.connect.enabled)[self.connect performClick:nil];
}
-(void)installTray{
    self.tray=[NSStatusBar.systemStatusBar statusItemWithLength:NSVariableStatusItemLength];
    self.tray.button.image=[NSImage imageWithSystemSymbolName:@"display.2" accessibilityDescription:@"TabBridge"];
    NSMenu *menu=[NSMenu new];self.tray.menu=menu;menu.autoenablesItems=NO;
    self.trayState=[menu addItemWithTitle:@"TabBridge" action:nil keyEquivalent:@""];self.trayState.enabled=NO;
    [menu addItemWithTitle:@"Open TabBridge" action:@selector(showDesk) keyEquivalent:@""].target=self;
    self.trayToggle=[menu addItemWithTitle:@"Connect" action:@selector(trayAction) keyEquivalent:@""];self.trayToggle.target=self;
    [menu addItem:NSMenuItem.separatorItem];
    [menu addItemWithTitle:@"Quit TabBridge" action:@selector(terminate:) keyEquivalent:@"q"].target=NSApp;
    [self deskTick];
}
-(void)deskTick{
    Relay *r=self.relay;BOOL active=self.live&&r&&!self.testing;
    BOOL wireless=self.wifiMode;
    self.trayState.title=active?(wireless?@"Wi-Fi connected":@"USB-C connected"):@"TabBridge  ·  Standby";
    self.trayToggle.title=self.connect.title;
    self.trayToggle.enabled=self.connect.enabled&&!self.window.attachedSheet&&!self.host.nearby;
    self.tray.button.toolTip=self.releaseTag?@"TabBridge update available":self.trayState.title;
    self.statusIcon.contentTintColor=active?NSColor.systemGreenColor:self.waiting?NSColor.systemOrangeColor:NSColor.controlAccentColor;
    self.headline.stringValue=active?(wireless?@"Connected over Wi-Fi":@"Connected over USB-C"):self.waiting?@"Connecting…":self.deviceID?@"Ready to connect":@"Get started";
    self.homeHint.stringValue=active?@"Use the floating menu on Android for the keyboard, audio and connection controls.":
        wireless?(self.host.trusted?@"Open Viewer on your device, then choose Connect. To use a different device, open My Devices.":@"Join the same private network. Choose Pair over Wi-Fi, then compare the codes on both screens."):
        @"Enable USB debugging, connect a data cable and unlock Android. Install Viewer from Setup.";
    self.smartUSB.hidden=!active||!wireless||!r.cableReady||self.pendingRoute||self.switching;
    self.textShare.enabled=active&&!self.locked&&r.viewerBuild.length&&!self.switching;
    self.textShare.title=r.allowText?@"Turn off shared clipboard":@"Enable shared clipboard…";
    self.health.stringValue=active?[NSString stringWithFormat:@"%d FPS drawn   ·   %.1f Mbps   ·   %@\n%@",r.displayRate,r.mbps,r.nativeActive?@"Native":r.fullApp?@"WebView":@"Browser",r.tier?@"Adapting to link speed":r.settled?@"Still image":@"Live video"]:@"Performance\nConnect to see live measurements.";
    self.deviceVersion.stringValue=active?[NSString stringWithFormat:@"Connected Viewer  ·  %@",r.viewerBuild?:@"Version unavailable"]:@"Viewer version appears when connected.";
    if(self.dashboard.visible)self.gauge.stringValue=active?r.metrics:@"Connect your Android device to see measurements.";
    if(self.weekly.state&&!self.releaseTag&&!self.updating&&NSDate.date.timeIntervalSince1970-[prefs doubleForKey:@"lastReleaseCheck"]>604800)[self checkNow];
    later(1,^{[self deskTick];});
}
-(void)shareText{
    Relay *r=self.relay;
    if(r.allowText){r.allowText=NO;return;}
    if(!r||!self.live||self.locked)return;
    NSAlert *a=[NSAlert new];a.messageText=@"Share clipboard text for this session?";
    a.informativeText=@"The connected Viewer can read or replace Mac clipboard text, including sensitive text. Use only a trusted device. Transfer up to 16 KB at a time using the Android menu. Access ends on disconnect or lock.";
    [a addButtonWithTitle:@"Cancel"];[a addButtonWithTitle:@"Allow for session"];
    if([a runModal]==NSAlertSecondButtonReturn&&self.relay==r&&!self.locked&&!r.ended)r.allowText=YES;
}
-(void)performance{
    if(self.window.attachedSheet)return;
    self.dashboard=[[NSPanel alloc]initWithContentRect:NSMakeRect(0,0,468,280) styleMask:NSWindowStyleMaskTitled backing:NSBackingStoreBuffered defer:NO];
    self.dashboard.releasedWhenClosed=NO;self.dashboard.title=@"Performance";
    TBPage *page=[[TBPage alloc]initWithFrame:NSMakeRect(0,0,468,280)];self.dashboard.contentView=page;
    tbSymbol(page,@"waveform.path.ecg",22,20);tbLabel(page,@"Live performance",57,17,359,28,19,YES);
    self.gauge=tbLabel(page,self.live?self.relay.metrics:@"Connect a device to see measurements.",22,61,424,91,14,YES);
    tbLabel(page,@"FPS measures draws, so a still screen can show zero. ACK includes delivery and the Viewer’s reply. Skipped captures are superseded before encoding, not packet loss.",22,157,424,68,13,NO);
    [self action:@"Done" on:page x:338 y:231 w:109 call:@selector(closeDashboard)].keyEquivalent=@"\r";
    [self.window beginSheet:self.dashboard completionHandler:nil];
}
-(void)closeDashboard{[self.window endSheet:self.dashboard];self.dashboard=nil;}
-(void)troubleshoot{
    NSAlert *a=[NSAlert new];a.messageText=@"Connection check";
    a.informativeText=[NSString stringWithFormat:@"Screen capture  ·  %@\nTouch control  ·  %@\nUSB tools  ·  %@\nAudio driver  ·  %@\n\n%@\n\nFor silent audio, choose TabBridge in Sound settings. For blurry text, use Auto and Crisp & Clear.",
        CGPreflightScreenCaptureAccess()?@"Ready":@"Allow in Setup → Screen recording",AXIsProcessTrusted()?@"Ready":@"Audio & Touch → Fix permission",adbPath()?@"Ready":@"Install from USB-C setup",tbTablet()?@"Installed":@"Optional",
        self.wifiMode?@"Open Viewer on the same private network. Select the saved device on the Mac, close My Devices and retry.":@"Unlock Android and check USB debugging. Approve this Mac and use a data cable."];
    [a addButtonWithTitle:@"Done"];[a addButtonWithTitle:@"More help"];
    if([a runModal]==NSAlertSecondButtonReturn)[self guide];
}
-(void)bugReport{
    NSAlert *a=[NSAlert new];a.messageText=@"Report a problem";
    NSString *summary=[NSString stringWithFormat:@"TabBridge 1.1.0 · %@\n%@ · Viewer %@\n%@",NSProcessInfo.processInfo.operatingSystemVersionString,self.wifiMode?@"Wi-Fi":@"USB-C",self.relay.viewerBuild?:@"unknown",self.live?self.relay.metrics:@"Disconnected"];
    a.informativeText=[summary stringByAppendingString:@"\n\nCopy these details and add steps to reproduce. GitHub issues are public. Review your report before submitting."];
    [a addButtonWithTitle:@"Cancel"];[a addButtonWithTitle:@"Copy diagnostics"];[a addButtonWithTitle:@"Open GitHub"];
    NSInteger choice=[a runModal];
    if(choice==NSAlertSecondButtonReturn){[NSPasteboard.generalPasteboard clearContents];[NSPasteboard.generalPasteboard setString:summary forType:NSPasteboardTypeString];}
    if(choice==NSAlertThirdButtonReturn)[NSWorkspace.sharedWorkspace openURL:[NSURL URLWithString:@"https://github.com/Ashish206/TabBridge/issues/new/choose"]];
}
-(void)checkNow{
    if(self.updating)return;
    if(self.releaseTag){[NSWorkspace.sharedWorkspace openURL:[NSURL URLWithString:@"https://github.com/Ashish206/TabBridge#downloads"]];return;}
    self.updating=YES;self.checkRelease.enabled=NO;self.updateLabel.stringValue=@"Checking GitHub…";
    [prefs setDouble:NSDate.date.timeIntervalSince1970 forKey:@"lastReleaseCheck"];
    NSMutableURLRequest *req=[NSMutableURLRequest requestWithURL:[NSURL URLWithString:@"https://raw.githubusercontent.com/Ashish206/TabBridge/main/downloads/SHA256SUMS.txt"] cachePolicy:NSURLRequestReloadIgnoringLocalCacheData timeoutInterval:10];
    [req setValue:@"TabBridge/1.1.0" forHTTPHeaderField:@"User-Agent"];
    [[[NSURLSession sharedSession] dataTaskWithRequest:req completionHandler:^(NSData *data,NSURLResponse *res,NSError *error){
        NSString *tag=tbPublishedVersion(data);
        onMain(^{
            self.updating=NO;self.checkRelease.enabled=YES;
            if(error||!([res isKindOfClass:NSHTTPURLResponse.class]&&[(NSHTTPURLResponse*)res statusCode]==200)||![tag isKindOfClass:NSString.class])self.updateLabel.stringValue=@"Couldn’t check GitHub. Try again.";
            else if(tbNewRelease(tag,@"1.1.0")){
                self.releaseTag=tag;self.checkRelease.title=@"View release…";self.updateLabel.stringValue=[@"Available  ·  " stringByAppendingString:tag];
                [self.sections setLabel:@"Support •" forSegment:4];self.tray.button.toolTip=@"TabBridge update available";
            }else self.updateLabel.stringValue=@"1.1.0  ·  No newer stable release";
        });
    }] resume];
}
