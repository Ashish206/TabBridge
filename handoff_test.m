// No live network or display. Exercise the sender using a paired local socket.
#import "Source/Display.h"
// Isolate the clipboard tests from the user's real clipboard.
@interface TestTextBoard:NSObject
@property(copy)NSString *text;
@end
@implementation TestTextBoard
+(instancetype)generalPasteboard{static TestTextBoard *b;return b?: (b=[TestTextBoard new]);}
-(NSString*)stringForType:(NSString*)kind{return self.text;}
-(BOOL)setString:(NSString*)s forType:(NSString*)kind{self.text=s;return YES;}
-(void)clearContents{self.text=nil;}
@end
#define NSPasteboard TestTextBoard
#import "Source/Relay.h"
#undef NSPasteboard
#include <assert.h>
int main(){@autoreleasepool{
    alarm(7);
    // A USB session can guide Wi-Fi setup and pair while its picture stays live.
    Relay *wired=[Relay new];wired.connected=YES;wired.drawn=YES;
    int pair[2];assert(!socketpair(AF_UNIX,SOCK_STREAM,0,pair));
    int serverUSB=pair[0],tab=pair[1];
    dispatch_async(dispatch_get_global_queue(0,0),^{[wired handle:serverUSB];close(serverUSB);});
    assert(sendString(tab,[NSString stringWithFormat:@"GET /controls/%@ HTTP/1.1\r\n\r\n",wired.key]));
    char header[1024]={0};
    for(int n=0;n<1023&&!strstr(header,"\r\n\r\n");n++)assert(read(tab,header+n,1)==1);
    assert(strstr(header,"X-Route: 39")&&strstr(header,"X-Tools: 11"));
    assert(sendString(tab,@"V110 READY38\n")&&tbLine(tab,96)&&[wired.viewerBuild isEqual:@"1.1.0"]);
    assert([[wired tool:@"READ"] isEqual:@"DISABLED"]);
    assert([[wired tool:@"STATS"] hasPrefix:@"INFO "]);
    wired.allowText=YES;
    NSString *encoded=[[@"hello • टेस्ट" dataUsingEncoding:NSUTF8StringEncoding] base64EncodedStringWithOptions:0];
    assert([[wired tool:[@"WRITE " stringByAppendingString:encoded]] isEqual:@"OK"]);
    assert([[wired tool:@"READ"] isEqual:[@"TEXT " stringByAppendingString:encoded]]);
    assert(![[wired tool:@"WRITE %%"] isEqual:@"OK"]);
    NSString *large=[@"WRITE " stringByAppendingString:[[NSMutableData dataWithLength:16385] base64EncodedStringWithOptions:0]];
    assert(![[wired tool:large] isEqual:@"OK"]);wired.allowText=NO;
    NSString *manifest=[[@"0" stringByPaddingToLength:64 withString:@"0" startingAtIndex:0] stringByAppendingString:@"  TabBridge-1.0.0-Mac.dmg\n"];
    assert([tbPublishedVersion([manifest dataUsingEncoding:NSUTF8StringEncoding]) isEqual:@"1.0.0"]);
    TBPressure pressure={0};
    assert(tbAdjust(&pressure,YES,16,95,10)==0&&tbAdjust(&pressure,YES,16,95,10)==1);
    for(int i=0;i<5;i++)tbAdjust(&pressure,YES,2,27,12);
    assert(!pressure.tier&&tbNewRelease(@"v1.10.0",@"1.1.0")&&!tbNewRelease(@"v1.1.0-beta",@"1.1.0"));
    NSData *key=[NSMutableData dataWithLength:65];
    assert(tbCanResume(wired.key,wired.key,key,key,40,20)&&!tbCanResume(wired.key,wired.key,key,key,40,42));
    assert(!tbCanResume(wired.key,@"other",key,key,40,20));
    puts("Private clipboard, stats, recovery, congestion and stable update checks passed.");
    wired.joinUntil=NSProcessInfo.processInfo.systemUptime+4;
    assert(sendString(tab,@"NOWIFI39 -\n")&&[tbLine(tab,96) isEqual:@"JOIN39"]);
    assert(wired.wifiAbsent&&wired.networkChanged&&wired.joinUntil==0);
    TBPairOffer *offer=[TBPairOffer new];
    offer.deadline=NSProcessInfo.processInfo.systemUptime+90;
    offer.ticket=[@"a" stringByPaddingToLength:64 withString:@"a" startingAtIndex:0];
    offer.command=[NSString stringWithFormat:@"PAIR39 10.1.2.3 %@ %@",offer.ticket,offer.ticket];
    wired.enrollment=offer;
    assert(![offer reply:[@"PAIRED39 " stringByAppendingString:offer.ticket] now:1]);
    assert(sendString(tab,@"READY39 -\n")&&[tbLine(tab,200) isEqual:offer.command]);
    assert(!wired.wifiAbsent&&offer.sent&&wired.connected&&!wired.wireless);
    assert(![offer take:1]&&![offer reply:@"PAIRED39 wrong" now:1]);
    NSString *receipt=[@"PAIRED39 " stringByAppendingString:offer.ticket];
    assert(![offer reply:receipt now:offer.deadline+1]);
    assert(sendString(tab,[receipt stringByAppendingString:@"\n"])&&tbLine(tab,96)&&offer.confirmed);
    assert(![offer reply:receipt now:1]&&!wired.candidate&&!wired.wireless);
    TBPairOffer *cancel=[TBPairOffer new];cancel.sent=YES;cancel.ticket=offer.ticket;cancel.deadline=90;
    assert([cancel reply:[@"CANCEL39 " stringByAppendingString:cancel.ticket] now:2]&&cancel.rejected);
    assert(![cancel reply:receipt now:3]);
    close(tab);
    puts("Wi-Fi setup passed: offline prompt, USB pairing, wrong, duplicate, late and cancelled enrollment.");
    for(int wifi=0;wifi<=1;wifi++){
        TBHandoff *h=[[TBHandoff alloc]initWifi:wifi address:wifi?@"10.0.0.4":@"54620" now:5];
        assert(![h probe:h.ticket wifi:wifi now:6]);
        assert(![h offerFromWifi:wifi now:6]);
        assert([h offerFromWifi:!wifi now:6]);
        assert(![h offerFromWifi:!wifi now:7]);
        assert(![h probe:h.ticket wifi:!wifi now:7]);
        assert(![h probe:@"expired" wifi:wifi now:7]);
        assert([[h probe:h.ticket wifi:wifi now:7] isEqual:h.proof]);
        assert(![h probe:h.ticket wifi:wifi now:8]);
        assert(h.expires==26);
        TBHandoff *late=[[TBHandoff alloc]initWifi:wifi address:@"test" now:5];
        assert(![late offerFromWifi:!wifi now:18]);
        TBHandoff *failed=[[TBHandoff alloc]initWifi:wifi address:@"test" now:5];
        failed.rejected=YES;assert(![failed offerFromWifi:!wifi now:6]);
    }
    Relay *r=[Relay new];r.wireless=YES;r.drawn=YES;r.connected=YES;
    r.videoWifi=YES;r.visibleGeneration=1;r.generation=1;
    assert([r pictureOnWifi:YES]&&![r pictureOnWifi:NO]);
    double now=NSProcessInfo.processInfo.systemUptime;
    TBHandoff *h=[[TBHandoff alloc]initWifi:NO address:@"54321" now:now];
    r.candidate=h;assert([h offerFromWifi:YES now:now]);
    int fd[2];assert(socketpair(AF_UNIX,SOCK_STREAM,0,fd)==0);
    int client=fd[0],server=fd[1];
    dispatch_async(dispatch_get_global_queue(0,0),^{[r handle:server];close(server);});
    assert(sendString(client,[NSString stringWithFormat:@"GET /reach/%@ HTTP/1.1\r\n\r\n",h.ticket]));
    char buf[1024]={0};ssize_t got=0,n;
    while((n=read(client,buf+got,sizeof(buf)-got-1))>0)got+=n;
    close(client);assert(strstr(buf,h.proof.UTF8String)&&!strstr(buf,r.key.UTF8String));
    assert(h.probed&&![r pictureOnWifi:NO]);
    r.generation=2;r.videoWifi=NO;assert(![r pictureOnWifi:NO]);
    assert(socketpair(AF_UNIX,SOCK_STREAM,0,fd)==0);
    for(int gen=1;gen<=2;gen++){
        assert(sendString(fd[0],[NSString stringWithFormat:@"GET /drawn/%@/2800/1752/2800/1752/1/1/2/1/0/%d/1/0/0/1/1/1/1 HTTP/1.1\r\n\r\n",r.key,gen]));
        [r request:fd[1]];
        assert([r pictureOnWifi:NO]==(gen==2));
    }
    close(fd[0]);close(fd[1]);r.connected=NO;assert(![r pictureOnWifi:NO]);
    puts("Handoff checks passed: both directions, stale results, failed probes, deadline, new picture and disconnect.");
}}
