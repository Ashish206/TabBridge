-(void)savePair{
    tbRemember(prefs,YES);self.primary.state=[prefs boolForKey:@"wifiMain"];self.requestUntil=0;
    tbHistory(prefs,[prefs stringForKey:@"wifiModel"],@"Paired",[prefs dataForKey:@"wifiKey"]);
}
-(void)restoreSelected{
    self.requestUntil=0;self.pairSerial=nil;
    TBHost *h=self.host;
    @synchronized(h){h.ticket=nil;h.trusted=[prefs dataForKey:@"wifiKey"];}
    self.primary.state=[prefs boolForKey:@"wifiMain"];
    if(!self.relay&&self.wifiMode){
        NSString *serial=[prefs stringForKey:@"wifiSerial"];
        if(serial)[self identify:serial model:[prefs stringForKey:@"wifiModel"]?:@"Android" panel:CGSizeMake([prefs integerForKey:@"wifiW"],[prefs integerForKey:@"wifiH"]) hz:(int)[prefs integerForKey:@"wifiRate"]];
        else{self.deviceID=nil;self.panelHz=0;self.panelSize=CGSizeZero;self.deviceLabel.stringValue=@"Private Wi-Fi";[self configureOptions:nil];}
    }
    [self refresh];[self wifiStatus];
}
-(void)closeDevices{
    if(self.devicePanel){[self.window endSheet:self.devicePanel];self.devicePanel=nil;}
}
-(void)openDevices{
    if(self.window.attachedSheet||self.waiting||self.installBusy||self.host.nearby||self.switching)return;
    NSSize s=NSMakeSize(MIN(540,self.window.screen.visibleFrame.size.width-24),MIN(510,self.window.screen.visibleFrame.size.height-85));
    self.devicePanel=[[NSPanel alloc]initWithContentRect:NSMakeRect(0,0,s.width,s.height) styleMask:NSWindowStyleMaskTitled|NSWindowStyleMaskClosable backing:NSBackingStoreBuffered defer:NO];
    self.devicePanel.releasedWhenClosed=NO;self.devicePanel.title=@"My Devices";
    TBPage *body=[[TBPage alloc]initWithFrame:NSMakeRect(0,0,s.width,s.height)];self.devicePanel.contentView=body;
    self.deviceTabs=[NSSegmentedControl segmentedControlWithLabels:@[@"Saved devices",@"History"] trackingMode:NSSegmentSwitchTrackingSelectOne target:self action:@selector(drawDevices)];
    self.deviceTabs.frame=NSMakeRect(16,14,254,30);self.deviceTabs.selectedSegment=0;[body addSubview:self.deviceTabs];
    NSButton *add=[self action:@"＋ Add device" on:body x:s.width-161 y:12 w:146 call:@selector(addDevice)];
    add.enabled=!self.host.ticket;
    self.deviceScroll=[[NSScrollView alloc]initWithFrame:NSMakeRect(0,55,s.width,s.height-118)];
    self.deviceScroll.hasVerticalScroller=YES;self.deviceScroll.autohidesScrollers=YES;self.deviceScroll.drawsBackground=NO;[body addSubview:self.deviceScroll];
    self.clearHistoryButton=[self action:@"Clear history…" on:body x:12 y:s.height-49 w:146 call:@selector(clearHistory)];
    [self action:@"Done" on:body x:s.width-114 y:s.height-49 w:99 call:@selector(closeDevices)].keyEquivalent=@"\r";
    [self drawDevices];[self.window beginSheet:self.devicePanel completionHandler:nil];
}
-(void)drawDevices{
    BOOL history=self.deviceTabs.selectedSegment==1;
    NSArray *list=history?([prefs arrayForKey:@"history41"]?:@[]):tbSaved(prefs);
    self.clearHistoryButton.hidden=!history||!list.count;
    int w=self.deviceScroll.contentSize.width-16,y=12;
    TBPage *page=[[TBPage alloc]initWithFrame:NSMakeRect(0,0,w,80)];
    NSString *hint=history?@"The last 50 events stay on this Mac.":@"Open the Viewer on the same Wi-Fi, then click Connect. Only one device can use the display at a time.";
    if(!list.count)hint=history?@"Your connections will appear here.":@"Click Add device, then choose Pair over Wi-Fi in the Android Viewer. No USB cable needed.";
    tbLabel(page,hint,21,y,w-36,47,13,NO);y+=50;
    for(NSDictionary *row in list){
        TBPage *card=[[TBPage alloc]initWithFrame:NSMakeRect(15,y,w-26,history?70:88)];card.card=YES;[page addSubview:card];
        NSData *key=row[@"wifiKey"];BOOL selected=[key isEqual:[prefs dataForKey:@"wifiKey"]];
        NSDate *stamp=history?row[@"at"]:row[@"last"]?:row[@"added"];
        NSString *date=stamp?[NSDateFormatter localizedStringFromDate:stamp dateStyle:NSDateFormatterMediumStyle timeStyle:NSDateFormatterShortStyle]:@"";
        tbSymbol(card,history?@"clock":selected?@"checkmark.circle.fill":@"ipad",14,18);
        int avail=w-(history?94:246);
        NSTextField *title=tbLabel(card,history?row[@"name"]:row[@"wifiModel"]?:@"Android",48,12,avail,22,15,YES);
        title.maximumNumberOfLines=1;title.lineBreakMode=NSLineBreakByTruncatingTail;
        if(history){
            tbLabel(card,[NSString stringWithFormat:@"%@   ·   %@",row[@"event"],date],48,37,avail,23,12,NO);
        }else{
            NSString *shortID=[tbDeviceTag(key) substringToIndex:6].uppercaseString;
            tbLabel(card,[NSString stringWithFormat:@"%@  ·  %@ × %@  ·  %@",selected?@"Selected":@"Saved",row[@"wifiW"]?:@"–",row[@"wifiH"]?:@"–",shortID],48,36,avail,19,12,NO);
            tbLabel(card,stamp?[NSString stringWithFormat:@"%@ %@",row[@"last"]?@"Last used":@"Added",date]:@"Saved before this update",48,57,avail,21,12,NO);
            NSButton *rename=[self action:@"Rename…" on:card x:w-184 y:47 w:100 call:@selector(renameSaved:)];
            rename.identifier=tbDeviceTag(key);rename.enabled=!self.host.ticket;
            NSButton *use=[self action:selected&&self.relay.wireless?@"In use":@"Connect" on:card x:w-184 y:10 w:100 call:@selector(selectSaved:)];
            use.identifier=tbDeviceTag(key);use.enabled=!(selected&&self.relay.wireless)&&!self.host.ticket;
            NSButton *del=[NSButton buttonWithImage:[NSImage imageWithSystemSymbolName:@"trash" accessibilityDescription:@"Forget device"] target:self action:@selector(removeSaved:)];
            del.frame=NSMakeRect(w-78,28,37,29);del.bordered=NO;del.contentTintColor=NSColor.systemRedColor;del.identifier=use.identifier;del.toolTip=@"Forget this device";del.enabled=!(selected&&self.relay)&&!self.host.ticket;[card addSubview:del];
        }
        y+=history?78:96;
    }
    [page setFrameSize:NSMakeSize(w,MAX(y+8,self.deviceScroll.contentSize.height))];self.deviceScroll.documentView=page;
}
-(NSDictionary*)rowFor:(NSButton*)sender{
    for(NSDictionary *row in tbSaved(prefs))if([tbDeviceTag(row[@"wifiKey"]) isEqual:sender.identifier])return row;
    return nil;
}
-(void)renameSaved:(NSButton*)sender{
    NSDictionary *row=[self rowFor:sender];if(!row)return;
    NSAlert *a=[NSAlert new];a.messageText=@"Name this device";a.informativeText=@"Choose a name you’ll recognize. This stays on this Mac.";
    NSTextField *field=[[NSTextField alloc]initWithFrame:NSMakeRect(0,0,276,26)];field.stringValue=row[@"wifiModel"]?:@"";
    a.accessoryView=field;a.window.initialFirstResponder=field;[a addButtonWithTitle:@"Save"];[a addButtonWithTitle:@"Cancel"];
    if([a runModal]!=NSAlertFirstButtonReturn)return;
    NSString *name=[field.stringValue stringByTrimmingCharactersInSet:NSCharacterSet.whitespaceAndNewlineCharacterSet];
    if(!name.length||name.length>36){NSBeep();return;}
    row=[self rowFor:sender];if(!row)return;
    NSMutableArray *all=[tbSaved(prefs) mutableCopy];NSMutableDictionary *copy=[row mutableCopy];copy[@"wifiModel"]=name;
    all[[all indexOfObject:row]]=copy;[prefs setObject:all forKey:@"devices41"];
    if([row[@"wifiKey"] isEqual:[prefs dataForKey:@"wifiKey"]]){
        [prefs setObject:name forKey:@"wifiModel"];
        if(self.wifiMode){self.model=name;if(!self.relay)[self restoreSelected];else self.deviceLabel.stringValue=name;}
    }
    [self drawDevices];
}
-(void)clearHistory{
    NSAlert *a=[NSAlert new];a.messageText=@"Clear connection history?";a.informativeText=@"Pairings will stay saved.";
    [a addButtonWithTitle:@"Cancel"];[a addButtonWithTitle:@"Clear history"];
    if([a runModal]!=NSAlertSecondButtonReturn)return;
    [prefs removeObjectForKey:@"history41"];
    NSMutableArray *rows=[NSMutableArray array];
    for(NSDictionary *row in tbSaved(prefs)){NSMutableDictionary *r=[row mutableCopy];[r removeObjectForKey:@"last"];[rows addObject:r];}
    [prefs setObject:rows forKey:@"devices41"];[self drawDevices];
}
-(void)removeSaved:(NSButton*)sender{
    NSDictionary *row=[self rowFor:sender];NSData *key=row[@"wifiKey"];if(!key||self.locked||self.host.ticket)return;
    NSAlert *a=[NSAlert new];a.messageText=[NSString stringWithFormat:@"Forget %@?",row[@"wifiModel"]];
    a.informativeText=@"This removes its Wi-Fi access and paired history on this Mac. All other saved devices stay paired.";
    [a addButtonWithTitle:@"Cancel"];[a addButtonWithTitle:@"Forget"];
    if([a runModal]!=NSAlertSecondButtonReturn||self.locked||self.host.ticket||self.switching)return;
    BOOL selected=[key isEqual:[prefs dataForKey:@"wifiKey"]];if(selected&&self.relay)return;
    tbForgetKey(prefs,key);if(selected)[self restoreSelected];[self drawDevices];
}
-(BOOL)prepareSelection{
    if(self.locked||self.inSleep||self.waiting||self.installBusy||self.switching||self.host.nearby||self.host.ticket)return NO;
    self.resumeKey=nil;
    if(self.relay){
        NSAlert *a=[NSAlert new];a.messageText=@"Disconnect the current display?";
        a.informativeText=@"Keep this Mac in view to complete the switch. Your saved devices will stay paired.";
        [a addButtonWithTitle:@"Cancel"];[a addButtonWithTitle:@"Disconnect & continue"];
        if([a runModal]!=NSAlertSecondButtonReturn||self.locked||self.switching||self.waiting)return NO;
        [self clear];
    }
    [self closeDevices];
    if(!self.wifiMode){[self.transport selectItemAtIndex:1];[self changeTransport];}
    if(!self.host)[self armWifi];
    if(!self.host){[self wifiStatus];return NO;}
    return YES;
}
-(void)addDevice{if([self prepareSelection])[self directPair];}
-(void)selectSaved:(NSButton*)sender{
    NSDictionary *row=[self rowFor:sender];if(!row||![self prepareSelection])return;
    tbActivate(prefs,row);[self restoreSelected];
    [self requestViewer];
}
-(void)requestViewer{
    if(!self.host.trusted||self.locked||self.inSleep||self.relay||self.host.nearby)return;
    NSDictionary *row=tbFind(prefs,self.host.trusted);
    if(!row)return;
    if(!CGPreflightScreenCaptureAccess()){[self request];return;}
    self.requestUntil=NSProcessInfo.processInfo.systemUptime+30;
    [self say:[@"Ready for " stringByAppendingString:row[@"wifiModel"]] detail:@"Open Viewer 1.1.0 on your device within 30 seconds or tap Connect in the Viewer. No pairing code needed."];
}
-(void)installDriver{
    if(tbTablet()){self.driverButton.enabled=NO;self.driverButton.title=@"Audio driver installed";return;}
    NSURL *url=[NSBundle.mainBundle URLForResource:@"TabBridgeAudio" withExtension:@"pkg"];
    NSAlert *a=[NSAlert new];
    if(!url){a.messageText=@"Driver package missing";a.informativeText=@"Reinstall the complete Mac app.";[a runModal];return;}
    a.messageText=@"Install TabBridge Audio?";
    a.informativeText=@"macOS Installer will ask an administrator to install a Core Audio plug-in for all users. This adds TabBridge to Sound → Output and Input. You may need to restart the Mac. Connect on Android shares the mic if you grant permission.";
    [a addButtonWithTitle:@"Open Installer"];[a addButtonWithTitle:@"Cancel"];
    if([a runModal]!=NSAlertFirstButtonReturn)return;
    if([NSWorkspace.sharedWorkspace openURL:url])[self say:@"Finish in macOS Installer" detail:@"After installation, open Sound settings. If TabBridge is missing, restart your Mac when convenient."];
    else [self say:@"Installer could not open" detail:@"Check the Mac app package and try again."];
}
-(void)applicationDidBecomeActive:(NSNotification*)n{
    BOOL active=tbTablet()!=0;
    self.driverButton.enabled=!active;
    self.driverButton.title=active?@"Audio driver installed":@"Install audio driver…";
}
