-(BOOL)needsPair{
    if(!self.relay||self.relay.wireless)return NO;
    return !tbWiredMatch(prefs,self.serial,self.relay.usbIdentity);
}
-(NSString*)routeLabel{
    if(self.relay.enrollment)return @"Pairing…";
    if(self.switching)return @"Switching…";
    if(self.relay.wireless)return @"Switch to USB-C";
    if(self.relay.wifiAbsent)return @"Connect to Wi-Fi";
    return self.needsPair?@"Pair & switch":@"Switch to Wi-Fi";
}
-(NSString*)routeHelp{
    if(self.relay.wireless)return @"Connect the same device with a USB data cable. Enable USB debugging and allow this Mac. Click Switch to USB-C.";
    if(self.relay.wifiAbsent)return @"Click Connect to Wi-Fi to open settings on Android. Join the same Wi-Fi as your Mac and return to the Viewer. Keep USB connected.";
    return self.needsPair?@"Join the same Wi-Fi as your Mac. Click Pair & switch, then tap Pair on Android. Keep USB connected until the picture returns.":@"Use the same Wi-Fi as your Mac. Click Switch to Wi-Fi. Keep USB connected until the picture returns. Mic sharing stops during a switch.";
}
// Included inside Bridge. All UI and display ownership stay on the main thread.
-(BOOL)pendingRoute{
    return self.relay&&self.relay.wireless!=(self.transport.indexOfSelectedItem==1);
}
-(void)routeMessage:(NSString*)reason{
    self.switchMessage=reason;self.messageUntil=NSProcessInfo.processInfo.systemUptime+10;
    if(reason)[self say:reason detail:@"Your display is still connected."];
}
-(void)removeForward:(NSString*)port serial:(NSString*)serial{
    if(!port||!serial)return;
    dispatch_async(self.worker,^{BOOL done;pairedUSB(serial,@[@"reverse",@"--remove",port],&done);});
}
-(void)endCandidate:(Relay*)r success:(BOOL)success reason:(NSString*)reason{
    if(!self.switching||r!=self.relay)return;
    self.switching=NO;self.switchNumber++;
    @synchronized(r){
        if(success)r.wireless=!r.wireless;
        r.candidate=nil;r.enrollment=nil;r.joinUntil=0;
    }
    self.waiting=NO;
    if(!success&&r.wireless&&[[prefs stringForKey:@"wifiSerial"] hasPrefix:@"wifi:"]){
        [self removeForward:self.forward serial:self.serial];self.forward=nil;
        self.serial=[prefs stringForKey:@"wifiSerial"];
    }
    if(success||r.wireless||self.locked)[self.transport selectItemAtIndex:r.wireless?1:0];
    if(r.wireless){
        [self removeForward:self.forward serial:self.serial];self.forward=nil;
        [r stopUSB];self.openingApp=NO;
    }else{
        [self.host stop];self.host=nil;
        self.openingApp=YES;
        if(success&&self.autoLink.state){self.paired=self.serial;[prefs setObject:self.serial forKey:@"authorizedCable"];}
    }
    if(success){
        if([[prefs stringForKey:@"wifiSerial"] hasPrefix:@"wifi:"]&&![self.serial hasPrefix:@"wifi:"]){
            [prefs setObject:self.serial forKey:@"wifiSerial"];self.deviceID=self.serial;
        }
        tbRemember(prefs,NO);
        tbHistory(prefs,self.model,r.wireless?@"Connected · Wi-Fi":@"Connected · USB-C",[prefs dataForKey:@"wifiKey"]);
        [prefs setBool:r.wireless forKey:@"wifiEnabled"];
        self.lastRepair=0;
    }
    [self refresh];[self routeMessage:reason];
}
-(void)startRoute{
    Relay *r=self.relay;
    if(!r||self.locked||self.inSleep||self.installBusy||self.waiting||self.switching||!self.live||self.testing||self.testTime||!self.pendingRoute)return;
    if(!r.wireless&&r.wifiAbsent){
        r.joinUntil=NSProcessInfo.processInfo.systemUptime+5;
        [self routeMessage:@"Open Wi-Fi settings on the device."];[self refresh];return;
    }
    BOOL enroll=[self needsPair];
    if(!r.wireless&&!enroll){
        NSDictionary *row=tbWiredMatch(prefs,self.serial,r.usbIdentity);
        if(!row)return;
        tbActivate(prefs,row);self.primary.state=[prefs boolForKey:@"wifiMain"];
    }
    r.allowText=NO;self.switching=YES;self.waiting=YES;self.switchMessage=nil;
    NSInteger attempt=++self.switchNumber;
    [self refresh];
    double now=NSProcessInfo.processInfo.systemUptime;
    NSString *serial=self.serial;
    if(!serial.length||(r.wireless&&(![serial isEqual:[prefs stringForKey:@"wifiSerial"]]||![prefs dataForKey:@"wifiKey"].length))){
        [self endCandidate:r success:NO reason:@"Pair this device over Wi-Fi first."];return;
    }
    if(!r.routeSeen||now-r.routeSeen>4){
        [self endCandidate:r success:NO reason:@"Open the updated Viewer on your device."];return;
    }
    if(!r.wireless){
        [self armWifi];
        if(enroll&&self.host){
            if(!r.usbIdentity){[self endCandidate:r success:NO reason:@"Install Viewer 1.1.0 to pair during USB use."];return;}
            self.pairSerial=nil;
            TBPairOffer *offer=[TBPairOffer new];offer.ticket=tbRandom();
            offer.command=[NSString stringWithFormat:@"PAIR39 %@ %@ %@",self.host.ip,self.host.pin,offer.ticket];
            offer.deadline=NSProcessInfo.processInfo.systemUptime+90;
            self.host.trusted=nil;self.host.expires=offer.deadline;self.host.ticket=offer.ticket;
            r.enrollment=offer;[self refresh];return;
        }
        if(!self.host||!self.host.trusted){[self endCandidate:r success:NO reason:@"Check the Mac’s local network. USB-C is still on."];return;}
        r.prepared=YES;
        r.candidate=[[TBHandoff alloc]initWifi:YES address:self.host.ip now:now];
    }else{
        if(!adbPath()||![r start]){[self endCandidate:r success:NO reason:@"USB unavailable. Check the USB tools."];return;}
        NSString *port=[NSString stringWithFormat:@"tcp:%d",r.port];
        dispatch_async(self.worker,^{
            BOOL ok=NO;
            NSString *wired=[serial hasPrefix:@"wifi:"]?cableID():serial;
            if(!r.ended&&[wired isEqual:cableID()]&&hasViewer(wired)&&[wired isEqual:cableID()])
                pairedUSB(wired,@[@"reverse",@"--no-rebind",port,port],&ok);
            onMain(^{
                if(self.switchNumber!=attempt||self.relay!=r||!self.switching){
                    if(ok)[self removeForward:port serial:wired];return;
                }
                if(!ok){[self endCandidate:r success:NO reason:@"Connect this device by USB and allow debugging."];return;}
                self.serial=wired;self.forward=port;
                r.candidate=[[TBHandoff alloc]initWifi:NO address:[NSString stringWithFormat:@"%d",r.port] now:NSProcessInfo.processInfo.systemUptime];
            });
        });
    }
    later(15,^{if(self.switchNumber==attempt&&self.switching&&self.relay==r&&!r.candidate)
        [self endCandidate:r success:NO reason:@"USB check timed out. Check the cable."];});
}
-(void)checkRoute:(Relay*)r now:(double)now{
    if(r.networkChanged){r.networkChanged=NO;if(self.pendingRoute)[self refresh];}
    if(r.tabletSwitch){
        r.tabletSwitch=NO;
        if(!self.installBusy&&!self.waiting&&self.live&&!self.testing&&!self.testTime&&!self.locked&&!self.switching){
            [self.transport selectItemAtIndex:r.wireless?0:1];[self refresh];[self startRoute];
        }
    }
    if(!self.switching)return;
    TBPairOffer *offer=r.enrollment;
    if(offer){
        if(offer.rejected||now>=offer.deadline||self.host.stopped||!self.host||now-r.routeSeen>10){
            [self endCandidate:r success:NO reason:@"Pairing incomplete. Stay on USB or try again."];return;
        }
        if(!offer.confirmed||!self.host.trusted){
            [self say:@"Confirm pairing on Android" detail:@"Tap Pair in TabBridge Viewer within 90 seconds. Keep both devices on the same Wi-Fi and leave USB connected."];return;
        }
        [prefs setObject:self.host.trusted forKey:@"wifiKey"];[prefs setObject:self.serial forKey:@"wifiSerial"];
        [prefs setObject:self.model?:@"Android" forKey:@"wifiModel"];
        [prefs setInteger:self.panelSize.width forKey:@"wifiW"];[prefs setInteger:self.panelSize.height forKey:@"wifiH"];[prefs setInteger:self.panelHz forKey:@"wifiRate"];
        [self savePair];r.enrollment=nil;r.prepared=YES;
        r.candidate=[[TBHandoff alloc]initWifi:YES address:self.host.ip now:now];[self refresh];
    }
    TBHandoff *h=r.candidate;
    if(h&&h.probed&&[r pictureOnWifi:h.toWifi]){
        [self endCandidate:r success:YES reason:nil];return;
    }
    if(h&&(h.rejected||now>=h.expires)){
        [self endCandidate:r success:NO reason:h.toWifi?@"Wi-Fi not confirmed. Check the paired network.":@"USB-C not confirmed. Check the cable."];
        return;
    }
    [self say:r.wireless?@"Switching to USB-C…":@"Switching to Wi-Fi…"
       detail:h.probed?@"Waiting for the device to confirm the picture. Keep the cable connected.":@"Checking the new connection. Keep the Viewer open and the cable connected."];
}
