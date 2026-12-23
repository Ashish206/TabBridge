// Included in Bridge. The wired install target is independent of Wi-Fi trust.
-(void)viewerInstalled:(NSString*)name{
    NSString *detail=self.relay?@"Your Wi-Fi display is unchanged.":self.wifiMode?@"Choose USB-C to connect this device. Wi-Fi pairing is unchanged.":@"Click Connect to start your USB display.";
    [self say:@"Viewer installed" detail:detail];
    NSAlert *a=[NSAlert new];a.messageText=[@"Viewer installed on " stringByAppendingString:name];
    a.informativeText=detail;[a addButtonWithTitle:@"Done"];[a runModal];
}
-(void)copyViewer:(NSString*)serial model:(NSString*)name{
    self.installBusy=YES;[self refresh];[self say:@"Copying Viewer…" detail:@"Keep your USB cable connected."];
    dispatch_async(self.worker,^{
        BOOL ok=NO;
        NSString *path=[NSBundle.mainBundle pathForResource:@"TabBridgeViewer" ofType:@"apk"];
        NSString *file=[NSString stringWithFormat:@"TabBridgeViewer-1.0.0-%@.apk",[NSUUID.UUID.UUIDString substringToIndex:8]];
        NSString *remote=[@"/sdcard/Download/" stringByAppendingString:file];
        if(path&&[serial isEqual:cableID()]){
            pairedUSB(serial,@[@"push",path,remote],&ok);
            if(ok){
                NSString *size=pairedUSB(serial,@[@"shell",@"stat",@"-c",@"%s",remote],&ok);
                ok=ok&&size.longLongValue>0&&size.longLongValue==[NSFileManager.defaultManager attributesOfItemAtPath:path error:nil].fileSize;
            }
        }
        onMain(^{
            self.installBusy=NO;[self refresh];if(self.locked||self.inSleep)return;
            NSAlert *a=[NSAlert new];a.messageText=ok?@"APK copied. Finish on Android.":@"Could not confirm the copy";
            a.informativeText=ok?[NSString stringWithFormat:@"On %@, open Files → Downloads and tap %@. Choose Install. Once it finishes, click Check installation here.",name,file]:@"Check the USB connection and Downloads on Android. No installation was confirmed.";
            [self say:a.messageText detail:a.informativeText];
            if(ok)[a addButtonWithTitle:@"Check installation"];
            [a addButtonWithTitle:ok?@"Later":@"Close"];
            self.installBusy=YES;[self refresh];NSModalResponse answer=[a runModal];
            self.installBusy=NO;[self refresh];
            if(!ok||answer!=NSAlertFirstButtonReturn||self.locked||self.inSleep)return;
            self.installBusy=YES;[self refresh];
            dispatch_async(self.worker,^{
                BOOL installed=[serial isEqual:cableID()]&&currentViewer(serial);
                onMain(^{
                    self.installBusy=NO;[self refresh];if(self.locked||self.inSleep)return;
                    if(installed)[self viewerInstalled:name];
                    else {
                        NSAlert *check=[NSAlert new];check.messageText=@"Installation not confirmed";
                        check.informativeText=@"Open the APK in Downloads on the same device. Keep USB connected until Android finishes installing Viewer 1.0.0.";
                        [self say:check.messageText detail:check.informativeText];[check runModal];
                    }
                });
            });
        });
    });
}
-(void)installViewer{
    if(self.waiting||self.installBusy||self.locked||self.switching||self.inSleep||self.host.nearby)return;
    self.installBusy=YES;[self refresh];
    dispatch_async(self.worker,^{
        BOOL tools=adbPath()!=nil,ready=NO,prop=NO;
        NSString *serial=tools?cableID():nil;
        NSString *model=tools?device(&ready):nil;
        BOOL found=ready&&serial.length&&[serial isEqual:cableID()];
        NSString *maker=found?pairedUSB(serial,@[@"shell",@"getprop",@"ro.product.manufacturer"],&prop):nil;
        BOOL mi=prop&&tbXiaomi(maker);
        BOOL installed=found&&hasViewer(serial);
        NSString *name=mi&&![model.lowercaseString containsString:maker.lowercaseString]?[NSString stringWithFormat:@"%@ %@",maker,model]:model;
        onMain(^{
            if(self.locked||self.inSleep){self.installBusy=NO;[self refresh];return;}
            BOOL busy=self.relay&&(!self.relay.wireless||installed);
            NSAlert *a=[NSAlert new];a.messageText=found?[NSString stringWithFormat:@"USB · %@",name]:@"Install Viewer over USB";
            NSString *steps=@"Unlock Android. In Settings → About phone or tablet, tap Build number (Xiaomi OS or MIUI version on Xiaomi) 7 times. Turn on USB debugging in Developer options. Connect a data cable and allow only your own Mac.";
            if(busy)a.informativeText=@"Disconnect your current display before updating an existing Viewer. Your Wi-Fi pairing will be kept.";
            else if(!tools)a.informativeText=[steps stringByAppendingString:@"\n\nInstall the USB tools, then reopen Install Viewer."];
            else if(!found)a.informativeText=[NSString stringWithFormat:@"%@\n\n%@",(!ready&&model.length&&model.length<180)?model:@"Connect one authorized Android device.",steps];
            else a.informativeText=[NSString stringWithFormat:@"%@ Viewer uses network access for USB and Wi-Fi. Microphone access is optional. Wi-Fi pairing stays unchanged.\n\n%@Keep Android unlocked and approve Install when prompted.",installed?@"Update TabBridge Viewer?":@"Install TabBridge Viewer?",mi?@"On Xiaomi, check Settings → Additional settings → Developer options → Install via USB if available. You can also copy the APK and open it in Downloads.\n\n":@""];
            [a addButtonWithTitle:busy?@"Done":!tools?@"Install USB tools…":!found?@"Check again":@"Install"];
            if(found&&!busy&&!installed)[a addButtonWithTitle:@"Copy APK to Downloads"];
            if(!busy)[a addButtonWithTitle:@"Cancel"];
            NSModalResponse choice=[a runModal];self.installBusy=NO;[self refresh];
            if(busy||self.waiting||self.locked||self.inSleep||self.switching||self.host.nearby)return;
            if(found&&!installed&&choice==NSAlertSecondButtonReturn){[self copyViewer:serial model:name];return;}
            if(choice!=NSAlertFirstButtonReturn)return;
            if(!tools){[self setupUSB];return;}
            if(!found){[self installViewer];return;}
            [self installFor:serial model:name xiaomi:mi replace:NO];
        });
    });
}
