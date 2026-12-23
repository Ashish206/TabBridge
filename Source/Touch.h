#pragma once
#import "SecureIO.h"
#import <ApplicationServices/ApplicationServices.h>

// Map normalized coordinates only to the display this session is sharing.
static CGPoint tbPoint(CGRect b,double x,double y){
    return CGPointMake(b.origin.x+fmin(b.size.width-1,fmax(0,x*b.size.width)),
                       b.origin.y+fmin(b.size.height-1,fmax(0,y*b.size.height)));
}
static void tbMouse(CGEventType type,CGPoint p,CGMouseButton button){
    CGEventRef e=CGEventCreateMouseEvent(NULL,type,p,button);
    if(e){
        CGEventSetFlags(e,0);
        CGEventSetIntegerValueField(e,kCGMouseEventClickState,1);
        CGEventPost(kCGHIDEventTap,e);CFRelease(e);
    }
}
static void tbKey(CGKeyCode code,CGEventFlags flags,NSString *text){
    UniChar chars[64];if(text.length>64)return;
    if(text)[text getCharacters:chars range:NSMakeRange(0,text.length)];
    for(int down=1;down>=0;down--){
        CGEventRef e=CGEventCreateKeyboardEvent(NULL,code,down);
        if(!e)continue;
        CGEventSetFlags(e,flags);
        if(text)CGEventKeyboardSetUnicodeString(e,text.length,chars);
        CGEventPost(kCGHIDEventTap,e);CFRelease(e);
    }
}
static BOOL tbTextFocused(void){
    AXUIElementRef system=AXUIElementCreateSystemWide();
    AXUIElementSetMessagingTimeout(system,.12);
    CFTypeRef item=NULL,role=NULL;
    AXUIElementCopyAttributeValue(system,kAXFocusedUIElementAttribute,&item);
    CFRelease(system);
    if(!item)return NO;
    AXUIElementSetMessagingTimeout((AXUIElementRef)item,.12);
    AXUIElementCopyAttributeValue((AXUIElementRef)item,kAXRoleAttribute,&role);
    CFRelease(item);
    NSString *name=CFBridgingRelease(role);
    return [name isEqual:@"AXTextField"]||[name isEqual:@"AXTextArea"]||[name isEqual:@"AXComboBox"]||[name isEqual:@"AXSearchField"];
}
// Control-arrow follows the display under the pointer. A tablet swipe
// does not generate a mouse click, so first route it to the shared display.
static void tbFocusForSwipe(CGDirectDisplayID display){
    CGRect rect=CGDisplayBounds(display);
    if(CGRectIsEmpty(rect))return;
    CGEventRef current=CGEventCreate(NULL);
    BOOL inside=current&&CGRectContainsPoint(rect,CGEventGetLocation(current));
    if(current)CFRelease(current);
    if(inside)return;
    CGPoint pt=tbPoint(rect,.5,.5);
    CGWarpMouseCursorPosition(pt);
    tbMouse(kCGEventMouseMoved,pt,kCGMouseButtonLeft);
    usleep(16000);
}
static void tbShortcut(NSString *k,CGDirectDisplayID display){
    NSDictionary *basic=@{@"back":@51,@"enter":@36,@"esc":@53,@"tab":@48,@"left":@123,@"right":@124,@"down":@125,@"up":@126,@"space":@49};
    NSDictionary *cmd=@{@"copy":@8,@"paste":@9,@"cut":@7,@"all":@0,@"undo":@6,@"newtab":@17,@"close":@13,@"in":@24,@"out":@27,@"reset":@29,@"find":@3,@"search":@49};
    NSDictionary *ctrl=@{@"prev":@123,@"next":@124,@"mission":@126,@"windows":@125};
    if(basic[k])tbKey([basic[k] intValue],0,nil);
    if(cmd[k])tbKey([cmd[k] intValue],kCGEventFlagMaskCommand,nil);
    if(ctrl[k]){
        tbFocusForSwipe(display);
        tbKey([ctrl[k] intValue],kCGEventFlagMaskControl|kCGEventFlagMaskNumericPad|kCGEventFlagMaskSecondaryFn,nil);
    }
}
#import "Glide.h"
static void tbInput(int fd,CGDirectDisplayID display,BOOL (^allowed)(void),void (^didSwipe)(NSString*)){
    TBGlide *glide=[TBGlide new];glide.permitted=allowed;
    BOOL held=NO;CGPoint last=CGPointZero;
    @try{
        while(allowed()){@autoreleasepool{
            NSString *s=tbLine(fd,512);if(!s||!allowed())break;
            if([s isEqual:@"PING"]){if(!sendString(fd,@"OK\n"))break;continue;}
            if([s isEqual:@"X"]){[glide cancel];continue;}
            if(![s hasPrefix:@"S "]&&![s hasPrefix:@"E "])[glide cancel];
            if([s hasPrefix:@"K "]){if(!held){
                    NSString *key=[s substringFromIndex:2];tbShortcut(key,display);
                    if(didSwipe&&([key isEqual:@"next"]||[key isEqual:@"prev"]))didSwipe(key);
                }continue;}
            if([s hasPrefix:@"T "]){
                NSData *d=[[NSData alloc]initWithBase64EncodedString:[s substringFromIndex:2] options:0];
                NSString *text=[[NSString alloc]initWithData:d encoding:NSUTF8StringEncoding];
                if(text.length&&text.length<=64)tbKey(0,0,text);
                continue;
            }
            char op=0;double x=0,y=0;int dx=0,dy=0;
            if(sscanf(s.UTF8String,"%c %lf %lf %d %d",&op,&x,&y,&dx,&dy)<3||!(x>=0&&x<=1&&y>=0&&y<=1))continue;
            CGRect box=CGDisplayBounds(display);if(CGRectIsEmpty(box))break;
            CGPoint p=tbPoint(box,x,y);
            if(op=='D'&&!held){
                last=p;tbMouse(kCGEventMouseMoved,p,0);tbMouse(kCGEventLeftMouseDown,p,0);held=YES;
            }else if(op=='M'&&held){
                last=p;tbMouse(kCGEventLeftMouseDragged,p,0);
            }else if(op=='U'&&held){
                tbMouse(kCGEventLeftMouseUp,p,0);held=NO;
            }else if(!held&&(op=='L'||op=='R'||op=='C')){
                BOOL right=op=='R';
                tbMouse(kCGEventMouseMoved,p,0);
                for(int i=(op=='C'?2:1);i<=(op=='C'?2:1);i++){
                    for(int j=0;j<2;j++){
                        CGEventRef e=CGEventCreateMouseEvent(NULL,right?(j?kCGEventRightMouseUp:kCGEventRightMouseDown):(j?kCGEventLeftMouseUp:kCGEventLeftMouseDown),p,right?kCGMouseButtonRight:kCGMouseButtonLeft);
                        if(e){CGEventSetFlags(e,0);CGEventSetIntegerValueField(e,kCGMouseEventClickState,i);CGEventPost(kCGHIDEventTap,e);CFRelease(e);}
                    }
                }
                if(!right){
                    usleep(55000);
                    if(allowed()&&tbTextFocused()&&!sendString(fd,@"TYPE\n"))break;
                }
            }else if(op=='S'&&!held){
                [glide move:p dx:MAX(-500,MIN(500,dx)) dy:MAX(-500,MIN(500,dy))];
            }else if(op=='E'&&!held){
                [glide finishX:dx y:dy];
            }
        }}
    }@finally{[glide cancel];if(held)tbMouse(kCGEventLeftMouseUp,last,0);}
}
