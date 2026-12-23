// All user decisions and persistent changes occur on the main thread.
-(void)cancelNearby{
    TBNearby *inv=self.host.nearby;
    if(!inv)return;
    inv.closed=YES;self.host.nearby=nil;[self restoreSelected];
    [self refresh];[self wifiStatus];
}
-(void)showInvite:(TBNearby*)inv{
    if(!inv||self.host.nearby!=inv)return;
    double now=NSProcessInfo.processInfo.systemUptime;
    if(self.locked||self.inSleep||![inv openAt:now]){
        [self cancelNearby];
        [self say:@"Pairing ended" detail:@"No device was added. Click Pair over Wi-Fi to start again."];return;
    }
    [self refresh];
    if(inv.code){
        [self say:[@"Compare   " stringByAppendingString:inv.code]
           detail:[NSString stringWithFormat:@"%@  ·  %d × %d  ·  %.0f s left\n%@",inv.model,inv.width,inv.height,ceil(inv.expires-now),
           inv.approved?@"Confirm on Android to finish.":@"Check all 12 characters on both screens. Only approve your own device. It can view the selected desktop and control it when Touch is on."]];
    }else{
        [self say:@"Pair over Wi-Fi" detail:[NSString stringWithFormat:@"In the Android Viewer, choose Pair over Wi-Fi. Select %@ or enter this address manually.\nStay on the same private network.  %.0f s left",self.host.ip,ceil(inv.expires-now)]];
    }
    later(.5,^{[self showInvite:inv];});
}
-(void)directPair{
    if(self.relay||self.waiting||self.locked||self.inSleep||!self.wifiMode)return;
    if(!self.host)[self armWifi];
    TBHost *host=self.host;
    if(!host||self.installBusy)return;
    if(host.nearby){
        if(host.nearby.code&&[host.nearby openAt:NSProcessInfo.processInfo.systemUptime])host.nearby.approved=YES;
        [self refresh];return;
    }
    if(host.ticket)return;self.requestUntil=0;host.trusted=nil;self.pairSerial=nil;
    TBNearby *inv=[TBNearby new];inv.expires=NSProcessInfo.processInfo.systemUptime+120;
    host.nearby=inv;[self showInvite:inv];
}
-(BOOL)acceptDirect:(TBNearby*)inv host:(TBHost*)host{
    if(!host||self.host!=host||host.stopped||host.trusted||host.nearby!=inv||self.locked||self.inSleep||
       self.relay||!self.wifiMode||![inv ready:NSProcessInfo.processInfo.systemUptime])return NO;
    NSString *device=tbFind(prefs,inv.point)[@"wifiSerial"]?:[@"wifi:" stringByAppendingString:NSUUID.UUID.UUIDString];
    [prefs setObject:device forKey:@"wifiSerial"];[prefs setObject:inv.model forKey:@"wifiModel"];
    [prefs setInteger:inv.width forKey:@"wifiW"];[prefs setInteger:inv.height forKey:@"wifiH"];
    [prefs setInteger:inv.rate forKey:@"wifiRate"];[prefs setObject:inv.point forKey:@"wifiKey"];
    [self savePair];host.trusted=inv.point;host.nearby=nil;inv.closed=YES;
    [self identify:device model:inv.model panel:CGSizeMake(inv.width,inv.height) hz:inv.rate];
    [self wifiStatus];return YES;
}
