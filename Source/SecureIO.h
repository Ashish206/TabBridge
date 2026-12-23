#pragma once
#import <Security/Security.h>
#import <Security/SecureTransport.h>
#import <CommonCrypto/CommonDigest.h>
#import <sys/socket.h>
#import <netinet/tcp.h>
#import <arpa/inet.h>
#import <unistd.h>

// A worker owns exactly one blocking peer for the lifetime of the request loop.
// Plain HTTP remains confined to the USB loopback listener.
static _Thread_local SSLContextRef tbChannel;
static _Thread_local double tbDeadline;
static OSStatus tbSocketRead(SSLConnectionRef peer,void *buf,size_t *len){
    size_t n=*len;*len=0;
    while(*len<n){
        if(tbDeadline && NSProcessInfo.processInfo.systemUptime>tbDeadline)return errSSLClosedAbort;
        ssize_t k=recv((int)(intptr_t)peer,(char*)buf+*len,n-*len,0);
        if(k<0&&errno==EINTR)continue;
        if(k<=0)return errSSLClosedAbort;
        *len+=k;
    }
    return noErr;
}
static OSStatus tbSocketWrite(SSLConnectionRef peer,const void *buf,size_t *len){
    size_t n=*len;*len=0;
    while(*len<n){
        ssize_t k=send((int)(intptr_t)peer,(const char*)buf+*len,n-*len,0);
        if(k<0&&errno==EINTR)continue;
        if(k<=0)return errSSLClosedAbort;
        *len+=k;
    }
    return noErr;
}
static ssize_t tbRead(int fd,void *data,size_t n){
    if(!tbChannel)return recv(fd,data,n,0);
    size_t buffered=0,got=0;
    SSLGetBufferedReadSize(tbChannel,&buffered);
    OSStatus status=SSLRead(tbChannel,data,MIN(n,MAX(1,buffered)),&got);
    return got?(ssize_t)got:status?-1:0;
}
static BOOL tbWrite(const void *data,size_t n){
    while(n){
        size_t sent=0;
        if(SSLWrite(tbChannel,data,n,&sent)||!sent)return NO;
        data=(const char*)data+sent;n-=sent;
    }
    return YES;
}
static NSString *tbLine(int fd,int limit){
    NSMutableData *line=[NSMutableData data];
    for(int i=0;i<limit;i++){
        char c;if(tbRead(fd,&c,1)!=1)return nil;
        if(c=='\n')return [[NSString alloc]initWithData:line encoding:NSASCIIStringEncoding];
        if(c<' '||c>126)return nil;
        [line appendBytes:&c length:1];
    }
    return nil;
}
