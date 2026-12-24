#import "DeviceSettings.h"
static void onMain(void (^block)(void)){dispatch_async(dispatch_get_main_queue(),block);}
static void later(double seconds,void (^block)(void)){
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW,(int64_t)(seconds*NSEC_PER_SEC)), dispatch_get_main_queue(),block);
}
static NSString *support(void){
    return [NSHomeDirectory() stringByAppendingPathComponent:@"Library/Application Support/TabBridge"];
}
static NSString *adbPath(void){
    for(NSString *p in @[[support() stringByAppendingPathComponent:@"platform-tools/adb"],@"~/Library/Android/sdk/platform-tools/adb",@"/opt/homebrew/bin/adb",@"/usr/local/bin/adb"]){
        if([NSFileManager.defaultManager isExecutableFileAtPath:p.stringByExpandingTildeInPath])return p.stringByExpandingTildeInPath;
    }
    return nil;
}
// Android may wait for an on-device confirmation before returning a result.
static int tbToolSeconds(NSArray *args){
    if(args.count>=8&&[args.firstObject isEqual:@"-H"]&&[args[2] isEqual:@"-P"])args=[args subarrayWithRange:NSMakeRange(4,args.count-4)];
    return args.count>=4 && [args[0] isEqual:@"-s"] && [args[2] isEqual:@"install"] ? 120 : 12;
}
static BOOL tbInstallRestricted(NSString *reply){
    NSString *r=reply.uppercaseString;
    return [r containsString:@"INSTALL_FAILED_USER_RESTRICTED"] ||
           [r containsString:@"INSTALL_CANCELED_BY_USER"] ||
           [r containsString:@"INSTALL CANCELLED BY USER"] ||
           [r containsString:@"INSTALL CANCELED BY USER"] ||
           [r containsString:@"INSTALL VIA USB"];
}
static BOOL tbXiaomi(NSString *maker){
    NSString *m=maker.lowercaseString;
    return [m containsString:@"xiaomi"]||[m isEqual:@"redmi"]||[m isEqual:@"poco"];
}
static NSString *runTool(NSString *path,NSArray *args,BOOL *ok){
    *ok=NO;if(!path)return @"Missing tool";
    NSTask *task=[NSTask new];NSPipe *pipe=[NSPipe pipe];
    task.executableURL=[NSURL fileURLWithPath:path];task.arguments=args;
    task.standardOutput=pipe;task.standardError=pipe;
    NSError *err=nil;
    if(![task launchAndReturnError:&err])return err.localizedDescription;
    int seconds=tbToolSeconds(args);
    __weak NSTask *weakTask=task;
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW,seconds*NSEC_PER_SEC),dispatch_get_global_queue(0,0),^{
        NSTask *running=weakTask;
        if(running.running)[running terminate];
    });
    NSData *data=[pipe.fileHandleForReading readDataToEndOfFile];[task waitUntilExit];
    *ok=task.terminationStatus==0;
    if(seconds==120&&task.terminationReason==NSTaskTerminationReasonUncaughtSignal)
        return @"Installation interrupted or timed out. Check Android for a pending install prompt.";
    NSString *s=[[NSString alloc] initWithData:data encoding:NSUTF8StringEncoding];
    return [s stringByTrimmingCharactersInSet:NSCharacterSet.whitespaceAndNewlineCharacterSet]?:@"";
}
static NSString *usb(NSArray *args,BOOL *ok){
    return runTool(adbPath(),[@[@"-d"] arrayByAddingObjectsFromArray:args],ok);
}
static NSString *device(BOOL *ok){
    NSString *model=usb(@[@"shell",@"getprop",@"ro.product.model"],ok);
    if(!*ok){
        if([model containsString:@"unauthorized"])return @"Unlock the device and allow USB debugging for this Mac. Then try again.";
        if([model containsString:@"more than one"])return @"Connect just one Android device by USB.";
        if([model containsString:@"offline"])return @"Device offline. Unlock it, reconnect the cable, then try again.";
        return [@"Check cable and USB debugging. " stringByAppendingString:model];
    }
    model=[model componentsSeparatedByString:@"\n"].lastObject;
    if(!model.length||model.length>100)model=@"Android";
    return model;
}
static void installUSB(void (^done)(NSString *)){
    NSURL *url=[NSURL URLWithString:@"https://dl.google.com/android/repository/platform-tools-latest-darwin.zip"];
    [[[NSURLSession sharedSession] downloadTaskWithURL:url completionHandler:^(NSURL *file, NSURLResponse *response,NSError *error){
        NSString *failure=error.localizedDescription;
        if(!failure&&[(NSHTTPURLResponse*)response statusCode]!=200)failure=@"Google download failed. Check your internet connection.";
        if(!failure){
            NSFileManager *fm=NSFileManager.defaultManager;
            NSString *temp=[NSTemporaryDirectory() stringByAppendingPathComponent:NSUUID.UUID.UUIDString];
            BOOL ok=NO;
            NSString *out=runTool(@"/usr/bin/ditto",@[@"-x",@"-k",file.path,temp],&ok);
            NSString *folder=[temp stringByAppendingPathComponent:@"platform-tools"];
            NSString *adb=[folder stringByAppendingPathComponent:@"adb"];
            if(!ok||![fm isExecutableFileAtPath:adb])failure=out.length?out:@"Could not extract Android tools.";
            else{
                NSString *info=runTool(adb,@[@"version"],&ok);
                if(!ok||![info containsString:@"Android Debug Bridge"])failure=@"Could not verify adb version.";
                else if(![fm createDirectoryAtPath:support() withIntermediateDirectories:YES attributes:nil error:&error]||
                        ![fm moveItemAtPath:folder toPath:[support() stringByAppendingPathComponent:@"platform-tools"] error:&error])failure=error.localizedDescription;
            }
            [fm removeItemAtPath:temp error:nil];
        }
        onMain(^{done(failure);});
    }] resume];
}

