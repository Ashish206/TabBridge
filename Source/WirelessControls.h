// The paired Wi-Fi listener can also be staged while a USB desktop stays live.
-(BOOL)wifiMode{return self.relay?self.relay.wireless:self.transport.indexOfSelectedItem==1;}
-(void)mainChange{
    if(self.primary.state){
        NSAlert *alert=[NSAlert new];alert.messageText=@"Share this Mac’s main display over Wi-Fi?";
        alert.informativeText=@"The paired device can see the active main desktop, including your windows and notifications. Tablet audio is a separate setting. This choice is remembered until you turn it off.";
        [alert addButtonWithTitle:@"Cancel"];[alert addButtonWithTitle:@"Share main screen"];
        if([alert runModal]!=NSAlertSecondButtonReturn)self.primary.state=NO;
    }
    [prefs setBool:self.primary.state forKey:@"wifiMain"];tbRemember(prefs,NO);[self refresh];
}
-(void)loginChange{
    NSError *e=nil;
    if(self.login.state)[SMAppService.mainAppService registerAndReturnError:&e];
    else [SMAppService.mainAppService unregisterAndReturnError:&e];
    self.login.state=SMAppService.mainAppService.status==SMAppServiceStatusEnabled;
    if(e||SMAppService.mainAppService.status==SMAppServiceStatusRequiresApproval){
        [self say:@"Check Login Items" detail:e.localizedDescription?:@"Allow TabBridge in Login Items."];[SMAppService openSystemSettingsLoginItems];
    }
}
-(void)touchChange{
    [prefs setBool:self.touchBox.state forKey:@"allowTouch"];
    self.relay.touch=self.touchBox.state&&!self.locked;[self reportAudio];
    if(self.touchBox.state&&!AXIsProcessTrusted()){
        [self say:@"Allow touch control" detail:@"Turn on TabBridge under Privacy & Security → Accessibility. Then reconnect the Viewer."];
        AXIsProcessTrustedWithOptions((__bridge CFDictionaryRef)@{(__bridge id)kAXTrustedCheckOptionPrompt:@YES});
    }
}
-(void)changeTransport{
    self.resumeKey=nil;self.requestUntil=0;self.pairSerial=nil;
    if(self.relay){self.relay.joinUntil=0;self.switchMessage=nil;[self refresh];return;}
    [prefs setBool:self.wifiMode forKey:@"wifiEnabled"];
    self.skipAuto=YES;[self.host stop];self.host=nil;
    self.deviceID=nil;self.tabletAudio.state=NO;self.panelHz=0;self.panelSize=CGSizeZero;self.edited=NO;
    [self configureOptions:nil];[self ready];
    if(self.wifiMode)[self armWifi];else [self probe];
}
-(void)wifiStatus{
    if(!self.wifiMode||self.relay||self.waiting||self.host.nearby)return;
    [self refresh];
    if(!self.host){[self say:@"Waiting for a private network" detail:@"Join a local Wi-Fi or Ethernet network. Check Local Network permission for TabBridge."];return;}
    if(self.host.trusted){
        [self say:@"Ready for your device" detail:[NSString stringWithFormat:@"Tap Connect in Viewer or open Setup → My Devices.\n%@  ·  Encrypted Wi-Fi  ·  %@\n%@",self.host.ip,self.touchBox.state?(AXIsProcessTrusted()?@"Touch ready":@"Touch permission needed"):@"Touch off",self.primary.state?@"Your main screen will be shared.":@"Only the extended desktop will be shared."]];
    }else [self say:@"Pair without a cable" detail:@"Install the Viewer APK on Android. Join the same Wi-Fi, click Pair over Wi-Fi below and select this Mac in the Viewer. For wired setup, use Setup → Pair via USB."];
}
-(void)armWifi{
    if((!self.wifiMode&&!self.switching)||self.host||self.inSleep)return;
    NSString *serial=[prefs stringForKey:@"wifiSerial"];
    if(serial&&!self.deviceID){
        [self identify:serial model:[prefs stringForKey:@"wifiModel"]?:@"Android" panel:CGSizeMake([prefs integerForKey:@"wifiW"],[prefs integerForKey:@"wifiH"]) hz:(int)[prefs integerForKey:@"wifiRate"]];
    }else if(!serial&&!self.relay)self.deviceLabel.stringValue=@"Private Wi-Fi   ·   My Devices";
    TBHost *host=[TBHost new];host.trusted=[prefs dataForKey:@"wifiKey"];
    __weak typeof(self) weak=self;__weak TBHost *ref=host;
    host.command=^(NSString *op,int fd,NSData *key){[weak wifiCommand:op socket:fd host:ref verified:key];};
    host.acceptNearby=^BOOL(TBNearby *request){
        __block BOOL ok=NO;
        dispatch_sync(dispatch_get_main_queue(),^{ok=[weak acceptDirect:request host:ref];});
        return ok;
    };
    if([host listen:[support() stringByAppendingPathComponent:@"Wireless"]])self.host=host;
    [self wifiStatus];
}
-(void)wifiTick{
    later(4,^{[self wifiTick];});
    if(!self.wifiMode||self.inSleep||self.switching)return;
    if(self.host&&![self.host.ip isEqual:tbAddress(NULL)]){
        if(self.relay){if(self.live)[self allowRecovery];else [self clear];}[self.host stop];self.host=nil;
    }
    if(!self.host)[self armWifi];
    if(self.requestUntil&&NSProcessInfo.processInfo.systemUptime>=self.requestUntil){self.requestUntil=0;[self wifiStatus];}
    if(self.pairSerial&&NSProcessInfo.processInfo.systemUptime>self.host.expires){[self restoreSelected];}
    if(self.touchBox.state&&self.host.trusted&&!self.relay&&AXIsProcessTrusted()&&[self.detail.stringValue containsString:@"Touch permission needed"])[self wifiStatus];
}
-(void)pairWifi{
    if(self.host.nearby)return;
    if(!self.host){[self armWifi];return;}
    if(self.host.ticket||self.relay||self.installBusy)return;
    if(!adbPath()){[self setupUSB];return;}
    self.waiting=YES;[self refresh];TBHost *host=self.host;
    [self say:@"Checking wired device…" detail:@"Keep your device unlocked and connected to the same network."];
    dispatch_async(self.worker,^{
        NSString *serial=cableID();BOOL ok=NO;NSString *model=device(&ok);
        CGSize panel=serial?panelPixels(serial):CGSizeZero;
        int hz=serial?panelRate(serial):0;
        if(!ok||!serial||!hasViewer(serial)||![serial isEqual:cableID()]||!panel.width||host.stopped){
            onMain(^{self.waiting=NO;[self refresh];[self say:@"Check the USB device" detail:@"Connect one authorized device and install the current Viewer first."];});return;
        }
        onMain(^{
            if(host!=self.host||self.locked||self.inSleep||self.relay){self.waiting=NO;[self refresh];return;}
            self.requestUntil=0;host.trusted=nil;self.pairSerial=serial;self.pairModel=model;self.pairPanel=panel;self.pairRate=hz;
            NSString *ticket=tbRandom();host.expires=NSProcessInfo.processInfo.systemUptime+90;host.ticket=ticket;
            [self say:@"Pairing over Wi-Fi…" detail:@"Confirm the request in TabBridge Viewer on your Android device within 90 seconds."];
            dispatch_async(self.worker,^{
                BOOL success=NO;
                NSString *msg=pairedUSB(serial,@[@"shell",@"am",@"start",@"-S",@"-n",@"local.tabbridge.viewer/.Viewer",@"--es",@"pairHost",host.ip,@"--es",@"pin",host.pin,@"--es",@"ticket",ticket],&success);
                BOOL fail=!success||[msg containsString:@"Error"];
                onMain(^{self.waiting=NO;[self refresh];
                    if(fail&&self.host==host&&[host.ticket isEqual:ticket]){[self restoreSelected];[self say:@"Could not open Viewer" detail:@"Unlock the device and update Viewer."];}}
                );
            });
        });
    });
}
-(void)wifiCommand:(NSString*)op socket:(int)fd host:(TBHost*)host verified:(NSData*)key{
    __block NSString *response=@"BUSY";__block Relay *target=nil;
    dispatch_sync(dispatch_get_main_queue(),^{
        if(!host||![key isEqual:host.trusted]||self.host!=host||host.stopped||(!self.wifiMode&&!self.switching)||self.inSleep)return;
        if(self.relay.enrollment){
            if([op isEqual:@"PAIRED"]&&!self.locked&&self.switching&&!self.relay.wireless&&host.trusted)response=@"PAIRED";
            return;
        }
        if([op isEqual:@"PAIRED"]&&self.pairSerial&&!self.locked&&!self.relay){
            [prefs setObject:host.trusted forKey:@"wifiKey"];[prefs setObject:self.pairSerial forKey:@"wifiSerial"];
            [prefs setObject:self.pairModel forKey:@"wifiModel"];
            [prefs setInteger:self.pairPanel.width forKey:@"wifiW"];[prefs setInteger:self.pairPanel.height forKey:@"wifiH"];[prefs setInteger:self.pairRate forKey:@"wifiRate"];
            [self savePair];[self identify:self.pairSerial model:self.pairModel panel:self.pairPanel hz:self.pairRate];
            self.pairSerial=nil;[self wifiStatus];response=@"PAIRED";return;
        }
        if(![[prefs dataForKey:@"wifiKey"] isEqual:host.trusted])return;
        if([op isEqual:@"STATUS"]||[op isEqual:@"STATUS41"]){
            if(self.devicePanel||self.installBusy||self.waiting||self.host.nearby){response=@"BUSY";return;}
            if([op isEqual:@"STATUS41"]&&!self.locked&&!self.relay&&self.requestUntil>NSProcessInfo.processInfo.systemUptime&&CGPreflightScreenCaptureAccess()){
                self.requestUntil=0;response=@"CONNECT41";return;
            }
            response=self.locked?@"LOCKED":self.relay?@"ACTIVE":CGPreflightScreenCaptureAccess()?@"ONLINE":@"PERMISSION";return;}
        if(self.locked)return;
        if([op hasPrefix:@"PROBE "]){
            response=[self.relay.candidate probe:[op substringFromIndex:6] wifi:YES now:NSProcessInfo.processInfo.systemUptime]?:@"BUSY";
            return;
        }
        BOOL resume=[op hasPrefix:@"RESUME "];
        if(resume){
            NSString *prior=[op substringFromIndex:7];
            BOOL live=self.relay.wireless&&[self.relay.key isEqual:prior]&&self.live&&!self.switching;
            if(!live&&(self.relay||!tbCanResume(self.resumeKey,prior,self.resumeOwner,host.trusted,self.resumeUntil,NSProcessInfo.processInfo.systemUptime))){response=@"STOP";return;}
        }
        if([op isEqual:@"START"]||resume){
            if(self.installBusy||self.waiting||self.devicePanel||self.host.nearby||self.switching||!CGPreflightScreenCaptureAccess())return;self.requestUntil=0;
            if(self.relay.wireless)[self clear];if(self.relay)return;self.resumeKey=nil;
            Relay *r=[Relay new];r.sharp=YES;r.adaptive=YES;r.wireless=YES;r.sharingMain=self.primary.state;
            self.relay=r;self.testing=NO;self.fallback=NO;self.openingApp=NO;self.serial=self.deviceID;self.model=[prefs stringForKey:@"wifiModel"];
            [self refresh];[self startScreen:r panel:self.panelSize hz:self.panelHz model:self.model];
            if(self.relay==r)response=[@"WAIT " stringByAppendingString:r.key];return;
        }
        Relay *r=self.relay;if(!r||(!r.wireless&&!r.candidate.probed)||r.ended)return;
        if([op isEqual:[@"READY " stringByAppendingString:r.key]])response=r.prepared?(r.preferNative?@"NATIVE":@"WEB"):@"WAIT";
        if(!self.switching&&[op isEqual:[@"END " stringByAppendingString:r.key]]){[self clear];[self wifiStatus];response=@"DONE";}
        if(r.prepared&&[op isEqual:[@"PIPE " stringByAppendingString:r.key]]){target=r;response=@"OPEN";}
    });
    if(sendString(fd,[response stringByAppendingString:@"\n"])&&target&&!target.ended)[target handle:fd];
}
-(void)screenLocked:(NSNotification*)n{
    if(self.switching)[self endCandidate:self.relay success:NO reason:nil];
    self.resumeKey=nil;self.relay.allowText=NO;self.locked=YES;self.requestUntil=0;if(self.pairSerial)[self restoreSelected];[self cancelNearby];[self releaseAudio];[self.power stop];
    if(self.relay.wireless){[self finish:@"Mac locked" detail:@"Unlock your session on the Mac, then reconnect the device."];}
    else self.relay.touch=NO;
}
-(void)screenUnlocked:(NSNotification*)n{
    self.locked=NO;[self reportAudio];self.relay.touch=self.touchBox.state;[self wifiStatus];
}
