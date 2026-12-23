#pragma once
// Only user-selected Android TV endpoints on the Mac's private LAN are eligible.
static BOOL tbTVLocal(NSString *ip,NSString *local,uint32_t mask){
    struct in_addr peer,me;
    if(!ip.length||!local.length||!mask||inet_pton(AF_INET,ip.UTF8String,&peer)!=1||
       inet_pton(AF_INET,local.UTF8String,&me)!=1||!tbPrivateIP(peer.s_addr)||
       ![ip isEqual:@(inet_ntoa(peer))])return NO;
    uint32_t host=peer.s_addr&~mask;
    return peer.s_addr!=me.s_addr && !((peer.s_addr^me.s_addr)&mask) && host && host!=~mask;
}
static BOOL tbTVSameLAN(NSString *ip){
    uint32_t mask=0;NSString *me=tbAddress(&mask);
    return tbTVLocal(ip,me,mask);
}
static BOOL tbTVPort(NSString *v){
    return v.length&&v.length<=5&&v.intValue>=1024&&v.intValue<=65535&&[v isEqual:@(v.intValue).stringValue];
}
static NSString *tbTVName(NSString *name){
    NSMutableCharacterSet *bad=NSCharacterSet.controlCharacterSet.mutableCopy;
    [bad addCharactersInString:@"\u202a\u202b\u202c\u202d\u202e\u2066\u2067\u2068\u2069"];
    NSString *clean=[[[name componentsSeparatedByCharactersInSet:bad] componentsJoinedByString:@" "] stringByTrimmingCharactersInSet:NSCharacterSet.whitespaceAndNewlineCharacterSet];
    return clean.length&&clean.length<=100?clean:@"Android TV";
}
static NSArray *tbTVServices(void){
    return @[@"_androidtvremote2._tcp.",@"_androidtvremote._tcp.",@"_googlecast._tcp.",@"_adb-tls-connect._tcp.",@"_adb-tls-pairing._tcp.",@"_adb._tcp."];
}
// Merge services from the same TV. Cast and remote ports are never used for ADB.
static NSDictionary *tbTVGroup(NSArray *rows){
    NSMutableDictionary *found=[NSMutableDictionary dictionary];
    for(NSDictionary *row in rows){
        NSString *type=row[@"type"],*ip=row[@"ip"];
        if(![tbTVServices() containsObject:type])continue;
        NSMutableDictionary *d=found[ip];
        if(!d){d=[@{@"ip":ip,@"name":@"Android TV",@"rank":@0} mutableCopy];found[ip]=d;}
        BOOL cast=[type hasPrefix:@"_googlecast."],remote=[type hasPrefix:@"_androidtvremote"];
        int rank=remote?2:cast?3:0;
        if(rank>[d[@"rank"] intValue]){d[@"name"]=tbTVName(row[@"name"]);d[@"rank"]=@(rank);}
        if(!rank&&tbTVPort(row[@"port"])){
            if([type hasPrefix:@"_adb-tls-pairing."])d[@"pair"]=row[@"port"];
            else if([type hasPrefix:@"_adb-tls-connect."])d[@"tls"]=row[@"port"];
            else d[@"legacy"]=row[@"port"];
        }
    }
    return found;
}
@interface TBTVScan : NSObject<NSNetServiceBrowserDelegate,NSNetServiceDelegate>
@property(strong) NSMutableArray *browsers,*pending;
@property(strong) NSMutableDictionary *rows;
@property(copy) void (^update)(NSDictionary *);
@end
@implementation TBTVScan
-(void)begin{
    self.rows=[NSMutableDictionary dictionary];self.browsers=[NSMutableArray array];self.pending=[NSMutableArray array];
    for(NSString *type in tbTVServices()){
        NSNetServiceBrowser *b=[NSNetServiceBrowser new];b.delegate=self;[self.browsers addObject:b];
        [b searchForServicesOfType:type inDomain:@"local."];
    }
}
-(void)stop{
    for(NSNetServiceBrowser *b in self.browsers){b.delegate=nil;[b stop];}
    for(NSNetService *s in self.pending){s.delegate=nil;[s stop];}
    self.update=nil;self.pending=nil;self.browsers=nil;self.rows=nil;
}
-(NSString*)key:(NSNetService*)s{return [NSString stringWithFormat:@"%@/%@",s.type,s.name];}
-(void)netServiceBrowser:(NSNetServiceBrowser*)b didFindService:(NSNetService*)s moreComing:(BOOL)more{
    if(self.pending.count>=128)return;
    [self.pending addObject:s];s.delegate=self;[s resolveWithTimeout:6];
}
-(void)netServiceBrowser:(NSNetServiceBrowser*)b didRemoveService:(NSNetService*)s moreComing:(BOOL)more{
    for(NSNetService *old in self.pending.copy)if([[self key:old] isEqual:[self key:s]]){
        old.delegate=nil;[old stop];[self.pending removeObject:old];
    }
    [self.rows removeObjectForKey:[self key:s]];if(self.update)self.update(tbTVGroup(self.rows.allValues));
}
-(void)netServiceDidResolveAddress:(NSNetService*)s{
    for(NSData *addr in s.addresses){
        if(addr.length<sizeof(struct sockaddr_in))continue;
        const struct sockaddr_in *sin=addr.bytes;if(sin->sin_family!=AF_INET)continue;
        char buf[INET_ADDRSTRLEN];if(!inet_ntop(AF_INET,&sin->sin_addr,buf,sizeof(buf)))continue;
        NSString *ip=@(buf);if(!tbTVSameLAN(ip))continue;
        NSString *name=s.name;
        if([s.type hasPrefix:@"_googlecast"]&&s.TXTRecordData){
            NSData *fn=[NSNetService dictionaryFromTXTRecordData:s.TXTRecordData][@"fn"];
            if([fn isKindOfClass:NSData.class]&&fn.length)name=[[NSString alloc]initWithData:fn encoding:NSUTF8StringEncoding]?:name;
        }
        self.rows[[self key:s]]=@{@"ip":ip,@"name":name,@"type":s.type.lowercaseString,@"port":@(s.port).stringValue};
        if(self.update)self.update(tbTVGroup(self.rows.allValues));break;
    }
}
@end