// Only the currently authorized, wired device can be remembered for reconnects.
static NSString *cableID(void){
    BOOL ok; NSString *s=usb(@[@"get-serialno"],&ok);
    s=[s componentsSeparatedByString:@"\n"].lastObject;
    if(!ok||!s.length||s.length>128||[s isEqual:@"unknown"]||[s rangeOfCharacterFromSet:[NSCharacterSet characterSetWithCharactersInString:@"0123456789abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ._:-"].invertedSet].location!=NSNotFound)return nil;
    return s;
}
static NSString *pairedUSB(NSString *serial,NSArray *args,BOOL *ok){
    if(!serial.length){*ok=NO;return @"No USB device.";}
    return runTool(adbPath(),[@[@"-s",serial] arrayByAddingObjectsFromArray:args],ok);
}
static CGSize panelPixels(NSString *serial){
    BOOL ok;
    NSString *response=pairedUSB(serial,@[@"shell",@"wm",@"size"],&ok);
    return ok?tbPanel(response):CGSizeZero;
}
static int panelRate(NSString *serial){
    BOOL ok;
    NSString *response=pairedUSB(serial,@[@"shell",@"dumpsys",@"display"],&ok);
    return ok?tbPeakHz(response):0;
}
static BOOL hasViewer(NSString *serial){
    BOOL ok;
    NSString *path=pairedUSB(serial,@[@"shell",@"pm",@"path",@"local.tabbridge.viewer"],&ok);
    return ok&&[path containsString:@"package:"]&&[path containsString:@"local.tabbridge.viewer"];
}
// A copied APK is not an installation. Check the version Android registered.
static BOOL tbViewerVersion(NSString *dump){
    NSRegularExpression *re=[NSRegularExpression regularExpressionWithPattern:@"(?m)^\\s*versionCode=20(?:\\s|$)" options:0 error:nil];
    return dump.length&&[re firstMatchInString:dump options:0 range:NSMakeRange(0,dump.length)]!=nil;
}
static BOOL currentViewer(NSString *serial){
    if(!hasViewer(serial))return NO;
    BOOL ok=NO;
    NSString *dump=pairedUSB(serial,@[@"shell",@"dumpsys",@"package",@"local.tabbridge.viewer"],&ok);
    return ok&&tbViewerVersion(dump);
}
static BOOL showViewer(NSString *serial,NSString *url,BOOL app,BOOL native){
    if(![serial isEqual:cableID()])return NO;
    BOOL ok;
    NSArray *args=app?@[@"shell",@"am",@"start",@"-S",@"-n",@"local.tabbridge.viewer/.UsbViewer",@"--es",@"url",url,@"--ez",@"native",native?@"true":@"false"]:
        @[@"shell",@"am",@"start",@"-a",@"android.intent.action.VIEW",@"-d",url];
    NSString *msg=pairedUSB(serial,args,&ok);
    if(app&&(!ok||[msg containsString:@"Error"]||[msg containsString:@"Exception"])){
        NSMutableArray *old=[args mutableCopy];old[5]=@"local.tabbridge.viewer/.Viewer";
        msg=pairedUSB(serial,old,&ok);
    }
    return ok&&![msg containsString:@"Error"]&&![msg containsString:@"Exception"];
}
