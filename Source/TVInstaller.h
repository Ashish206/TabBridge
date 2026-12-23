#pragma once
#import "TVDiscovery.h"
#import "TVTools.h"
// Debug pairing is independent of TabBridge pairing. Pass the short-lived
// system pairing code via stdin, never through process arguments or logs.
static BOOL tbTVPair(TBTVTools *tools,NSString *address,NSString *code){
    if(code.length!=6||[code rangeOfCharacterFromSet:[NSCharacterSet characterSetWithCharactersInString:@"0123456789"].invertedSet].location!=NSNotFound)return NO;
    NSTask *task=[NSTask new];NSPipe *inPipe=[NSPipe pipe],*out=[NSPipe pipe];
    task.executableURL=[NSURL fileURLWithPath:adbPath()];task.arguments=[tools.prefix arrayByAddingObjectsFromArray:@[@"pair",address]];
    task.standardInput=inPipe;task.standardError=out;task.standardOutput=out;
    if(![task launchAndReturnError:nil])return NO;
    [inPipe.fileHandleForWriting writeData:[[code stringByAppendingString:@"\n"] dataUsingEncoding:NSASCIIStringEncoding] error:nil];
    [inPipe.fileHandleForWriting closeFile];
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW,25*NSEC_PER_SEC),dispatch_get_global_queue(0,0),^{if(task.running)[task terminate];});
    NSData *data=[out.fileHandleForReading readDataToEndOfFile];[task waitUntilExit];
    return !task.terminationStatus&&[[[NSString alloc]initWithData:data encoding:NSUTF8StringEncoding] containsString:@"Successfully paired"];
}
static NSString *tbTVIdentity(TBTVTools *tools,NSString *addr,NSString **problem){
    BOOL ok=NO;
    NSString *state=[tools tv:addr command:@[@"get-state"] ok:&ok];
    if(!ok||![state isEqual:@"device"]){
        *problem=[state containsString:@"unauthorized"]?@"On your TV, allow debugging for your own Mac. Then click Check TV again.":@"Waiting for the TV. Allow the connection with your remote and try Check TV again.";
        return nil;
    }
    NSString *features=[tools tv:addr command:@[@"shell",@"pm",@"list",@"features"] ok:&ok];
    if(!ok||(![features containsString:@"android.software.leanback"]&&![features containsString:@"android.hardware.type.television"])){
        *problem=@"This device did not identify as Android TV. Nothing was installed.";return nil;
    }
    NSString *sdk=[tools tv:addr command:@[@"shell",@"getprop",@"ro.build.version.sdk"] ok:&ok];
    if(!ok||sdk.intValue<26){*problem=@"Viewer needs Android TV 8 or later.";return nil;}
    NSString *maker=[tools tv:addr command:@[@"shell",@"getprop",@"ro.product.manufacturer"] ok:&ok];
    if(!ok||!maker.length){*problem=@"Could not confirm the TV maker. Check the TV again.";return nil;}
    NSString *model=[tools tv:addr command:@[@"shell",@"getprop",@"ro.product.model"] ok:&ok];
    if(!ok||!model.length){*problem=@"Could not confirm the TV model. Check the TV again.";return nil;}
    return [NSString stringWithFormat:@"%@  ·  %@",tbTVName(maker),tbTVName(model)];
}
@interface TBTVInstaller:NSObject
@property(strong) NSPanel *panel;
@property(strong) TBTVTools *tools;
@property(strong) NSButton *action,*cancel,*manual,*pair;
@property(strong) NSTextField *status,*address;
@property(strong) NSSecureTextField *pin;
@property(strong) NSPopUpButton *list;
@property(strong) TBTVScan *scan;
@property(copy) NSDictionary *found;
@property(copy) NSString *identity,*checked;
@property(copy) void (^finish)(BOOL);
@property BOOL busy,done;
@end
@implementation TBTVInstaller
-(void)refreshTV{
    self.list.enabled=!self.busy&&!self.done;
    self.manual.enabled=self.address.enabled=self.list.enabled;
    self.cancel.enabled=!self.busy;
    self.action.enabled=!self.busy&&(self.done||self.address.hidden==NO||self.list.selectedItem.representedObject!=nil);
    self.action.title=self.done?@"Pair over Wi-Fi…":self.checked?@"Install & open":@"Check TV";
    NSDictionary *row=self.found[self.list.selectedItem.representedObject?:@""];
    self.pin.hidden=self.pair.hidden=!self.address.hidden||!row[@"pair"]||self.done||self.checked;
    self.pin.enabled=self.pair.enabled=!self.busy;
}
-(void)changed{
    self.checked=nil;self.identity=nil;self.pin.stringValue=@"";
    self.status.stringValue=self.address.hidden?@"Choose your TV, then click Check TV. Approve only your own Mac with the remote. If the TV offers wireless pairing, open Pair device with pairing code.":@"Enter your TV’s private Wi-Fi address. Include the debugging port if one is shown. No brand is needed.";
    [self refreshTV];
}
-(void)controlTextDidChange:(NSNotification*)note{if(self.checked)[self changed];}
-(void)toggleManual{
    self.address.hidden=!self.address.hidden;self.list.hidden=!self.address.hidden;
    self.manual.title=self.address.hidden?@"Enter address…":@"Nearby TVs";[self changed];
    if(!self.address.hidden)[self.panel makeFirstResponder:self.address];
}
-(void)updateList:(NSDictionary*)devices{
    if(self.busy||self.done)return;
    NSString *prior=self.list.selectedItem.representedObject;
    self.found=devices;[self.list removeAllItems];
    NSArray *keys=[devices.allKeys sortedArrayUsingSelector:@selector(compare:)];
    for(NSString *ip in keys){
        NSString *name=devices[ip][@"name"];
        if([self.list itemWithTitle:name])name=[name stringByAppendingFormat:@"  ·  %@",ip];
        NSMenuItem *m=[[NSMenuItem alloc]initWithTitle:name action:nil keyEquivalent:@""];
        m.representedObject=ip;m.toolTip=ip;[self.list.menu addItem:m];
        if([ip isEqual:prior])[self.list selectItem:m];
    }
    if(!keys.count)[self.list addItemWithTitle:@"Looking for nearby TVs…"];
    if(self.address.hidden&&![prior isEqual:self.list.selectedItem.representedObject])[self changed];
    [self refreshTV];
}
-(NSButton*)button:(NSString*)title x:(int)x y:(int)y width:(int)w selector:(SEL)sel{
    NSButton *b=[NSButton buttonWithTitle:title target:self action:sel];b.frame=NSMakeRect(x,y,w,32);
    [self.panel.contentView addSubview:b];return b;
}
-(void)show:(NSWindow*)owner{
    self.tools=[TBTVTools new];
    self.panel=[[NSPanel alloc]initWithContentRect:NSMakeRect(0,0,502,345) styleMask:NSWindowStyleMaskTitled backing:NSBackingStoreBuffered defer:NO];
    self.panel.title=@"Install on TV";self.panel.releasedWhenClosed=NO;
    TBPage *v=[[TBPage alloc]initWithFrame:NSMakeRect(0,0,502,345)];self.panel.contentView=v;
    tbSymbol(v,@"tv",22,20);tbLabel(v,@"Install on Android TV",56,19,420,29,18,YES);
    tbLabel(v,@"Keep your TV on the same Wi-Fi and enable Android or wireless debugging in Developer options. Only the TV you select will be checked.",22,54,456,54,13,NO);
    self.list=[[NSPopUpButton alloc]initWithFrame:NSMakeRect(19,107,314,31) pullsDown:NO];
    self.list.target=self;self.list.action=@selector(changed);[self.list setAccessibilityLabel:@"Nearby TVs"];[v addSubview:self.list];
    self.address=[[NSTextField alloc]initWithFrame:NSMakeRect(22,109,308,25)];self.address.hidden=YES;
    self.address.delegate=(id<NSTextFieldDelegate>)self;self.address.placeholderString=@"TV address or address:port";[self.address setAccessibilityLabel:@"TV address"];[v addSubview:self.address];
    self.manual=[self button:@"Enter address…" x:336 y:105 width:147 selector:@selector(toggleManual)];
    self.status=tbLabel(v,@"",23,151,454,87,13,YES);
    self.pin=[[NSSecureTextField alloc]initWithFrame:NSMakeRect(23,240,289,26)];self.pin.placeholderString=@"6-digit wireless debugging code";[v addSubview:self.pin];
    self.pair=[self button:@"Pair debugging" x:319 y:237 width:164 selector:@selector(pairDebug)];
    self.cancel=[self button:@"Close" x:16 y:292 width:100 selector:@selector(close)];
    self.cancel.keyEquivalent=@"\e";
    self.action=[self button:@"Check TV" x:303 y:292 width:180 selector:@selector(proceed)];
    [self updateList:@{}];[self changed];[owner beginSheet:self.panel completionHandler:nil];
    __weak TBTVInstaller *weak=self;
    self.scan=[TBTVScan new];self.scan.update=^(NSDictionary *devices){[weak updateList:devices];};[self.scan begin];
}
-(void)end:(BOOL)pair{
    if(self.busy)return;
    [self.scan stop];[self.panel.sheetParent endSheet:self.panel];
    [self.tools stop];
    self.finish(pair);
}
-(void)close{[self end:NO];}
-(void)pairDebug{
    NSString *ip=self.list.selectedItem.representedObject,*port=self.found[ip][@"pair"];
    if(self.busy||!port||!tbTVSameLAN(ip))return;
    NSString *code=self.pin.stringValue;self.pin.stringValue=@"";
    self.busy=YES;self.status.stringValue=@"Waiting for wireless debugging approval…";[self refreshTV];
    dispatch_async(dispatch_get_global_queue(QOS_CLASS_USER_INITIATED,0),^{
        BOOL ok=[self.tools start]&&tbTVPair(self.tools,[NSString stringWithFormat:@"%@:%@",ip,port],code);
        onMain(^{self.busy=NO;[self updateList:tbTVGroup(self.scan.rows.allValues)];
            self.status.stringValue=ok?@"Debugging paired. Choose the same TV and click Check TV.":@"Pairing expired or the code did not match. Reopen Pair device with pairing code on your TV.";});
    });
}
-(void)proceed{
    if(self.busy)return;
    if(self.done){[self end:YES];return;}
    NSString *ip=self.list.selectedItem.representedObject;
    NSDictionary *row=self.found[ip?:@""];
    NSString *port=row[@"tls"]?:row[@"legacy"]?:@"5555";
    if(!self.address.hidden){
        NSArray *items=[self.address.stringValue componentsSeparatedByString:@":"];
        ip=items.firstObject;port=items.count==1?@"5555":items.count==2?items[1]:@"";
    }
    if(!tbTVSameLAN(ip)||!tbTVPort(port)){self.status.stringValue=@"Choose a TV on this Mac’s local network. Check the Wi-Fi address and port.";return;}
    NSString *serial=[NSString stringWithFormat:@"%@:%@",ip,port];
    BOOL install=[self.checked isEqual:serial]&&self.identity.length;
    NSString *verified=self.identity;
    self.busy=YES;[self refreshTV];
    self.status.stringValue=install?@"Installing Viewer 1.0.0… Approve Install on the TV if asked.":@"Checking your TV… Look for an Allow debugging message on the TV.";
    dispatch_async(dispatch_get_global_queue(QOS_CLASS_USER_INITIATED,0),^{
        BOOL ok=NO,opened=NO;NSString *error=nil,*model=nil;
        if(![self.tools start])error=@"Could not start the Android TV tools. Close this window and try again.";
        if(!error&&!install){
            NSString *was=[self.tools tv:serial command:@[@"get-state"] ok:&ok];
            if(!ok||![was isEqual:@"device"]){
                NSString *msg=[self.tools run:@[@"connect",serial] ok:&ok];
                if([msg containsString:@"refused"]||[msg containsString:@"failed to connect to"]||[msg containsString:@"No route"]||[msg containsString:@"timed out"]||[msg containsString:@"cannot connect"]||[msg containsString:@"Operation not permitted"])
                    error=[NSString stringWithFormat:@"%@\nCheck network debugging on the TV. If this TV only supports USB, open the Viewer APK directly on the TV instead.",msg.length>115?[msg substringToIndex:115]:msg];

            }
        }
        if(!error)model=tbTVIdentity(self.tools,serial,&error);
        if(model&&install){
            if(![model isEqual:verified]||!tbTVSameLAN(ip))error=@"TV changed. Check your TV again before installing.";
            else{
                if(![self.tools current:serial]){
                    NSString *apk=[NSBundle.mainBundle pathForResource:@"TabBridgeViewer" ofType:@"apk"];
                    NSString *msg=apk?[self.tools tv:serial command:@[@"install",@"-r",apk] ok:&ok]:nil;
                    if(!msg||!ok||![msg containsString:@"Success"])error=[NSString stringWithFormat:@"Viewer was not installed. Check the TV for a prompt.\n%@",msg.length>180?[msg substringToIndex:180]:msg?:@"APK missing"];
                }
                if(!error&&![self.tools current:serial])error=@"Android did not confirm Viewer 1.0.0. No apps were removed.";
                if(!error){
                    NSString *s=[self.tools tv:serial command:@[@"shell",@"am",@"start",@"-W",@"-n",@"local.tabbridge.viewer/.Viewer"] ok:&ok];
                    opened=ok&&[s containsString:@"Status: ok"]&&![s containsString:@"Error:"];
                    if(!opened)error=@"Installed. Open TabBridge Viewer from your TV’s Apps list, then choose Pair over Wi-Fi.";
                }
            }
        }
        onMain(^{
            self.busy=NO;self.done=opened;self.checked=error?nil:serial;self.identity=error?nil:model;
            [self updateList:tbTVGroup(self.scan.rows.allValues)];
            self.status.stringValue=error? :opened?[NSString stringWithFormat:@"Viewer 1.0.0 opened on %@. Choose Pair over Wi-Fi here and on your TV. You can turn off debugging after installation.",model]:[NSString stringWithFormat:@"%@\nConfirm this is your TV. Viewer uses the local network. Microphone access is optional.",model];
            [self refreshTV];
        });
    });
}
@end
