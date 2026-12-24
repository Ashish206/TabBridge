#import "Display.h"
#import "Power.h"
#import "WindowFit.h"
#import "Panels.h"
#import "Relay.h"
#import "USB.h"
#import "MotionCheck.h"
#import "Wifi.h"
#import "DeviceBook.h"
#import "TVInstaller.h"
#import <ServiceManagement/ServiceManagement.h>
#define prefs [NSUserDefaults standardUserDefaults]

@interface Bridge:NSObject<NSApplicationDelegate,NSWindowDelegate>
@property(copy) NSString *resumeKey;
@property(copy) NSData *resumeOwner;
@property double resumeUntil,nextProbe;
@property BOOL cableBusy,updating;
@property(strong) NSStatusItem *tray;
@property(strong) NSMenuItem *trayToggle,*trayState;
@property(strong) NSTextField *headline,*homeHint,*deviceVersion,*health,*updateLabel;
@property(strong) NSButton *fixTouch,*smartUSB,*textShare,*checkRelease;
@property(strong) NSSwitch *quality,*background,*weekly;
@property(strong) NSImageView *statusIcon;
@property(strong) NSPanel *dashboard;
@property(strong) NSTextField *gauge;
@property(copy) NSString *releaseTag;

@property(strong) TBHost *host;
@property(strong) TBTVInstaller *tv;
@property(strong) NSButton *tvButton;
@property(strong) TBPower *power;
@property(strong) NSSwitch *tabletAudio,*login,*touchBox,*primary,*autoLink,*crispBox;
@property(strong) NSTextField *micStatus,*linkName,*touchStatus;
@property(strong) NSButton *askMic;
@property(strong) NSArray<TBPage*> *pages;
@property(strong) NSSegmentedControl *sections;
@property(strong) NSPopUpButton *dock;
@property(strong) NSScrollView *controlsScroll;
@property(strong) NSTextField *soundStatus;
@property double displayChange,audioSince;
@property AudioDeviceID lastOutput;
@property BOOL routed;
@property(copy) NSString *routeProblem;
@property(strong) NSPopUpButton *transport;
@property(strong) NSButton *devicesButton,*clearHistoryButton,*driverButton;
@property(strong) NSPanel *devicePanel;
@property(strong) NSScrollView *deviceScroll;
@property(strong) NSSegmentedControl *deviceTabs;
@property double requestUntil;
@property(strong) NSPopUpButton *helpTopics;
@property(strong) NSScrollView *helpScroll;
@property(copy) NSArray *lessons;
@property(strong) NSButton *previousLesson,*nextLesson;
@property(copy) NSString *pairSerial,*pairModel;
@property CGSize pairPanel;
@property int pairRate;
@property BOOL locked,switching;
@property NSInteger switchNumber;
@property(copy) NSString *switchMessage;
@property double messageUntil;
@property(strong) NSWindow *window;
@property(strong) NSTextField *status,*detail,*tools;
@property(strong) NSButton *connect,*setup,*test,*permission,*viewer,*checkMotion;
@property(strong) NSPopUpButton *mode,*side,*rates,*scale,*renderer;
@property(strong) NSButton *applyButton,*resetButton;
@property(strong) NSTextField *deviceLabel;
@property(copy) NSString *deviceID,*applySerial;
@property(copy) NSDictionary *applied;
@property CGSize panelSize;
@property int panelHz;
@property BOOL edited;
@property(strong) Relay *relay;
@property(strong) CGVirtualDisplay *display;
@property(strong) SCStream *stream;
@property(strong) dispatch_queue_t worker;
@property(copy) NSString *forward,*model,*serial,*paired;
@property BOOL awaitingPlug,polling,openingApp,relaunching,inSleep,skipAuto,fallback;
@property double lastRepair;
@property unsigned testBegin,testCapture,testPaint,testTicks,testRGB,testNative,testMasked,testPatches,testLarge,testVideos;
@property double sampleBegin,testAck;
@property unsigned openingPaint,openingCount,openingNative;
@property BOOL openingSharp,dragSharp;
@property unsigned trialFrames,tabFrames,slideFrames;
@property double tabAck,slideAck;
@property NSInteger testGeneration;
@property double testTime;
@property(copy) NSString *checkResult;
@property BOOL testing,waiting,live,nativeMode,retina,installBusy;
@property unsigned width,height;
@property double started;
@end
@implementation Bridge
#import "Interface.h"
#import "Desk.h"
#import "Devices.h"
#import "Switch.h"
#import "Direct.h"
#import "WirelessControls.h"
#import "Controls.h"
-(NSString*)soundKey{
    return [@"tabletAudio." stringByAppendingString:tbDeviceKey(self.deviceID?:@"")];
}
-(void)releaseAudio{
    self.relay.audioEnabled=NO;self.relay.micAllowed=NO;self.relay.askDeadline=0;self.relay.promptSent=0;
    if(self.routed)tbRestore(TBOut,self.lastOutput);
    self.routed=NO;self.audioSince=0;
}
-(void)setAudio{
    self.routeProblem=nil;
    AudioDeviceID device=tbTablet();
    if(device){
        if(self.tabletAudio.state){
            AudioDeviceID active=tbDefault(TBOut);
            if(active&&active!=device)self.lastOutput=active;
            if(!tbSelect(TBOut,device))self.routeProblem=@"Select in Sound";
        }else tbRestore(TBOut,self.lastOutput);
    }else if(self.deviceID)[prefs setBool:self.tabletAudio.state forKey:[self soundKey]];
    [self reportAudio];
}
-(void)requestMic{
    Relay *r=self.relay;double now=NSProcessInfo.processInfo.systemUptime;
    if(!r||!r.micAllowed||r.micBusy||self.locked||!r.connected||r.ended||now-r.controlsSeen>3)return;
    AudioDeviceID device=tbTablet();
    if(!device)return;
    if(tbDefault(TBIn)!=device){
        NSAlert *a=[NSAlert new];a.messageText=@"Use TabBridge as the Mac input?";
        a.informativeText=@"Apps using the default microphone will hear silence until you approve Start mic on your device. Select the built-in microphone in Sound to switch back.";
        [a addButtonWithTitle:@"Cancel"];[a addButtonWithTitle:@"Select and ask"];
        if([a runModal]!=NSAlertSecondButtonReturn||r!=self.relay||self.locked||r.ended||!tbSelect(TBIn,device))return;
    }
    r.micIssue=nil;r.promptSent=0;r.askDeadline=NSProcessInfo.processInfo.systemUptime+5;
    [self reportAudio];
}
-(void)reportAudio{
    Relay *r=self.relay;
    BOOL active=r&&r.drawn&&r.connected&&!self.testing&&!self.locked&&!r.ended;
    AudioDeviceID device=tbTablet(),output=tbDefault(TBOut);
    if(output&&output!=device)self.lastOutput=output;
    self.tabletAudio.enabled=device?active:(self.deviceID.length&&(!r||!self.testing));
    r.micAllowed=device&&active;
    r.deviceOnly=device!=0;
    if(device){
        self.tabletAudio.state=output==device;
        self.routed=(r&&output==device);
        if(active&&self.routed){
            if(!self.audioSince){self.audioSince=NSProcessInfo.processInfo.systemUptime;self.routeProblem=nil;r.audioProblem=nil;}
            if(r.audioLive||r.playerReady)self.audioSince=NSProcessInfo.processInfo.systemUptime;
            if(NSProcessInfo.processInfo.systemUptime-self.audioSince>15){
                tbRestore(TBOut,self.lastOutput);self.routeProblem=r.audioProblem?:@"Check Viewer";
                self.routed=NO;self.tabletAudio.state=NO;self.audioSince=0;
            }
        }else self.audioSince=0;
    }else {self.routed=NO;self.audioSince=0;}
    r.audioEnabled=active&&self.tabletAudio.state;
    NSString *description=self.routeProblem?:(device?@"System output":@"Mac speakers");
    if(self.tabletAudio.state){
        if(!active)description=@"On connect";
        else if(r.audioProblem)description=r.audioProblem;
        else if(r.audioLive)description=[NSString stringWithFormat:@"%@ %.1f kHz",r.audioPlaying?@"Playing":@"Ready",r.audioRate/1000.0];
        else if(r.playerReady)description=@"Player connected";
        else description=@"Waiting…";
    }
    double now=NSProcessInfo.processInfo.systemUptime;
    BOOL answering=r.askDeadline>now||(r.promptSent>0&&now-r.promptSent<10);
    BOOL controls=active&&r.controlsSeen>0&&now-r.controlsSeen<3;
    self.askMic.enabled=device&&controls&&!r.micBusy&&!answering;
    self.askMic.title=r.micLive?@"Mic on":answering?@"Request sent":@"Ask on device…";
    self.fixTouch.hidden=!self.touchBox.state||AXIsProcessTrusted();
    self.touchStatus.stringValue=!self.touchBox.state?@"Off  ·  View only":!AXIsProcessTrusted()?@"Permission needed to control this Mac.":@"Ready. Tap the floating menu for controls.";
    NSString *mic=@"Install TabBridgeAudio to use the device mic.";
    if(device){
        if(tbDefault(TBIn)!=device)mic=@"Select TabBridge in Sound → Input.";
        else if(!active)mic=@"Ready  ·  Connect your device to use the mic.";
        else if(r.micLive){
            int peak=r.micPeak;
            mic=peak>0?[NSString stringWithFormat:@"Live  ·  %.0f dBFS  ·  48 kHz",20*log10(peak/32768.)]:@"Live  ·  Silent. Check Android microphone access.";
        }else if(r.micIssue.length)mic=r.micIssue;
        else if(r.micBusy)mic=@"Connecting to device microphone…";
        else if(answering)mic=@"Tap Start mic on the device to approve.";
        else if(controls)mic=@"Off  ·  Ask here or choose Mic in the Viewer menu.";
        else mic=@"Off  ·  Open the Viewer, then select Microphone in its menu.";
    }
    if(![self.micStatus.stringValue isEqual:mic])self.micStatus.stringValue=mic;
    if(![self.soundStatus.stringValue isEqual:description])self.soundStatus.stringValue=description;
}
-(void)soundSettings{
    [NSWorkspace.sharedWorkspace openURL:[NSURL URLWithString:@"x-apple.systempreferences:com.apple.Sound-Settings.extension"]];
}
-(void)powerChange{
    self.power.selected=self.dock.indexOfSelectedItem==1;
    if(self.live&&!self.testing&&!self.relay.sharingMain){
        [self.power keep:self.relay.displayID];
    }
}
-(void)fitSettings:(NSNotification*)note{
    NSScreen *screen=self.window.screen?:NSScreen.mainScreen;
    if(!screen||!self.controlsScroll)return;
    NSSize previous=self.window.frame.size;
    NSRect frame=tbFitControls(self.window.frame,screen.visibleFrame);
    if(!NSEqualRects(frame,self.window.frame))[self.window setFrame:frame display:YES];
    if(!note||!NSEqualSizes(previous,frame.size)){
        NSClipView *clip=self.controlsScroll.contentView;
        [clip scrollToPoint:NSMakePoint(0,0)];
        [self.controlsScroll reflectScrolledClipView:clip];
    }
}
-(void)wrapSettings{
    NSView *document=self.window.contentView;
    self.controlsScroll=[[NSScrollView alloc]initWithFrame:document.bounds];
    self.controlsScroll.hasVerticalScroller=YES;self.controlsScroll.hasHorizontalScroller=YES;
    self.controlsScroll.autohidesScrollers=YES;self.controlsScroll.scrollerStyle=NSScrollerStyleOverlay;
    self.controlsScroll.drawsBackground=NO;
    self.window.contentView=self.controlsScroll;
    document.autoresizingMask=NSViewNotSizable;document.frame=NSMakeRect(0,0,TBWidth,TBHeight);
    self.controlsScroll.documentView=document;
    self.window.contentMinSize=NSMakeSize(260,160);self.window.contentMaxSize=NSMakeSize(TBWidth,TBHeight);
    [self.window center];[self fitSettings:nil];
    [NSNotificationCenter.defaultCenter addObserver:self selector:@selector(fitSettings:) name:NSWindowDidChangeScreenNotification object:self.window];
    [NSNotificationCenter.defaultCenter addObserver:self selector:@selector(fitSettings:) name:NSApplicationDidChangeScreenParametersNotification object:nil];
}
-(void)applicationDidFinishLaunching:(NSNotification*)n{
    self.worker=dispatch_queue_create("TabBridge.usb",DISPATCH_QUEUE_SERIAL);
    NSMenu *bar=[NSMenu new];NSMenuItem *item=[bar addItemWithTitle:@"TabBridge" action:nil keyEquivalent:@""];
    item.submenu=[NSMenu new];[item.submenu addItemWithTitle:@"Quit TabBridge" action:@selector(terminate:) keyEquivalent:@"q"];NSApp.mainMenu=bar;
    self.window=[[NSWindow alloc]initWithContentRect:NSMakeRect(0,0,TBWidth,TBHeight) styleMask:NSWindowStyleMaskResizable|NSWindowStyleMaskTitled|NSWindowStyleMaskClosable|NSWindowStyleMaskMiniaturizable backing:NSBackingStoreBuffered defer:NO];
    self.window.delegate=self;self.window.title=@"TabBridge 1.1.0";self.window.releasedWhenClosed=NO;
    tbRemember(prefs,NO);[self buildControls];
    NSMenuItem *help=[item.submenu insertItemWithTitle:@"How to use TabBridge" action:@selector(guide) keyEquivalent:@"?" atIndex:0];help.target=self;
    [self installTray];[self wrapSettings];[self.window makeKeyAndOrderFront:nil];[NSApp activateIgnoringOtherApps:YES];
    [self ready];
    if(self.wifiMode)[self armWifi];else if(adbPath())[self probe];
    [self wifiTick];
    [NSDistributedNotificationCenter.defaultCenter addObserver:self selector:@selector(screenLocked:) name:@"com.apple.screenIsLocked" object:nil];
    [NSDistributedNotificationCenter.defaultCenter addObserver:self selector:@selector(screenUnlocked:) name:@"com.apple.screenIsUnlocked" object:nil];
    [self waitForCable];
    [NSWorkspace.sharedWorkspace.notificationCenter addObserver:self selector:@selector(wake:) name:NSWorkspaceDidWakeNotification object:nil];
    [NSWorkspace.sharedWorkspace.notificationCenter addObserver:self selector:@selector(sleep:) name:NSWorkspaceWillSleepNotification object:nil];
}
-(void)say:(NSString*)title detail:(NSString*)text{
    self.status.stringValue=title;self.detail.stringValue=text?:@"";self.detail.toolTip=text;self.status.toolTip=title;
}
-(void)refresh{
    BOOL present=adbPath()!=nil;
    self.tools.stringValue=present?@"✓  Android USB tools ready":@"Android USB tools needed";
    self.setup.title=present?@"Check device":@"Install USB tools";
    self.setup.enabled=!self.waiting&&!self.relay;
    self.test.enabled=self.permission.enabled=!self.waiting&&!self.relay;
    BOOL editable=!self.waiting&&(!self.relay||(self.live&&!self.testing&&!self.testTime));
    self.renderer.enabled=self.mode.enabled=self.rates.enabled=self.scale.enabled=self.side.enabled=self.crispBox.enabled=self.resetButton.enabled=editable;
    self.applyButton.title=@"Apply & reconnect";
    self.applyButton.enabled=editable&&self.live&&self.edited;
    self.viewer.enabled=!self.waiting;
    self.checkMotion.enabled=self.live&&!self.testing&&self.relay.adaptive;
    self.connect.enabled=!self.waiting;
    BOOL wifi=self.wifiMode;
    self.dock.enabled=(!self.relay||!self.testing)&&!(wifi&&self.primary.state);
    self.tabletAudio.enabled=self.deviceID.length&&(!self.relay||!self.testing);
    [self reportAudio];
    self.transport.enabled=editable;
    self.linkName.stringValue=wifi?@"Share main screen":@"Reconnect this device over USB";
    self.autoLink.hidden=wifi;self.primary.hidden=!wifi;self.primary.enabled=!self.relay&&!self.waiting;
    self.test.hidden=wifi;self.devicesButton.enabled=!self.host.nearby&&!self.installBusy&&!self.waiting&&!self.switching;
    self.connect.title=self.relay?@"Disconnect":(present?@"Connect":@"Set up USB");
    if(wifi){
        self.tools.stringValue=self.host.trusted?@"✓  Paired over Wi-Fi":@"Private Wi-Fi";
        self.setup.title=@"Pair via USB";
        self.setup.enabled=!self.relay&&!self.waiting&&!self.host.ticket;
        self.connect.title=self.relay?@"Disconnect":self.host.trusted?@"Connect":@"Pair via USB";
        if(self.primary.state){
            self.side.enabled=self.scale.enabled=self.mode.enabled=NO;self.checkMotion.enabled=NO;
        }
    }
    if(!self.relay&&wifi&&!self.host.trusted)self.connect.title=@"Pair over Wi-Fi";
    if(self.host.ticket&&!self.relay){self.connect.enabled=NO;self.connect.title=@"Pairing…";self.viewer.enabled=NO;}
    if(self.host.nearby){
        TBNearby *inv=self.host.nearby;
        self.setup.enabled=self.viewer.enabled=self.transport.enabled=self.permission.enabled=self.test.enabled=NO;
        self.applyButton.enabled=!inv.approved;self.applyButton.title=@"Cancel pairing";
        self.connect.title=inv.approved?@"Confirming…":inv.code?@"Codes match · Pair":@"Waiting for device";
        self.connect.enabled=inv.code&&!inv.approved;
    }
    self.connect.keyEquivalent=self.host.nearby?@"":@"\r";
    if(self.pendingRoute){
        NSString *label=[self routeLabel];
        self.connect.title=label;
        self.connect.enabled=editable&&self.live;
        self.applyButton.title=@"Cancel switch";
        self.applyButton.enabled=!self.switching;
        self.checkMotion.enabled=NO;
    }
    if(self.installBusy){
        self.viewer.enabled=self.setup.enabled=self.transport.enabled=self.connect.enabled=NO;
        self.applyButton.enabled=self.test.enabled=self.devicesButton.enabled=self.checkMotion.enabled=NO;
    }
    self.tvButton.enabled=self.viewer.enabled&&!self.locked&&!self.inSleep&&!self.switching&&!self.host.ticket&&!self.host.nearby;
    if(self.relay.sharingMain)self.side.enabled=self.scale.enabled=self.mode.enabled=self.dock.enabled=NO;
}
-(void)ready{
    self.waiting=NO;[self refresh];
    if(self.wifiMode){[self wifiStatus];return;}
    [self say:adbPath()?@"Ready to connect":@"Set up your wired display" detail:adbPath()?@"Unlock the device, enable USB debugging and connect a USB-C data cable. Test USB sends a test card without reading your screen.":@"Install Google’s Platform-Tools once. Then enable USB debugging on your device and connect it to this Mac with a data cable."];
}
-(void)setupUSB{
    if(adbPath()){if(self.wifiMode)[self pairWifi];else [self probe];return;}
    NSAlert *a=[NSAlert new];a.messageText=@"Install Google’s Android Platform-Tools?";
    a.informativeText=@"By choosing Agree & Install you agree to the Android SDK License Agreement. Google’s Mac tools will be downloaded to your Library/Application Support/TabBridge folder. No admin password is needed.";
    [a addButtonWithTitle:@"Agree & Install"];[a addButtonWithTitle:@"Cancel"];[a addButtonWithTitle:@"View terms"];
    NSModalResponse r=[a runModal];
    if(r==NSAlertThirdButtonReturn)[NSWorkspace.sharedWorkspace openURL:[NSURL URLWithString:@"https://developer.android.com/tools/releases/platform-tools"]];
    if(r!=NSAlertFirstButtonReturn)return;
    self.waiting=YES;[self refresh];[self say:@"Downloading USB tools…" detail:@"Getting the Mac package from dl.google.com."];
    installUSB(^(NSString *failure){[self ready];if(failure)[self say:@"USB setup failed" detail:failure];else [self setupUSB];});
}
-(void)displays{[NSWorkspace.sharedWorkspace openURL:[NSURL URLWithString:@"x-apple.systempreferences:com.apple.Displays-Settings.extension"]];}
-(void)request{
    if(CGPreflightScreenCaptureAccess()){[self say:@"Screen capture allowed" detail:@"Click Connect to start your extended desktop."];return;}
    [self say:@"Allow screen recording" detail:@"Enable TabBridge under Privacy & Security → Screen & System Audio Recording. Quit and reopen TabBridge if macOS asks, then click Connect."];
    CGRequestScreenCaptureAccess();
    if(!CGPreflightScreenCaptureAccess())[NSWorkspace.sharedWorkspace openURL:[NSURL URLWithString:@"x-apple.systempreferences:com.apple.preference.security?Privacy_ScreenCapture"]];
}
-(void)changeReconnect{
    BOOL dis=self.autoLink.state!=NSControlStateValueOn;
    [prefs setBool:dis forKey:@"noAuto"];
    if(dis){self.paired=nil;[prefs removeObjectForKey:@"authorizedCable"];}
    else if(self.live&&!self.testing){self.paired=self.serial;[prefs setObject:self.paired forKey:@"authorizedCable"];}
    else self.skipAuto=NO;
}
-(void)waitForCable{
    later(1.8,^{[self waitForCable];});
    if(self.locked||self.wifiMode||self.inSleep||self.polling||self.installBusy||self.waiting||self.relay||!self.paired.length||!self.autoLink.state||!adbPath()||!CGPreflightScreenCaptureAccess())return;
    self.polling=YES;
    dispatch_async(self.worker,^{
        NSString *current=cableID();
        onMain(^{
            self.polling=NO;
            if(!current){self.skipAuto=NO;return;}
            if(!self.locked&&!self.wifiMode&&!self.skipAuto&&!self.inSleep&&!self.installBusy&&!self.waiting&&!self.relay&&self.autoLink.state&&[self.paired isEqual:current]){
                self.skipAuto=YES;self.awaitingPlug=YES;[self begin:NO];
            }
        });
    });
}
#import "ViewerInstall.h"
-(void)openTV{
    if(self.window.attachedSheet||self.tv||!self.tvButton.enabled)return;
    if(!adbPath()){
        [self setupUSB];return;
    }
    self.installBusy=YES;[self refresh];self.tv=[TBTVInstaller new];
    __weak Bridge *weak=self;
    self.tv.finish=^(BOOL pair){
        Bridge *b=weak;b.tv=nil;b.installBusy=NO;[b refresh];
        if(pair)later(.25,^{if(!b.locked&&!b.inSleep)[b addDevice];});
    };
    [self.tv show:self.window];
}
-(void)installFor:(NSString*)expected model:(NSString*)name xiaomi:(BOOL)mi replace:(BOOL)replace{
    if(!expected.length||self.locked||self.inSleep||self.switching||self.host.nearby||self.waiting)return;
    self.installBusy=YES;[self refresh];
    [self say:@"Installing Viewer…" detail:@"Keep Android unlocked and tap Install if prompted. Waiting up to 2 minutes."];
    dispatch_async(self.worker,^{
        BOOL ok=NO;NSString *serial=cableID();
        NSString *path=[NSBundle.mainBundle pathForResource:@"TabBridgeViewer" ofType:@"apk"];
        NSString *message=@"The USB device changed. Reconnect it and try Install Viewer again.";
        if(!path)message=@"Viewer package missing from the Mac app.";
        BOOL installedBefore=[expected isEqual:serial]&&hasViewer(serial);
        if(path&&[expected isEqual:serial]){
            ok=YES;
            NSString *backup=nil;
            if(replace){
                NSString *apk=pairedUSB(serial,@[@"shell",@"pm",@"path",@"local.tabbridge.viewer"],&ok);
                NSString *remote=[apk hasPrefix:@"package:"]?[apk substringFromIndex:8]:nil;
                if(![remote hasPrefix:@"/data/app/"]||![remote hasSuffix:@"/base.apk"]||[remote containsString:@"\n"])ok=NO;
                if(ok){
                    backup=[NSTemporaryDirectory() stringByAppendingPathComponent:[NSUUID.UUID.UUIDString stringByAppendingString:@".apk"]];
                    pairedUSB(serial,@[@"pull",remote,backup],&ok);
                    NSData *data=ok?[NSData dataWithContentsOfFile:backup]:nil;
                    unsigned char sum[CC_SHA256_DIGEST_LENGTH];
                    if(data.length==3297){
                        CC_SHA256(data.bytes,(CC_LONG)data.length,sum);
                        NSMutableString *digest=[NSMutableString string];
                        for(int i=0;i<CC_SHA256_DIGEST_LENGTH;i++)[digest appendFormat:@"%02x",sum[i]];
                        ok=[digest isEqual:@"d2c65190130fd46fb97c00fc9866bfdcd96f7a6993ea753b624e5d452efb7a57"];
                    }else ok=NO;
                }
                if(ok)message=pairedUSB(serial,@[@"uninstall",@"local.tabbridge.viewer"],&ok);
                else message=@"The installed app could not be verified as the previous Viewer. It was left unchanged.";
                if(!ok){if(backup)[NSFileManager.defaultManager removeItemAtPath:backup error:nil];backup=nil;}
            }
            if(ok){
                message=pairedUSB(serial,@[@"install",@"-r",path],&ok);
                if([message containsString:@"Failure ["]||[message containsString:@"INSTALL_FAILED_"])ok=NO;
            }
            if(!ok&&backup&&!hasViewer(serial)){
                BOOL restored=NO;pairedUSB(serial,@[@"install",backup],&restored);
                if(restored)message=@"Update failed. Previous Viewer restored.";
            }
            if(backup)[NSFileManager.defaultManager removeItemAtPath:backup error:nil];
        }
        if(ok){
            ok=hasViewer(serial);
            if(!ok)message=@"Android did not confirm the Viewer package. Reconnect the cable and check again.";
        }
        BOOL conflict=!ok&&!replace&&[message containsString:@"INSTALL_FAILED_UPDATE_INCOMPATIBLE"];
        onMain(^{
            self.installBusy=NO;[self refresh];
            if(self.locked||self.inSleep)return;
            if(conflict&&!self.relay){
                NSAlert *confirm=[NSAlert new];confirm.messageText=@"Replace just the old TabBridge Viewer?";
                confirm.informativeText=@"The old Android app was signed with a different key. Replacing it removes its local data. Display preferences stay on this Mac.";
                [confirm addButtonWithTitle:@"Cancel"];[confirm addButtonWithTitle:@"Replace viewer"];
                self.installBusy=YES;[self refresh];BOOL proceed=[confirm runModal]==NSAlertSecondButtonReturn;
                self.installBusy=NO;[self refresh];
                if(proceed&&!self.relay){[self installFor:serial model:name xiaomi:mi replace:YES];return;}
                [self say:@"Viewer unchanged" detail:@"Use WebView with the current app."];return;
            }
            if(ok){[self viewerInstalled:name];return;}
            BOOL restricted=tbInstallRestricted(message);
            NSString *help=restricted?(mi?@"Xiaomi blocked or cancelled the install. Check Settings → Additional settings → Developer options → Install via USB, then retry and approve the prompt on your Pad.":@"Android blocked or cancelled the install. Unlock the device and approve the install prompt. Respect any device policy."):message;
            if(!help.length)help=@"No reply from Android. Check the cable and install prompt.";
            [self say:@"Could not install Viewer" detail:help];
            NSAlert *alert=[NSAlert new];alert.messageText=[@"Could not install on " stringByAppendingString:name];
            alert.informativeText=help;
            [alert addButtonWithTitle:@"Close"];
            BOOL manual=!replace&&!conflict&&[serial isEqual:expected]&&path&&!installedBefore&&(restricted||[message containsString:@"timed out"]||[message containsString:@"streamed install"]);
            if(manual){
                alert.informativeText=[help stringByAppendingString:@"\n\nYou can also copy the APK to Downloads and open it on Android. This does not install it or change permissions."];
                [alert addButtonWithTitle:@"Copy APK to Downloads"];
                [alert addButtonWithTitle:@"Retry USB"];
            }
            self.installBusy=YES;[self refresh];NSModalResponse choice=[alert runModal];
            self.installBusy=NO;[self refresh];
            if(!manual||self.locked||self.inSleep)return;
            if(choice==NSAlertSecondButtonReturn)[self copyViewer:serial model:name];
            if(choice==NSAlertThirdButtonReturn)[self installFor:serial model:name xiaomi:mi replace:NO];
        });
    });
}
-(void)checkAnimation{
    if(!self.live||!self.relay||!self.display||!TBRunMotionCheck(self.display.displayID,self.relay.fps,self.relay.crisp,self.relay))return;
    self.testRGB=self.relay.guardedPatches;self.testPatches=0;self.testNative=self.relay.guardedLarge;
    self.testMasked=self.relay.videoCount;self.testLarge=0;self.testVideos=0;
    if(self.relay.crisp)self.relay.selectionTestUntil=NSProcessInfo.processInfo.systemUptime+2.44;
    self.sampleBegin=0;self.testGeneration=self.relay.generation;self.testTime=NSProcessInfo.processInfo.systemUptime;self.checkResult=nil;
    if(self.relay.crisp){
        Relay *r=self.relay;
        double started=self.testTime;
        self.tabFrames=0;self.slideFrames=0;self.tabAck=0;self.slideAck=0;
        for(int i=0;i<2;i++){
            later(i?5.39:4.09,^{
                if(self.relay!=r||self.testTime!=started)return;
                unsigned before=r.paintCount,acks=r.animationAcks,exactBefore=r.exactFrames;
                later(i?.82:.98,^{
                    if(self.relay!=r||self.testTime!=started||self.testGeneration!=r.generation)return;
                    unsigned count=r.paintCount>=before?r.paintCount-before:0;
                    if(r.exactFrames>exactBefore)count+=r.exactFrames-exactBefore;
                    double ms=r.animationAcks>acks?r.animationAck:0;
                    if(i){self.slideFrames=count;self.slideAck=ms;}
                    else{self.tabFrames=count;self.tabAck=ms;}
                });
            });
        }
        r.testDragMS=0;r.testDragStart=0;r.testHoldStart=0;self.dragSharp=NO;self.trialFrames=0;
        later(2.85,^{
            if(self.relay!=r||self.testTime!=started)return;
            unsigned before=r.dragFrames;
            later(.82,^{
                if(self.relay!=r||self.testTime!=started||self.testGeneration!=r.generation)return;
                self.trialFrames=r.dragFrames-before;
                self.dragSharp=r.settled&&r.testDragMS>0&&self.trialFrames;
            });
        });
        self.openingPaint=0;self.openingCount=0;self.openingNative=0;self.openingSharp=NO;
        later(1.56,^{
            if(self.relay!=r||self.testTime!=started)return;
            self.testPatches=r.guardedPatches-self.testRGB;
            self.testLarge=r.guardedLarge-self.testNative;
            self.testVideos=r.videoCount>=self.testMasked?r.videoCount-self.testMasked:0;
            unsigned painted=r.paintCount,bursts=r.openingBursts,native=r.windowCount;
            later(.85,^{
                if(self.relay!=r||self.testTime!=started||self.testGeneration!=r.generation)return;
                self.openingPaint=r.paintCount>=painted?r.paintCount-painted:0;
                self.openingCount=r.openingBursts-bursts;
                self.openingNative=r.windowCount-native;
                self.openingSharp=r.settled&&self.openingPaint&&self.openingCount;
            });
        });
    }
    self.relay.peakFPS=0;[self refresh];self.checkMotion.enabled=NO;
}
-(void)sleep:(NSNotification*)n{
    self.resumeKey=nil;self.relay.allowText=NO;self.inSleep=YES;[self.host stop];self.host=nil;
    if(self.relay){[self finish:@"Mac asleep" detail:@"The paired device will reconnect after wake if enabled."];self.skipAuto=NO;}
}
-(void)wake:(NSNotification*)n{self.inSleep=NO;}
-(void)clear{
    self.resumeKey=nil;self.resumeOwner=nil;self.resumeUntil=0;self.requestUntil=0;self.smartUSB.hidden=YES;
    if(self.relay){
        self.relay.allowText=NO;
        if(self.live&&!self.testing)tbHistory(prefs,self.model,@"Disconnected",self.relay.wireless?[prefs dataForKey:@"wifiKey"]:tbWiredMatch(prefs,self.serial,self.relay.usbIdentity)[@"wifiKey"]);
        [self.transport selectItemAtIndex:self.relay.wireless?1:0];
        if(self.switching&&!self.relay.wireless){[self.host stop];self.host=nil;}
        self.relay.candidate=nil;self.relay.enrollment=nil;
    }
    self.switching=NO;self.switchNumber++;self.switchMessage=nil;
    BOOL viewerOpen=self.openingApp;
    [self releaseAudio];self.routeProblem=nil;[self.relay stop];self.relay=nil;[self.power stop];self.power.selected=NO;self.power.original=0;[self.dock selectItemAtIndex:0];self.displayChange=0;
    [self.stream stopCaptureWithCompletionHandler:^(NSError *e){}];self.stream=nil;
    self.askMic.enabled=NO;self.display=nil;self.live=NO;self.relaunching=NO;self.testTime=0;self.checkResult=nil;
    NSString *p=self.forward,*serial=self.serial;self.forward=nil;self.serial=nil;
    if(p)dispatch_async(self.worker,^{
        BOOL ok;pairedUSB(serial,@[@"reverse",@"--remove",p],&ok);
        if(viewerOpen&&[serial isEqual:cableID()])pairedUSB(serial,@[@"shell",@"am",@"force-stop",@"local.tabbridge.viewer"],&ok);
    });
}
-(void)finish:(NSString*)title detail:(NSString*)msg{
    self.skipAuto=YES;[self clear];self.waiting=NO;[self refresh];[self say:title detail:msg];
}
-(BOOL)applicationShouldTerminateAfterLastWindowClosed:(NSApplication*)app{return !self.background.state;}
-(BOOL)windowShouldClose:(NSWindow*)win{
    if(win==self.window&&self.background.state){[win orderOut:nil];return NO;}
    return YES;
}
-(BOOL)applicationShouldHandleReopen:(NSApplication*)app hasVisibleWindows:(BOOL)visible{[self showDesk];return YES;}
-(void)allowRecovery{
    if(!self.relay.wireless||self.locked||!self.live||self.switching)return;
    NSString *key=self.relay.key;NSData *owner=[prefs dataForKey:@"wifiKey"];
    [self clear];self.resumeOwner=owner;self.resumeKey=key;
    self.resumeUntil=NSProcessInfo.processInfo.systemUptime+45;
}
-(void)applicationWillTerminate:(NSNotification*)n{
    [self.tv.tools stop];[self.host stop];[self clear];dispatch_semaphore_t sem=dispatch_semaphore_create(0);
    dispatch_async(self.worker,^{dispatch_semaphore_signal(sem);});
    dispatch_semaphore_wait(sem,dispatch_time(DISPATCH_TIME_NOW,1*NSEC_PER_SEC));
}
-(void)toggle{
    if(self.switching)return;
    if(self.pendingRoute){[self startRoute];return;}
    if(self.wifiMode){if(self.relay){[self clear];[self wifiStatus];}else if(self.host.trusted)[self requestViewer];else [self directPair];return;}
    if(self.relay){[self finish:@"Disconnected" detail:@"Click Connect to start a new session."];return;}
    [self begin:NO];
}
-(void)testUSB{[self begin:YES];}
-(void)begin:(BOOL)test{
    if(!adbPath()){[self setupUSB];return;}
    if(!test&&!CGPreflightScreenCaptureAccess()){[self request];return;}
    BOOL reconnect=self.awaitingPlug;self.awaitingPlug=NO;
    self.testing=test;self.openingApp=NO;self.fallback=NO;
    self.lastRepair=0;self.skipAuto=YES;
    NSString *expected=reconnect?self.paired:self.applySerial;self.applySerial=nil;
    Relay *r=[Relay new];r.sharp=!test;r.adaptive=!test;self.relay=r;
    if(![r start]){[self finish:@"Cannot open local connection" detail:@"Reopen TabBridge from Finder and try again."];return;}
    [self refresh];[self say:@"Checking the USB cable…" detail:@"Allow USB debugging on your device if prompted."];
    dispatch_async(self.worker,^{
        BOOL ok;NSString *serial=cableID();NSString *model=device(&ok);
        if(ok&&(!serial.length||(expected&&![serial isEqual:expected]))){ok=NO;model=@"The paired device is no longer on USB.";}
        CGSize panel=ok?panelPixels(serial):CGSizeZero;
        int hz=ok?panelRate(serial):0;
        if(ok&&![serial isEqual:cableID()]){ok=NO;model=@"The USB device changed. Click Connect again.";}
        onMain(^{
            if(self.relay!=r)return;
            if(!ok){[self finish:@"Device not ready" detail:model];return;}
            self.model=model;self.serial=serial;
            [self identify:serial model:model panel:panel hz:hz];
            if(test){r.latest=[self card];[self launch:r];return;}
            [self startScreen:r panel:panel hz:hz model:model];
        });
    });
}
-(void)startScreen:(Relay*)r panel:(CGSize)panel hz:(int)hz model:(NSString*)model{
            self.edited=NO;
            r.audioEnabled=NO;
            r.autoQuality=self.quality.state&&!self.testing;r.touch=self.touchBox.state&&!self.locked;
            int chosen=(int)self.mode.selectedItem.tag;
            TBDesktop plan=tbDesktop(panel,chosen,(int)self.scale.indexOfSelectedItem);
            CGSize size=plan.backing;
            self.width=(unsigned)size.width;self.height=(unsigned)size.height;
            self.nativeMode=CGSizeEqualToSize(size,panel);
            self.retina=plan.hidpi;
            r.fps=tbRate(hz,(int)self.rates.selectedItem.tag);
            r.crisp=self.crispBox.state==NSControlStateValueOn;
            r.preferNative=self.renderer.indexOfSelectedItem==1;
            r.videoWidth=tbVideoWidth(size,r.fps);
            self.applied=[self choices];
            int displayHz=MAX(60,r.fps);
            [self say:@"Creating the second desktop…" detail:[NSString stringWithFormat:@"%@   ·   %u × %u pixels",model,self.width,self.height]];
            CGDirectDisplayID original=CGMainDisplayID();self.power.original=original;
            if(r.sharingMain){
                r.displayID=original;
                CGDisplayModeRef m=CGDisplayCopyDisplayMode(original);
                if(!m){[self finish:@"No active main screen" detail:@"Use the extended desktop."];return;}
                CGSize pixels=CGSizeMake(CGDisplayModeGetPixelWidth(m),CGDisplayModeGetPixelHeight(m));CGDisplayModeRelease(m);
                if(!pixels.width||pixels.height>pixels.width){[self finish:@"Landscape screen needed" detail:@"Use the extended desktop."];return;}
                CGSize fit=tbCanvas(pixels,0);
                self.width=fit.width;self.height=fit.height;r.videoWidth=tbVideoWidth(fit,r.fps);
                [self capture:r attempts:4];return;
            }
            if(!CGSizeEqualToSize(plan.backing,plan.output)){
                r.panelFit=[[TBPanelFit alloc]initWithOutput:plan.output];
                if(!r.panelFit){[self finish:@"Cannot fit this resolution" detail:@"Use Auto to view the native desktop."];return;}
            }
            r.videoWidth=tbVideoWidth(plan.output,r.fps);
            self.display=makeDisplay(self.width,self.height,self.retina,displayHz);
            if(!self.display){[self finish:@"Virtual display unavailable" detail:@"This version of macOS could not create a virtual monitor."];return;}
            later(.6,^{if(self.relay!=r)return;
                separateDisplay(self.display.displayID);
                later(.8,^{
                    if(self.relay!=r)return;
                    setDesktopSize(self.display.displayID,self.width,self.height,self.retina,displayHz);
                    positionDisplay(self.display.displayID,original,self.side.indexOfSelectedItem==1);
                    later(.7,^{[self capture:r attempts:5];});
                });
            });
}
-(NSData*)card{
    NSImage *image=[[NSImage alloc]initWithSize:NSMakeSize(1280,800)];[image lockFocus];
    [[NSColor colorWithRed:.035 green:.08 blue:.14 alpha:1]setFill];NSRectFill(NSMakeRect(0,0,1280,800));
    NSArray *lines=@[@"TABBRIDGE    /    USB-C",@"Your device is connected.",@"Click Disconnect on the Mac, then Connect to extend your desktop."];
    for(int j=0;j<3;j++){
        NSDictionary *style=@{NSFontAttributeName:[NSFont systemFontOfSize:(int[]){24,66,28}[j] weight:NSFontWeightMedium],NSForegroundColorAttributeName:j?NSColor.whiteColor:NSColor.systemMintColor};
        NSString *s=lines[j];[s drawAtPoint:NSMakePoint((1280-[s sizeWithAttributes:style].width)/2,(int[]){500,364,292}[j]) withAttributes:style];
    }
    [image unlockFocus];return [[NSBitmapImageRep imageRepWithData:image.TIFFRepresentation] representationUsingType:NSBitmapImageFileTypeJPEG properties:@{}];
}
-(void)capture:(Relay*)r attempts:(int)attempts{
    if(self.relay!=r)return;
    CGDirectDisplayID i=r.sharingMain?r.displayID:self.display.displayID;
    [SCShareableContent getShareableContentExcludingDesktopWindows:NO onScreenWindowsOnly:YES completionHandler:^(SCShareableContent *content,NSError *error){
        onMain(^{
            if(self.relay!=r)return;
            SCDisplay *target=nil;for(SCDisplay *d in content.displays)if(d.displayID==i)target=d;
            if(error){[self finish:@"Screen recording unavailable" detail:error.localizedDescription];return;}
            if(!target||(!r.sharingMain&&!tbActiveDesktop(i))){
                if(attempts)later(.5,^{[self capture:r attempts:attempts-1];});
                else [self finish:@"Cannot extend this display" detail:@"Check your Mac display settings and turn off mirroring. Then try again."];
                return;
            }
            SCContentFilter *filter=[[SCContentFilter alloc]initWithDisplay:target excludingWindows:@[]];
            SCStreamConfiguration *config=[SCStreamConfiguration new];
            config.width=self.width;config.height=self.height;
            config.showsCursor=!r.sharp;if(r.sharp)[r trackPointer:i];config.capturesAudio=NO;config.queueDepth=r.fps>60?7:(r.adaptive?5:3);
            config.colorSpaceName=kCGColorSpaceSRGB;
            config.minimumFrameInterval=r.fps==120?kCMTimeZero:CMTimeMake(1,r.fps);config.pixelFormat=kCVPixelFormatType_32BGRA;
            config.captureResolution=SCCaptureResolutionBest;
            r.quality=self.nativeMode?.93:(self.width==1280?.70:.83);
            __weak Relay *weak=r;
            r.failure=^(NSString *msg){onMain(^{if(weak&&self.relay==weak)[self finish:@"Stream ended" detail:msg];});};
            self.stream=[[SCStream alloc]initWithFilter:filter configuration:config delegate:r];
            NSError *err=nil;
            if(![self.stream addStreamOutput:r type:SCStreamOutputTypeScreen sampleHandlerQueue:dispatch_queue_create("TabBridge.encode",DISPATCH_QUEUE_SERIAL) error:&err]){
                [self finish:@"Cannot capture desktop" detail:err.localizedDescription];return;
            }
            [self.stream startCaptureWithCompletionHandler:^(NSError *e){
                onMain(^{
                    if(self.relay!=r)return;
                    if(e)[self finish:@"Cannot start capture" detail:e.localizedDescription];else [self launch:r];
                });
            }];
        });
    }];
}
-(void)launch:(Relay*)r{
    if(r.wireless){
        r.prepared=YES;self.started=NSProcessInfo.processInfo.systemUptime;
        [self say:@"Wi-Fi connected" detail:@"Waiting for the first frame…"];[self monitor:r];return;
    }
    [self say:@"Opening the display…" detail:@"Keep the device unlocked."];
    NSString *port=[NSString stringWithFormat:@"tcp:%d",r.port];
    NSString *serial=self.serial;
    dispatch_async(self.worker,^{
        BOOL ok=NO;
        if([serial isEqual:cableID()])pairedUSB(serial,@[@"reverse",@"--no-rebind",port,port],&ok);
        BOOL forwarded=ok;
        BOOL app=NO;
        if(ok&&!r.ended){
            NSString *url=[NSString stringWithFormat:@"http://127.0.0.1:%d/#%@",r.port,r.key];
            app=hasViewer(serial)&&showViewer(serial,url,YES,r.preferNative);
            ok=app||showViewer(serial,url,NO,NO);
        }
        if(r.ended&&forwarded){pairedUSB(serial,@[@"reverse",@"--remove",port],&ok);return;}
        onMain(^{
            if(self.relay!=r){
                if(forwarded)dispatch_async(self.worker,^{BOOL unused;pairedUSB(serial,@[@"reverse",@"--remove",port],&unused);});
                return;
            }
            self.openingApp=app;if(forwarded)self.forward=port;
            if(!ok){[self finish:@"USB connection failed" detail:@"Unlock the device and connect it again."];return;}
            self.started=NSProcessInfo.processInfo.systemUptime;[self monitor:r];
        });
    });
}
-(void)repairLink:(Relay*)r browser:(BOOL)browser{
    if(self.relaunching)return;
    self.lastRepair=NSProcessInfo.processInfo.systemUptime;
    self.relaunching=YES;
    NSString *serial=self.serial,*port=self.forward;
    dispatch_async(self.worker,^{
        BOOL same=[serial isEqual:cableID()];
        if(same&&!r.ended){
            BOOL ok;NSString *rules=pairedUSB(serial,@[@"reverse",@"--list"],&ok);
            if(![rules containsString:[NSString stringWithFormat:@"%@ %@",port,port]]){
                pairedUSB(serial,@[@"reverse",@"--no-rebind",port,port],&ok);
            }
            if(!r.ended&&ok&&(!r.connected||browser)){
                NSString *url=[NSString stringWithFormat:@"http://127.0.0.1:%d/#%@",r.port,r.key];
                showViewer(serial,url,!browser&&hasViewer(serial),r.preferNative&&(!r.drawn||r.nativeActive));
            }
        }
        onMain(^{if(self.relay==r)self.relaunching=NO;});
    });
}
-(void)monitor:(Relay*)r{
    if(self.relay!=r)return;
    if(r.deviceDisconnect){[self finish:@"Disconnected from Android" detail:@"Click Connect to start again."];return;}
    [self cableHint:r];
    double now=NSProcessInfo.processInfo.systemUptime;
    if(!self.testing&&!r.sharingMain&&!self.locked&&r.drawn&&r.connected&&now-r.lastAck<3&&tbActiveDesktop(r.displayID))
        [self.power keep:r.displayID];
    else [self.power stop];
    [self reportAudio];
    if(!self.testing&&(r.sharingMain?r.displayID!=CGMainDisplayID():!tbActiveDesktop(self.display.displayID))){
        if(!r.sharingMain){
            if(!self.displayChange)self.displayChange=now;
            if(now-self.displayChange<3.5){later(.25,^{[self monitor:r];});return;}
        }
        [self finish:@"Display configuration changed" detail:@"Use Connect to start a new extended desktop."];return;
    }
    self.displayChange=0;
    [self checkRoute:r now:now];
    if(self.switching){later(.25,^{[self monitor:r];});return;}
    if(r.drawn&&r.connected&&now-r.lastAck<4){
        if(!self.live){
            self.live=YES;[self refresh];
            if(!self.testing){
                tbHistory(prefs,self.model,r.wireless?@"Connected · Wi-Fi":@"Connected · USB-C",r.wireless?[prefs dataForKey:@"wifiKey"]:tbWiredMatch(prefs,self.serial,r.usbIdentity)[@"wifiKey"]);
                if(self.serial&&self.applied)[prefs setObject:self.applied forKey:tbDeviceKey(self.serial)];
                if(!r.wireless&&self.autoLink.state){self.paired=self.serial;[prefs setObject:self.serial forKey:@"authorizedCable"];}
            }
        }

        if(self.testing){
            [self say:@"USB test passed" detail:[NSString stringWithFormat:@"%@ drew the test image. Click Disconnect, then Connect to start your second desktop.",self.model]];
        }else{
            CGRect box=CGDisplayBounds(r.displayID);
            NSString *edge=r.sharingMain||CGMainDisplayID()==r.displayID?@"main":box.origin.x<0?@"left":@"right";
            CGDisplayModeRef current=CGDisplayCopyDisplayMode(r.displayID);
            if(!current)return [self finish:@"Display unavailable" detail:@"Please reconnect."];
            size_t pw=CGDisplayModeGetPixelWidth(current),ph=CGDisplayModeGetPixelHeight(current);
            double refresh=CGDisplayModeGetRefreshRate(current);CGDisplayModeRelease(current);
            BOOL exact=pw==self.width&&ph==self.height&&r.decodedWidth==self.width&&r.decodedHeight==self.height;
            if(!r.sharingMain&&box.origin.x!=0&&!self.edited){
                BOOL left=box.origin.x<0;
                if(self.side.indexOfSelectedItem!=(left?1:0)){
                    [self.side selectItemAtIndex:left?1:0];
                    self.applied=[self choices];[prefs setObject:self.applied forKey:tbDeviceKey(self.serial)];
                }
            }
            NSString *title=r.adaptive?@"Monitor connected":(r.sharp&&exact?@"Lossless RGB is live":@"Extended desktop is live");
            NSString *path=r.nativeActive?@"Native":r.fullApp?(r.preferNative?@"WebView fallback":@"WebView"):(r.fullscreen?@"Browser":@"Browser • tap Full screen");
            if(r.wireless)title=r.sharingMain?@"Wi-Fi · Main screen":@"Wi-Fi · Extended desktop";
            if(!r.sharingMain){
                BOOL lid=tbAC()&&tbClosed();
                self.dock.enabled=!lid;
                [self.dock selectItemAtIndex:CGMainDisplayID()==r.displayID?1:0];
            }
            if(!self.testTime)self.checkMotion.enabled=!self.pendingRoute&&independent(r.displayID)&&!r.sharingMain;
            if(!r.sharingMain&&CGMainDisplayID()==r.displayID)title=r.wireless?@"Wi-Fi · Android is main":@"USB · Android is main";
            if(self.edited)title=r.wireless?@"Apply to reconnect automatically":@"Apply & reconnect to switch";
            NSString *pipeline=r.crisp&&r.settled?@"Lossless RGB":r.videoPath==1?@"H.264":r.videoPath==2?@"JPEG":r.sharp?@"RGB":@"JPEG";
            NSString *cursor=r.sharp?(r.pointerReady?(r.pointerMoves?@"Pointer active":@"Pointer ready"):@"Starting pointer…"):@"System cursor";
            NSString *quality=r.settled?@"Lossless detail":r.videoWidth&&r.videoPath==1?[NSString stringWithFormat:@"%d px motion",r.videoWidth]:@"Live";
            if(r.crisp&&!r.settled&&r.videoPath==1)quality=@"Motion regions";
            if(r.crisp&&r.settled&&now<r.clickUntil)quality=@"Native detail";
            NSString *hint=[NSString stringWithFormat:@"%@   ·   %@   ·   %@",pipeline,quality,cursor];
            if(self.testTime>0){
                double elapsed=now-self.testTime-(r.crisp?TBScrollStart:0);
                if(self.testGeneration!=r.generation){
                    self.checkResult=@"Display session changed. Run the test again.";self.testTime=0;[self refresh];
                }else if(elapsed<5.35){
                    if(elapsed<0){
                        hint=elapsed+TBScrollStart>5.25?@"Checking horizontal slide…":elapsed+TBScrollStart>3.81?@"Checking repeated tabs…":elapsed+TBScrollStart>2.49?@"Checking drag over your desktop…":elapsed+TBScrollStart<1.56?@"Checking menu shadows over your desktop…":@"Checking window opening…";
                    }
                    else hint=@"Measuring motion on your device…";
                    // Discard the startup and end of the animation. Use one
                    // stable interval and actual elapsed times for all rates.
                    if(elapsed>=.75&&!self.sampleBegin&&now-r.lastAck<.25){
                        self.sampleBegin=now;self.testAck=r.lastAck;
                        self.testBegin=r.videoCount;self.testPaint=r.paintCount;self.testTicks=r.tickCount;
                        self.testCapture=r.captures;
                    }else if(self.sampleBegin&&elapsed<4.85&&now-r.lastAck<.25){
                        double seconds=r.lastAck-self.testAck;
                        if(seconds>=2.5&&r.videoCount>=self.testBegin&&r.paintCount>=self.testPaint&&r.tickCount>=self.testTicks){
                            self.checkResult=[NSString stringWithFormat:@"%.1f s avg   ·   Mac %.0f   ·   Decoded %.0f fps\nViewer %.0f distinct fps   ·   %.0f animation ticks/s",
                                seconds,(r.captures-self.testCapture)/(now-self.sampleBegin),(r.videoCount-self.testBegin)/seconds,
                                (r.paintCount-self.testPaint)/seconds,(r.tickCount-self.testTicks)/seconds];
                        }
                    }
                }else{
                    if(!self.checkResult)self.checkResult=@"Insufficient motion data. Run the test again.";
                    else if(r.crisp){
                        self.checkResult=[self.checkResult stringByAppendingFormat:@"\nSelections   ·   %u RGB (%u large)   ·   %u video\nOpening   ·   %u drawn   ·   %u native crops   ·   %@",self.testPatches,self.testLarge,self.testVideos,self.openingPaint,self.openingNative,self.openingSharp?@"RGB restored":@"Retry"];
                        NSString *drag=self.dragSharp?[NSString stringWithFormat:@"Drag   ·   %.0f ms to viewer ack   ·   %u sent   ·   RGB restored",r.testDragMS,self.trialFrames]:@"Drag   ·   Incomplete sample, retry";
                        NSArray *lines=[self.checkResult componentsSeparatedByString:@"\n"];
                        NSString *tab=self.tabAck?[NSString stringWithFormat:@"Tab strip   ·   %u drawn   ·   %.0f ms viewer ack",self.tabFrames,self.tabAck]:@"Tab strip   ·   Retry";
                        NSString *slide=self.slideAck?[NSString stringWithFormat:@"Slide   ·   %u drawn   ·   %.0f ms viewer ack",self.slideFrames,self.slideAck]:@"Slide   ·   Retry";
                        if(lines.count==4)self.checkResult=[NSString stringWithFormat:@"%@\n%@\n%@\n%@",lines[1],tab,slide,drag];
                    }
                    self.testTime=0;[self refresh];
                }
            }
            NSString *hz=[NSString stringWithFormat:@"%d FPS target · %.0f Hz",r.fps,refresh];
            NSString *stats=self.checkResult;
            if(r.crisp&&!stats)stats=r.videoPath==2?@"JPEG fallback. Reconnect to retry hardware video.":@"Crisp & Clear keeps still areas sharp.";
            if(r.crisp&&!self.testTime&&(r.actualPatches||r.dragMS>0)&&r.videoPath!=2){
                if(!self.checkResult)stats=[NSString stringWithFormat:@"%u native updates   ·   %u animations",r.actualPatches,r.openingBursts];
                else cursor=[NSString stringWithFormat:@"Clicks · %u RGB",r.actualPatches];
                if(r.dragMS>0)cursor=[NSString stringWithFormat:@"Last drag %.0f ms",r.dragMS];
                if(!r.dragMS&&r.exactFrames)cursor=[NSString stringWithFormat:@"%u exact frames",r.exactFrames];
                hint=[NSString stringWithFormat:@"%@   ·   %@   ·   %@",pipeline,quality,cursor];
            }
            if(!self.testTime&&!self.checkResult&&r.preferNative&&!r.nativeActive)
                stats=@"Native unavailable. Using WebView or browser. Disconnect and install the latest viewer to retry.";
            if(self.edited)stats=self.renderer.indexOfSelectedItem?@"Native is experimental. Frame rate may vary.":@"WebView is recommended for 120 FPS.";
            if(r.panelFit&&r.snapped&&!self.testTime&&!self.checkResult&&!self.edited)
                stats=[NSString stringWithFormat:@"%@ rendering  ·  %u × %u → %d × %d",self.retina?@"2×":@"1×",self.width,self.height,r.decodedWidth,r.decodedHeight];
            if(r.swipeTime&&now-r.swipeTime<4&&!self.testTime&&!self.edited)
                stats=r.swipeNext?@"Three-finger swipe left  ·  Next Space requested":@"Three-finger swipe right  ·  Previous Space requested";
            NSString *details=[NSString stringWithFormat:@"%@   ·   %d × %d   ·   %@\n%.0f × %.0f workspace  ·  %@  ·  %@\n%@\n%@",path,r.decodedWidth,r.decodedHeight,r.snapped?@"Pixel aligned":@"Fit",box.size.width,box.size.height,edge,hz,hint,self.testTime>0?(r.crisp?[NSString stringWithFormat:@"%@   ·   %u native patches%@",pipeline,r.guardedPatches-self.testRGB,r.exactFrames?[NSString stringWithFormat:@"   ·   %u exact frames",r.exactFrames]:@""]:@""):(stats?:@"")];
            if(!r.wireless&&!self.edited&&!self.testTime)title=r.sharingMain?@"USB-C · Main screen":CGMainDisplayID()==r.displayID?@"USB-C · Android is main":@"USB-C · Extended desktop";
            if(self.pendingRoute){
                title=r.wireless?@"Wi-Fi active · USB-C selected":@"USB-C active · Wi-Fi selected";
                details=[self routeHelp];
                if(self.switchMessage&&now<self.messageUntil)details=[NSString stringWithFormat:@"%@\n%@",self.switchMessage,details];
            }else if(self.switchMessage&&now<self.messageUntil){
                details=[NSString stringWithFormat:@"%@\n%@",self.switchMessage,r.wireless?@"Wi-Fi is still connected.":@"USB-C is still connected."];
            }
            if(![self.status.stringValue isEqual:title]||![self.detail.stringValue isEqual:details])[self say:title detail:details];
        }
    }
    if(!self.live&&self.openingApp&&!self.fallback&&now-self.started>14&&!r.drawn){
        self.fallback=YES;[self repairLink:r browser:YES];
    }
    if(!self.live&&now-self.started>35){[self finish:@"No picture confirmed" detail:@"Unlock your device and reconnect."];return;}
    if(self.live&&now-r.lastAck>3.2){
        if(r.wireless){if(now-r.lastAck>7){[self allowRecovery];[self wifiStatus];return;}}
        else if(self.autoLink.state&&!self.testing&&now-self.lastRepair>3.0&&now-r.lastAck<8){
            [self say:@"Reconnecting…" detail:@"Waiting for the same device over USB."];
            [self repairLink:r browser:NO];
        }
        if(!r.wireless&&now-r.lastAck>(self.autoLink.state?8:4)){
            BOOL resume=self.autoLink.state&&!self.testing;
            [self finish:@"Device disconnected" detail:resume?@"Reconnect your paired device. TabBridge is waiting for USB.":@"Click Connect to start again."];
            if(resume)self.skipAuto=NO;
            return;
        }
    }
    later(.5,^{[self monitor:r];});
}
@end
int main(int argc,const char **argv){
    @autoreleasepool{
        NSApplication *app=NSApplication.sharedApplication;
        [app setActivationPolicy:NSApplicationActivationPolicyRegular];
        Bridge *delegate=[Bridge new];app.delegate=delegate;[app run];
    }return 0;
}
