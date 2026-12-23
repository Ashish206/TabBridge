#pragma once
#import <Foundation/Foundation.h>
#import <CommonCrypto/CommonDigest.h>
// Only the selected public key is accepted by the listener. The legacy values
// form the active slot, so upgrades keep the previous selection and settings.
static NSArray *tbFields(void){
    return @[@"wifiKey",@"wifiSerial",@"wifiModel",@"wifiW",@"wifiH",@"wifiRate",@"wifiMain"];
}
static NSString *tbDeviceTag(NSData *key){
    if(key.length!=65)return @"";
    unsigned char d[CC_SHA256_DIGEST_LENGTH];
    CC_SHA256(key.bytes,(CC_LONG)key.length,d);
    NSMutableString *s=[NSMutableString string];
    for(int i=0;i<8;i++)[s appendFormat:@"%02x",d[i]];
    return s;
}
static NSArray *tbSaved(NSUserDefaults *p){return [p arrayForKey:@"devices41"]?:@[];}
static NSDictionary *tbFind(NSUserDefaults *p,NSData *key){
    for(NSDictionary *row in tbSaved(p))if([key isEqual:row[@"wifiKey"]])return row;
    return nil;
}
static void tbActivate(NSUserDefaults *p,NSDictionary *row){
    for(NSString *field in tbFields()){
        if(row[field])[p setObject:row[field] forKey:field];else [p removeObjectForKey:field];
    }
}
static void tbRemember(NSUserDefaults *p,BOOL newPair){
    NSData *key=[p dataForKey:@"wifiKey"];
    if(key.length!=65||![p stringForKey:@"wifiSerial"].length)return;
    NSDictionary *old=tbFind(p,key);
    NSMutableDictionary *row=[NSMutableDictionary dictionaryWithDictionary:old?:@{}];
    if(newPair)[p setBool:[old[@"wifiMain"] boolValue] forKey:@"wifiMain"];
    for(NSString *field in tbFields())if([p objectForKey:field])row[field]=[p objectForKey:field];
    if(newPair&&!old)row[@"added"]=NSDate.date;
    NSMutableArray *all=[tbSaved(p) mutableCopy];
    if(old)[all removeObject:old];
    // A freshly verified USB enrollment with the same serial supersedes its old key.
    if(![row[@"wifiSerial"] hasPrefix:@"wifi:"]){
        for(NSDictionary *other in [all copy])if([other[@"wifiSerial"] isEqual:row[@"wifiSerial"]])[all removeObject:other];
    }
    [all insertObject:row atIndex:0];[p setObject:all forKey:@"devices41"];
}
static void tbHistory(NSUserDefaults *p,NSString *model,NSString *action,NSData *key){
    NSMutableArray *log=[[p arrayForKey:@"history41"] mutableCopy]?:[NSMutableArray array];
    [log insertObject:@{@"name":model?:@"Android",@"event":action,@"at":NSDate.date,@"tag":tbDeviceTag(key)} atIndex:0];
    if(log.count>50)[log removeObjectsInRange:NSMakeRange(50,log.count-50)];
    [p setObject:log forKey:@"history41"];
    NSDictionary *old=tbFind(p,key);
    if(old&&[action hasPrefix:@"Connected"]){
        NSMutableDictionary *row=[old mutableCopy];row[@"last"]=NSDate.date;
        NSMutableArray *all=[tbSaved(p) mutableCopy];[all removeObject:old];[all insertObject:row atIndex:0];
        [p setObject:all forKey:@"devices41"];
    }
}
static void tbForgetKey(NSUserDefaults *p,NSData *key){
    NSDictionary *row=tbFind(p,key);if(!row)return;
    NSMutableArray *all=[tbSaved(p) mutableCopy];[all removeObject:row];[p setObject:all forKey:@"devices41"];
    if([key isEqual:[p dataForKey:@"wifiKey"]])tbActivate(p,all.firstObject);
    NSMutableArray *log=[[p arrayForKey:@"history41"] mutableCopy];
    for(NSDictionary *entry in [log copy])if([entry[@"tag"] isEqual:tbDeviceTag(key)])[log removeObject:entry];
    if(log)[p setObject:log forKey:@"history41"];
}
static NSDictionary *tbWiredMatch(NSUserDefaults *p,NSString *serial,NSString *identity){
    if(!serial.length)return nil;
    for(NSDictionary *row in tbSaved(p)){
        NSString *saved=row[@"wifiSerial"];
        if([saved isEqual:serial]||[saved hasPrefix:@"wifi:"]){
            if(identity.length?[tbDeviceTag(row[@"wifiKey"]) isEqual:identity]:[saved isEqual:serial])return row;
        }
    }
    return nil;
}
