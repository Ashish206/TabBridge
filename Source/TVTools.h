#pragma once
// The TV sheet owns one loopback-only Platform-Tools instance. It does not
// claim USB devices, restart other tools, or auto-connect to wireless peers.
@interface TBTVTools : NSObject
@property(strong) NSTask *server;
@property(copy) NSArray *prefix;
@end
@implementation TBTVTools
-(void)stop{
    @synchronized(self){if(self.server.running)[self.server terminate];self.server=nil;}
}
-(BOOL)start{
    @synchronized(self){
        if(self.server.running)return YES;
        if(!adbPath())return NO;
        int fd=socket(AF_INET,SOCK_STREAM,0);if(fd<0)return NO;
        struct sockaddr_in a={.sin_len=sizeof(a),.sin_family=AF_INET,.sin_addr.s_addr=htonl(INADDR_LOOPBACK)};
        socklen_t size=sizeof(a);
        if(bind(fd,(void*)&a,size)||getsockname(fd,(void*)&a,&size)){close(fd);return NO;}
        NSString *port=@(ntohs(a.sin_port)).stringValue;close(fd);
        self.prefix=@[@"-H",@"127.0.0.1",@"-P",port];
        NSTask *t=[NSTask new];t.executableURL=[NSURL fileURLWithPath:adbPath()];
        t.arguments=@[@"-L",[@"tcp:" stringByAppendingString:port],@"--one-device",@"TabBridge-TV-Wireless-Only",@"server",@"nodaemon"];
        NSMutableDictionary *env=NSProcessInfo.processInfo.environment.mutableCopy;
        env[@"ADB_MDNS_AUTO_CONNECT"]=@"0";t.environment=env;
        t.standardOutput=t.standardError=NSFileHandle.fileHandleWithNullDevice;
        if(![t launchAndReturnError:nil])return NO;
        self.server=t;
        for(int i=0;i<100&&t.running;i++){
            usleep(25000);int client=socket(AF_INET,SOCK_STREAM,0);if(client<0)break;
            BOOL up=!connect(client,(void*)&a,sizeof(a));close(client);
            if(up&&t.running)return YES;
        }
        [self stop];return NO;
    }
}
-(NSString*)run:(NSArray*)args ok:(BOOL*)ok{
    *ok=NO;if(!self.server.running)return @"Android tools stopped. Close this sheet and try again.";
    return runTool(adbPath(),[self.prefix arrayByAddingObjectsFromArray:args],ok);
}
-(NSString*)tv:(NSString*)addr command:(NSArray*)args ok:(BOOL*)ok{
    return [self run:[@[@"-s",addr] arrayByAddingObjectsFromArray:args] ok:ok];
}
-(BOOL)current:(NSString*)addr{
    BOOL ok=NO;
    NSString *path=[self tv:addr command:@[@"shell",@"pm",@"path",@"local.tabbridge.viewer"] ok:&ok];
    if(!ok||![path containsString:@"package:"]||![path containsString:@"local.tabbridge.viewer"])return NO;
    NSString *version=[self tv:addr command:@[@"shell",@"dumpsys",@"package",@"local.tabbridge.viewer"] ok:&ok];
    return ok&&tbViewerVersion(version);
}
-(void)dealloc{[self stop];}
@end
