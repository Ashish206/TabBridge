#import <Cocoa/Cocoa.h>
#import "Source/Wifi.h"
#include <assert.h>
#import "Source/TVDiscovery.h"
int main(){@autoreleasepool{
    uint32_t maskTV=inet_addr("255.255.255.0");
    NSString *ip=@"10.0.1.8", *me=@"10.0.1.10";
    assert(tbTVLocal(ip,me,maskTV));
    for(NSString *bad in @[me,@"10.0.2.8",@"10.0.1.0",@"10.0.1.255",@"localhost",@"8.8.8.8",@"10.0.1.8:5555",@"-d"])assert(!tbTVLocal(bad,me,maskTV));
    assert(tbTVPort(@"5555")&&!tbTVPort(@"65536")&&!tbTVPort(@"-1")&&!tbTVPort(@"5555x"));
    NSDictionary *devices=tbTVGroup(@[
       @{@"type":@"_googlecast._tcp.",@"name":@"Home TV",@"ip":ip,@"port":@"8009"},
       @{@"type":@"_androidtvremote2._tcp.",@"name":@"TV",@"ip":ip,@"port":@"6466"},
       @{@"type":@"_adb-tls-connect._tcp.",@"name":@"adb",@"ip":ip,@"port":@"38100"},
       @{@"type":@"_adb-tls-pairing._tcp.",@"name":@"adb",@"ip":ip,@"port":@"39100"}]);
    assert(devices.count==1&&[devices[ip][@"name"] isEqual:@"Home TV"]&&[devices[ip][@"tls"] isEqual:@"38100"]&&[devices[ip][@"pair"] isEqual:@"39100"]&&!devices[ip][@"legacy"]);
    puts("TV discovery, deduplication, local address checks and debugging port selection passed");
    NSString *dir=[NSTemporaryDirectory() stringByAppendingPathComponent:NSUUID.UUID.UUIDString];
    NSString *a=nil,*b=nil;
    assert(tbIdentity(dir,&a)&&tbIdentity(dir,&b)&&a.length==64&&[a isEqual:b]);
    [NSFileManager.defaultManager removeItemAtPath:dir error:nil];
    assert(tbPrivateIP(inet_addr("10.1.2.3"))&&tbPrivateIP(inet_addr("172.16.0.1"))&&tbPrivateIP(inet_addr("192.168.0.1")));
    assert(!tbPrivateIP(inet_addr("127.0.0.1"))&&!tbPrivateIP(inet_addr("172.32.0.1"))&&!tbPrivateIP(inet_addr("8.8.8.8")));
    assert(!mkdir(dir.fileSystemRepresentation,0700));
    assert(tbOpenSSL(dir,@[@"ecparam",@"-name",@"prime256v1",@"-genkey",@"-noout",@"-out",@"test.key"]));
    assert(tbOpenSSL(dir,@[@"ec",@"-in",@"test.key",@"-pubout",@"-outform",@"DER",@"-out",@"point.der"]));
    NSData *der=[NSData dataWithContentsOfFile:[dir stringByAppendingPathComponent:@"point.der"]];
    NSData *point=[der subdataWithRange:NSMakeRange(der.length-65,65)];
    NSString *msg=[tbRandom() stringByAppendingString:@"\nSTART"];
    assert([msg writeToFile:[dir stringByAppendingPathComponent:@"msg"] atomically:YES encoding:NSASCIIStringEncoding error:nil]);
    assert(tbOpenSSL(dir,@[@"dgst",@"-sha256",@"-sign",@"test.key",@"-out",@"msg.sig",@"msg"]));
    NSData *sig=[NSData dataWithContentsOfFile:[dir stringByAppendingPathComponent:@"msg.sig"]];
    [NSFileManager.defaultManager removeItemAtPath:dir error:nil];
    assert(tbVerify(point,msg,sig)&&!tbVerify(point,tbRandom(),sig)&&!tbVerify(nil,msg,sig)&&!tbVerify(point,[msg stringByAppendingString:@"x"],sig));
    NSString *pin=@"aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa",*challenge=@"TB33 bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb\n",*direct=@"DIRECT40 aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa BAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA= 3840 2160 60 Android_TV";
    unsigned char sample[65]={4};
    NSData *pub=[NSData dataWithBytes:sample length:65];
    TBNearby *inv=[TBNearby new];inv.expires=100;
    assert(![inv ready:1]&&![inv claim:direct challenge:challenge pin:pin key:pub now:101]);
    assert(![inv claim:direct challenge:challenge pin:@"wrong" key:pub now:1]);
    assert(![inv claim:direct challenge:challenge pin:pin key:point now:1]);
    assert(![inv claim:[direct stringByReplacingOccurrencesOfString:@"3840" withString:@"90000"] challenge:challenge pin:pin key:pub now:1]);
    assert([inv claim:direct challenge:challenge pin:pin key:pub now:2]);
    assert([inv.code isEqual:@"8713  B7C9  68CB"]&&![inv ready:3]);
    assert(![inv claim:direct challenge:challenge pin:pin key:pub now:3]);
    inv.approved=YES;assert(![inv ready:4]);inv.matched=YES;
    assert([inv ready:5]&&![inv ready:93]);
    inv.closed=YES;assert(![inv ready:6]);
    puts("Direct Wi-Fi pairing passed: TV dimensions, matching codes, explicit dual approval, stale, cancelled and duplicate requests.");
    puts("Wi-Fi identity, peer ranges, signature, tampering and replay checks passed.");
}}
