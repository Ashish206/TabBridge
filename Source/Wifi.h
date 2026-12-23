#pragma once
#import "SecureIO.h"
#import <ifaddrs.h>
#import <net/if.h>
#import <sys/stat.h>
#import <fcntl.h>

static BOOL tbPrivateIP(uint32_t net){
    uint32_t h=ntohl(net);
    return h>>24==10 || h>>20==0xac1 || h>>16==0xc0a8;
}
static NSString *tbAddress(uint32_t *mask){
    struct ifaddrs *list=NULL;if(getifaddrs(&list))return nil;
    NSString *ip=nil;
    for(struct ifaddrs *p=list;p;p=p->ifa_next){
        if(!p->ifa_addr||p->ifa_addr->sa_family!=AF_INET||!p->ifa_netmask||
           !(p->ifa_flags&IFF_RUNNING)||strncmp(p->ifa_name,"en",2))continue;
        struct in_addr a=((struct sockaddr_in*)p->ifa_addr)->sin_addr;
        if(!tbPrivateIP(a.s_addr))continue;
        char buf[INET_ADDRSTRLEN];if(!inet_ntop(AF_INET,&a,buf,sizeof(buf)))continue;
        ip=@(buf);if(mask)*mask=((struct sockaddr_in*)p->ifa_netmask)->sin_addr.s_addr;
        if(!strcmp(p->ifa_name,"en0"))break;
    }
    freeifaddrs(list);return ip;
}
static NSString *tbHex(NSData *data){
    NSMutableString *s=[NSMutableString string];
    const unsigned char *b=data.bytes;
    for(NSUInteger i=0;i<data.length;i++)[s appendFormat:@"%02x",b[i]];
    return s;
}
static NSString *tbRandom(void){
    unsigned char b[32];arc4random_buf(b,sizeof b);
    return tbHex([NSData dataWithBytes:b length:sizeof b]);
}
static BOOL tbOpenSSL(NSString *dir,NSArray *args){
    NSTask *t=[NSTask new];t.currentDirectoryURL=[NSURL fileURLWithPath:dir];
    t.executableURL=[NSURL fileURLWithPath:@"/usr/bin/openssl"];t.arguments=args;
    t.standardOutput=t.standardError=NSFileHandle.fileHandleWithNullDevice;
    if(![t launchAndReturnError:nil])return NO;
    [t waitUntilExit];return t.terminationStatus==0;
}
static id tbIdentity(NSString *dir,NSString **pin){
    NSFileManager *fm=NSFileManager.defaultManager;
    if(![fm createDirectoryAtPath:dir withIntermediateDirectories:YES attributes:@{NSFilePosixPermissions:@0700} error:nil])return nil;
    struct stat st;
    if(lstat(dir.fileSystemRepresentation,&st)||!S_ISDIR(st.st_mode)||st.st_uid!=getuid()||(st.st_mode&077))return nil;
    NSString *file=[dir stringByAppendingPathComponent:@"identity.plist"];
    if(![fm fileExistsAtPath:file]){
        NSString *tmp=[dir stringByAppendingPathComponent:NSUUID.UUID.UUIDString];
        if(mkdir(tmp.fileSystemRepresentation,0700))return nil;
        @try{
            if(!tbOpenSSL(tmp,@[@"req",@"-newkey",@"rsa:2048",@"-nodes",@"-keyout",@"key.pem",@"-x509",@"-sha256",@"-days",@"1825",@"-subj",@"/CN=TabBridge",@"-outform",@"DER",@"-out",@"cert.der"])||
                !tbOpenSSL(tmp,@[@"rsa",@"-in",@"key.pem",@"-outform",@"DER",@"-out",@"key.der"]))return nil;
            NSData *key=[NSData dataWithContentsOfFile:[tmp stringByAppendingPathComponent:@"key.der"]];
            NSData *cert=[NSData dataWithContentsOfFile:[tmp stringByAppendingPathComponent:@"cert.der"]];
            if(!key||!cert||![@{@"cert":cert,@"key":key} writeToFile:file atomically:YES])return nil;
            chmod(file.fileSystemRepresentation,0600);
        }@finally{[fm removeItemAtPath:tmp error:nil];}
    }
    NSDictionary *stored=[NSDictionary dictionaryWithContentsOfFile:file];
    NSData *der=stored[@"cert"],*k=stored[@"key"];if(!der||!k)return nil;
    id cert=CFBridgingRelease(SecCertificateCreateWithData(NULL,(__bridge CFDataRef)der));
    NSDictionary *opts=@{(__bridge id)kSecAttrKeyType:(__bridge id)kSecAttrKeyTypeRSA,(__bridge id)kSecAttrKeyClass:(__bridge id)kSecAttrKeyClassPrivate};
    id key=CFBridgingRelease(SecKeyCreateWithData((__bridge CFDataRef)k,(__bridge CFDictionaryRef)opts,NULL));
    if(!cert||!key)return nil;
    unsigned char hash[32];CC_SHA256(der.bytes,(CC_LONG)der.length,hash);
    *pin=tbHex([NSData dataWithBytes:hash length:32]);
    return CFBridgingRelease(SecIdentityCreate(NULL,(__bridge SecCertificateRef)cert,(__bridge SecKeyRef)key));
}
static BOOL tbVerify(NSData *point,NSString *message,NSData *sig){
    if(point.length!=65||((const unsigned char*)point.bytes)[0]!=4||!sig.length||sig.length>80)return NO;
    NSDictionary *opts=@{(__bridge id)kSecAttrKeyType:(__bridge id)kSecAttrKeyTypeECSECPrimeRandom,(__bridge id)kSecAttrKeyClass:(__bridge id)kSecAttrKeyClassPublic};
    id key=CFBridgingRelease(SecKeyCreateWithData((__bridge CFDataRef)point,(__bridge CFDictionaryRef)opts,NULL));
    return key&&SecKeyVerifySignature((__bridge SecKeyRef)key,kSecKeyAlgorithmECDSASignatureMessageX962SHA256,
        (__bridge CFDataRef)[message dataUsingEncoding:NSASCIIStringEncoding],(__bridge CFDataRef)sig,NULL);
}
#import "Nearby.h"
@interface TBHost:NSObject
@property(copy) NSString *ip,*pin;
@property(strong) id identity;
@property(strong) dispatch_source_t listener;
@property(strong) NSNetService *bonjour;
@property(strong) dispatch_semaphore_t slots;
@property(atomic,copy) NSData *trusted;
@property(atomic,strong) TBNearby *nearby;
@property(copy) BOOL (^acceptNearby)(TBNearby *);
@property(atomic,copy) NSString *ticket;
@property(atomic) double expires;
@property(atomic) BOOL stopped;
@property(copy) void (^command)(NSString *,int,NSData *);
@end
@implementation TBHost
-(BOOL)listen:(NSString*)folder{
    uint32_t mask=0;self.ip=tbAddress(&mask);if(!self.ip||!mask)return NO;
    NSString *pin=nil;self.identity=tbIdentity(folder,&pin);if(!self.identity)return NO;
    self.pin=pin;self.slots=dispatch_semaphore_create(14);
    struct sockaddr_in addr={.sin_len=sizeof(addr),.sin_family=AF_INET,.sin_port=htons(48524)};
    if(inet_pton(AF_INET,self.ip.UTF8String,&addr.sin_addr)!=1)return NO;
    int fd=socket(AF_INET,SOCK_STREAM,0);if(fd<0)return NO;
    int one=1;setsockopt(fd,SOL_SOCKET,SO_REUSEADDR,&one,sizeof one);
    fcntl(fd,F_SETFD,FD_CLOEXEC);fcntl(fd,F_SETFL,O_NONBLOCK);
    if(bind(fd,(void*)&addr,sizeof addr)||listen(fd,12)){close(fd);return NO;}
    self.listener=dispatch_source_create(DISPATCH_SOURCE_TYPE_READ,fd,0,dispatch_queue_create("TabBridge.wifi",DISPATCH_QUEUE_SERIAL));
    __weak TBHost *weak=self;
    dispatch_source_set_event_handler(self.listener,^{
        TBHost *host=weak;struct sockaddr_in peer={0};socklen_t n=sizeof peer;
        int c=accept(fd,(void*)&peer,&n);if(c<0)return;
        if(!host||host.stopped||!tbPrivateIP(peer.sin_addr.s_addr)||((peer.sin_addr.s_addr^addr.sin_addr.s_addr)&mask)||dispatch_semaphore_wait(host.slots,DISPATCH_TIME_NOW)){close(c);return;}
        fcntl(c,F_SETFD,FD_CLOEXEC);fcntl(c,F_SETFL,0);
        dispatch_async(dispatch_get_global_queue(QOS_CLASS_USER_INITIATED,0),^{
            @autoreleasepool{[host serve:c];close(c);dispatch_semaphore_signal(host.slots);}
        });
    });
    dispatch_source_set_cancel_handler(self.listener,^{close(fd);});dispatch_resume(self.listener);
    self.bonjour=[[NSNetService alloc]initWithDomain:@"local." type:@"_tabbridge._tcp." name:[@"TB-" stringByAppendingString:[pin substringToIndex:12]] port:48524];
    [self.bonjour publish];return YES;
}
-(void)serve:(int)c{
    struct timeval timeout={4,0};int one=1;
    setsockopt(c,SOL_SOCKET,SO_NOSIGPIPE,&one,sizeof one);
    setsockopt(c,IPPROTO_TCP,TCP_NODELAY,&one,sizeof one);
    setsockopt(c,SOL_SOCKET,SO_RCVTIMEO,&timeout,sizeof timeout);
    setsockopt(c,SOL_SOCKET,SO_SNDTIMEO,&timeout,sizeof timeout);
    tbChannel=SSLCreateContext(NULL,kSSLServerSide,kSSLStreamType);if(!tbChannel)return;
    tbDeadline=NSProcessInfo.processInfo.systemUptime+8;
    @try{
        SSLCipherSuite suites[]={TLS_ECDHE_RSA_WITH_AES_128_GCM_SHA256,TLS_ECDHE_RSA_WITH_AES_256_GCM_SHA384};
        if(SSLSetIOFuncs(tbChannel,tbSocketRead,tbSocketWrite)||SSLSetConnection(tbChannel,(SSLConnectionRef)(intptr_t)c)||
            SSLSetProtocolVersionMin(tbChannel,kTLSProtocol12)||SSLSetEnabledCiphers(tbChannel,suites,2)||
            SSLSetCertificate(tbChannel,(__bridge CFArrayRef)@[self.identity])||SSLHandshake(tbChannel))return;
        NSString *challenge=[NSString stringWithFormat:@"TB33 %@\n",tbRandom()];
        if(!tbWrite(challenge.UTF8String,challenge.length))return;
        NSString *op=tbLine(c,256),*proof=tbLine(c,128);
        if(!op||!proof||self.stopped)return;
        NSArray *a=[op componentsSeparatedByString:@" "];
        BOOL pair=a.count==3&&[a[0] isEqual:@"PAIR"];
        BOOL direct=a.count==7&&[a[0] isEqual:@"DIRECT40"];
        TBNearby *invite=self.nearby;
        if(direct&&(![invite openAt:NSProcessInfo.processInfo.systemUptime]||self.trusted||self.ticket))return;
        NSData *device=(pair||direct)?[[NSData alloc]initWithBase64EncodedString:a[2] options:0]:self.trusted;
        NSData *sig=[[NSData alloc]initWithBase64EncodedString:proof options:0];
        if(!tbVerify(device,[challenge stringByAppendingString:op],sig))return;
        if(direct){
            if(![invite claim:op challenge:challenge pin:self.pin key:device now:NSProcessInfo.processInfo.systemUptime])return;
            tbDeadline=0;
            @try{
                if(!tbWrite("COMPARE\n",8))return;
                struct timeval wait={95,0};setsockopt(c,SOL_SOCKET,SO_RCVTIMEO,&wait,sizeof wait);
                if(![tbLine(c,16) isEqual:@"MATCH"])return;
                invite.matched=YES;
                while(!self.stopped&&invite==self.nearby&&[invite openAt:NSProcessInfo.processInfo.systemUptime]&&!invite.approved)
                    usleep(100000);
                if(self.stopped||invite!=self.nearby||![invite ready:NSProcessInfo.processInfo.systemUptime])return;
                wait.tv_sec=4;setsockopt(c,SOL_SOCKET,SO_RCVTIMEO,&wait,sizeof wait);
                if(!tbWrite("APPROVED\n",9)||![tbLine(c,16) isEqual:@"READY"])return;
                if(self.acceptNearby&&self.acceptNearby(invite))tbWrite("PAIRED\n",7);
            }@finally{invite.closed=YES;}
            return;
        }
        @synchronized(self){
            if(self.stopped)return;
            if(pair){
                if(self.trusted||!self.ticket||![self.ticket isEqual:a[1]]||NSProcessInfo.processInfo.systemUptime>self.expires)return;
                self.ticket=nil;self.trusted=device;
            }else if(![self.trusted isEqual:device])return;
        }
        tbDeadline=0;
        if(self.command)self.command(pair?@"PAIRED":op,c,device);
    }@finally{
        SSLClose(tbChannel);CFRelease(tbChannel);tbChannel=NULL;tbDeadline=0;
    }
}
-(void)stop{
    @synchronized(self){self.stopped=YES;self.ticket=nil;self.nearby.closed=YES;self.nearby=nil;}
    [self.bonjour stop];if(self.listener){dispatch_source_cancel(self.listener);self.listener=nil;}
}
@end
