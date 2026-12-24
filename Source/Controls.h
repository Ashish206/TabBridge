// Native control layout and per-device choices. Included inside Bridge.
-(NSDictionary*)choices{
    return @{@"width":@(self.mode.selectedItem.tag),@"fps":@(self.rates.selectedItem.tag),
        @"scale":@(self.scale.indexOfSelectedItem),@"clear":@(self.crispBox.state==NSControlStateValueOn),
        @"native":@(self.renderer.indexOfSelectedItem==1),@"left":@(self.side.indexOfSelectedItem==1)};
}
-(void)scaleOptions{
    CGSize s=tbCanvas(self.panelSize,(int)self.mode.selectedItem.tag);
    self.scale.autoenablesItems=NO;
    [self.scale itemAtIndex:2].enabled=tbRetina(s,2);
    if(!self.scale.selectedItem.enabled)[self.scale selectItemAtIndex:0];
    TBDesktop d=tbDesktop(self.panelSize,(int)self.mode.selectedItem.tag,(int)self.scale.indexOfSelectedItem);
    if(self.panelSize.width)self.mode.toolTip=[NSString stringWithFormat:@"Workspace %.0f × %.0f points. Mac renders %.0f × %.0f pixels. Output %.0f × %.0f pixels.",d.points.width,d.points.height,d.backing.width,d.backing.height,d.output.width,d.output.height];
    [self.scale itemAtIndex:0].title=tbRetina(s,0)?@"Auto 2×":@"Auto 1×";
}
-(void)configureOptions:(NSDictionary*)options{
    [self.mode removeAllItems];[self.rates removeAllItems];
    CGSize size=self.panelSize.width?self.panelSize:CGSizeMake(3840,2160);
    for(NSNumber *number in tbWidths(size)){
        int width=number.intValue;
        CGSize s=tbCanvas(size,width);
        NSString *name=[NSString stringWithFormat:@"%.0f × %.0f",s.width,s.height];
        if(!self.panelSize.width)name=width?[NSString stringWithFormat:@"%d px wide",width]:@"Auto";
        else if(!width)name=[@"Auto · " stringByAppendingString:name];
        [self.mode addItemWithTitle:name];self.mode.lastItem.tag=width;
    }
    if(![self.mode selectItemWithTag:[options[@"width"] integerValue]])[self.mode selectItemAtIndex:0];
    for(NSNumber *number in @[@0,@30,@60,@90,@120]){
        int fps=number.intValue;
        if(fps&&self.panelHz&&fps>tbRate(self.panelHz,0))continue;
        NSString *name=fps?[NSString stringWithFormat:@"%d FPS",fps]:
            (self.deviceID?[NSString stringWithFormat:@"Auto · %d",tbRate(self.panelHz,0)]:@"Auto");
        [self.rates addItemWithTitle:name];self.rates.lastItem.tag=fps;
    }
    if(![self.rates selectItemWithTag:[options[@"fps"] integerValue]])[self.rates selectItemAtIndex:0];
    [self.scale selectItemAtIndex:MIN(2,MAX(0,[options[@"scale"] integerValue]))];
    [self scaleOptions];
    self.crispBox.state=(!options[@"clear"]||[options[@"clear"] boolValue])?NSControlStateValueOn:NSControlStateValueOff;
    [self.renderer selectItemAtIndex:[options[@"native"] boolValue]?1:0];
    [self.side selectItemAtIndex:(!options[@"left"]||[options[@"left"] boolValue])?1:0];
}
-(void)identify:(NSString*)serial model:(NSString*)model panel:(CGSize)size hz:(int)hz{
    BOOL same=[self.deviceID isEqual:serial];
    NSDictionary *options=self.edited&&(!self.deviceID||same)?[self choices]:[prefs dictionaryForKey:tbDeviceKey(serial)];
    if(!options&&[serial isEqual:self.paired]&&[prefs objectForKey:@"left"])options=@{@"left":@([prefs boolForKey:@"left"])};
    self.deviceID=serial;self.panelSize=size;self.panelHz=hz;
    self.tabletAudio.state=[prefs boolForKey:[self soundKey]];self.tabletAudio.enabled=YES;[self reportAudio];
    NSString *pixels=size.width?[NSString stringWithFormat:@"%.0f × %.0f",size.width,size.height]:@"Size unavailable";
    NSString *rate=hz?[NSString stringWithFormat:@"up to %d Hz",hz]:@"refresh unknown";
    self.deviceLabel.stringValue=[NSString stringWithFormat:@"%@   ·   %@   ·   %@",model,pixels,rate];
    [self configureOptions:options];
    self.edited=NO;
}
-(void)changed{
    [self scaleOptions];self.edited=YES;
    if(self.live)self.edited=![[self choices] isEqual:self.applied];
    [self refresh];
    if(!self.live&&self.deviceID){
        if(self.wifiMode){[self wifiStatus];return;}
        [self say:@"Device ready" detail:self.renderer.indexOfSelectedItem?
        @"Native (Experimental) uses the same Viewer. Install the latest Viewer once. Frame rate may vary.":
        @"WebView is recommended for smooth 120 FPS playback. Click Connect to start."];
    }
}
-(void)resetSettings{
    NSInteger position=self.side.indexOfSelectedItem;
    [self configureOptions:nil];[self.side selectItemAtIndex:position];[self changed];
}
-(void)applySettings{
    if(self.host.nearby){[self cancelNearby];return;}
    if(self.pendingRoute){
        if(!self.switching){self.relay.joinUntil=0;self.switchMessage=nil;
            [self.transport selectItemAtIndex:self.relay.wireless?1:0];[self refresh];}
        return;
    }
    if(!self.live||self.testing||!self.edited||self.testTime)return;
    if(self.relay.wireless){
        [prefs setObject:[self choices] forKey:tbDeviceKey(self.serial)];[self allowRecovery];[self wifiStatus];return;
    }
    self.applySerial=self.serial;
    [self clear];[self begin:NO];
}
-(void)probe{
    if(self.wifiMode||self.relay||self.waiting||!adbPath())return;
    self.waiting=YES;[self refresh];
    [self say:@"Checking USB…" detail:@"Unlock the Android device and approve this Mac."];
    dispatch_async(self.worker,^{
        BOOL ok;NSString *serial=cableID();NSString *model=device(&ok);
        CGSize size=ok&&serial?panelPixels(serial):CGSizeZero;
        int hz=ok&&serial?panelRate(serial):0;
        if(ok&&(!serial||![serial isEqual:cableID()])){ok=NO;model=@"Connect one authorized USB device and try again.";}
        onMain(^{
            [self ready];
            if(ok){
                [self identify:serial model:model panel:size hz:hz];
                [self say:@"Device ready" detail:@"Choose your settings or keep Auto. Click Connect to extend your desktop."];
            }else{
                self.deviceID=nil;self.tabletAudio.enabled=NO;self.tabletAudio.state=NO;[self reportAudio];self.panelHz=0;self.panelSize=CGSizeZero;
                self.deviceLabel.stringValue=@"Android phones and tablets   ·   USB-C";
                if(!self.edited)[self configureOptions:nil];
                [self say:@"Check the USB connection" detail:model];
            }
        });
    });
}
