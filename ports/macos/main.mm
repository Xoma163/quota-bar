#import <AppKit/AppKit.h>
#import "preferences.h"
#ifdef QUOTABAR_SPARKLE
#import <Sparkle/Sparkle.h>
#endif

@interface QuotaBar : NSObject <NSApplicationDelegate>
@end

static BOOL validState(NSDictionary* state, BOOL form) {
    if (![state isKindOfClass:NSDictionary.class]) return NO;
    for (NSString* key in @[@"label", @"tooltip", @"status", @"accountLabel", @"providerHeading", @"usageUrl", @"THEME"])
        if (![state[key] isKindOfClass:NSString.class]) return NO;
    for (NSString* key in @[@"stale", @"russian", @"icon", @"signedIn"])
        if (!state[key] || CFGetTypeID((__bridge CFTypeRef)state[key]) != CFBooleanGetTypeID()) return NO;
    if (![state[@"credits"] isKindOfClass:NSNumber.class] ||
        (state[@"notice"] && ![state[@"notice"] isKindOfClass:NSString.class])) return NO;
    if (!form) return !state[@"fields"] && !state[@"tabs"];
    if (![state[@"title"] isKindOfClass:NSString.class] || ![state[@"fields"] isKindOfClass:NSArray.class] ||
        ![state[@"tabs"] isKindOfClass:NSArray.class]) return NO;
    for (NSDictionary* tab in state[@"tabs"])
        if (![tab isKindOfClass:NSDictionary.class] || ![tab[@"id"] isKindOfClass:NSString.class] ||
            ![tab[@"label"] isKindOfClass:NSString.class]) return NO;
    for (NSDictionary* field in state[@"fields"]) {
        if (![field isKindOfClass:NSDictionary.class]) return NO;
        for (NSString* key in @[@"tab", @"kind", @"label", @"value", @"command"])
            if (![field[key] isKindOfClass:NSString.class]) return NO;
        if (![field[@"row"] isKindOfClass:NSNumber.class] || ![field[@"enabled"] isKindOfClass:NSNumber.class] ||
            ![field[@"options"] isKindOfClass:NSArray.class]) return NO;
        for (NSDictionary* opt in field[@"options"])
            if (![opt isKindOfClass:NSDictionary.class] || ![opt[@"text"] isKindOfClass:NSString.class] ||
                ![opt[@"command"] isKindOfClass:NSString.class]) return NO;
    }
    return YES;
}

@implementation QuotaBar {
    NSStatusItem* _item;
    NSTimer* _timer;
    NSTask* _task;
    NSDictionary* _state;
    BOOL _ru;
    QBPreferences* _preferences;
    NSMutableArray<NSString*>* _queued;
    BOOL _helperFailed;
    NSImage* _icon;
#ifdef QUOTABAR_SPARKLE
    SPUStandardUpdaterController* _updater;
#endif
}
- (void)applicationDidFinishLaunching:(NSNotification*)notification {
    if([NSProcessInfo.processInfo.arguments containsObject:@"--privacy"]) setenv("QUOTABAR_PRIVACY","1",1);
    _ru = [NSLocale.preferredLanguages.firstObject hasPrefix:@"ru"];
    _preferences=[QBPreferences new];
    _queued=[NSMutableArray new];
#ifdef QUOTABAR_SPARKLE
    _updater=[[SPUStandardUpdaterController alloc] initWithStartingUpdater:YES updaterDelegate:nil userDriverDelegate:nil];
#endif
    __weak QuotaBar* weakSelf=self;
    _preferences.command=^(NSString* command) {
        if([command isEqual:@"github"]) [NSWorkspace.sharedWorkspace openURL:[NSURL URLWithString:@"https://github.com/Xoma163/quota-bar"]];
        else [weakSelf run:command];
    };
    _item = [NSStatusBar.systemStatusBar statusItemWithLength:NSVariableStatusItemLength];
    NSImage* icon = [[NSBundle.mainBundle imageForResource:@"quotabar"] copy];
    icon.size = NSMakeSize(16, 16);
    _icon=icon;
    _item.button.image = icon;
    _item.button.imagePosition = NSImageLeft;
    [self redraw];
    [self run:@"status"];
    _timer = [NSTimer scheduledTimerWithTimeInterval:30 repeats:YES block:^(NSTimer* t) { [self run:@"status"]; }];
}
- (void)run:(NSString*)command {
#ifdef QUOTABAR_SPARKLE
    if ([command isEqual:@"updates"]) { [_updater checkForUpdates:nil]; return; }
#endif
    if (_task) { if(![command isEqual:@"status"]) [_queued addObject:command]; return; }
    NSTask* task = [NSTask new];
    task.executableURL = [NSBundle.mainBundle.executableURL.URLByDeletingLastPathComponent URLByAppendingPathComponent:@"codex-quota-bar"];
    BOOL form = _preferences.window.visible;
    task.arguments = form ? @[command,@"--form"] : @[command];
    NSPipe* pipe = [NSPipe pipe];
    task.standardOutput = pipe;
    _task = task;
    if (![task launchAndReturnError:nullptr]) {
        dispatch_async(dispatch_get_main_queue(), ^{ [self finish:nil]; });
        return;
    }
    dispatch_async(dispatch_get_global_queue(QOS_CLASS_UTILITY,0), ^{
        NSData* data = [pipe.fileHandleForReading readDataToEndOfFile];
        [task waitUntilExit];
        id result = task.terminationStatus == 0 && data.length ? [NSJSONSerialization JSONObjectWithData:data options:0 error:nullptr] : nil;
        NSDictionary* state = validState(result, form) ? result : nil;
        dispatch_async(dispatch_get_main_queue(), ^{ [self finish:state]; });
    });
}
- (void)finish:(NSDictionary*)state {
    _helperFailed = !state;
    if (state) _state = state;
    [self redraw];
    if (state[@"notice"]) {
        NSAlert* alert=[NSAlert new]; alert.messageText=state[@"notice"]; [alert runModal];
    }
    _task = nil;
    NSString* next = _queued.firstObject;
    if (next) { [_queued removeObjectAtIndex:0]; [self run:next]; }
}
- (void)add:(NSString*)title command:(NSString*)cmd to:(NSMenu*)menu {
    NSMenuItem* item = [menu addItemWithTitle:title action:cmd ? @selector(action:) : NULL keyEquivalent:@""];
    item.target = self; item.representedObject = cmd;
}
- (void)redraw {
    if (_state[@"russian"]) _ru = [_state[@"russian"] boolValue];
    NSString* error = _helperFailed ? (_ru ? @"QuotaBar: служебная программа недоступна" : @"QuotaBar: helper unavailable") : nil;
    _item.button.toolTip=error ?: _state[@"tooltip"];
    if(_preferences.window.visible) [_preferences render:_state];
    _item.button.image=(_state[@"icon"] && ![_state[@"icon"] boolValue]) ? nil : _icon;
    _item.button.title = _state[@"label"] ?: @"Quota: —";
    _item.button.alphaValue = _helperFailed || !_state || [_state[@"stale"] boolValue] ? 0.55 : 1.0;
    NSMenu* menu = [NSMenu new];
    if(_state[@"accountLabel"]) [self add:_state[@"accountLabel"] command:nil to:menu];
    [self add:error ?: _state[@"status"] ?: @"QuotaBar" command:nil to:menu];
    [menu addItem:NSMenuItem.separatorItem];
    [self add:_ru ? @"Обновить сейчас" : @"Refresh now" command:@"refresh" to:menu];
    [menu addItem:NSMenuItem.separatorItem];
    if ([_state[@"signedIn"] boolValue]) {
        [self add:_state[@"providerHeading"] command:nil to:menu];
        NSNumber* credits=_state[@"credits"];
        if(credits && credits.integerValue>=0) [self add:[(_ru ? @"Доступно сбросов: " : @"Available resets: ") stringByAppendingString:credits.stringValue] command:nil to:menu];
        [self add:_ru ? @"Открыть Usage" : @"Open Usage" command:@"usage" to:menu];
        [menu addItem:NSMenuItem.separatorItem];
    }
    [self add:_ru ? @"Настройки…" : @"Settings…" command:@"settings" to:menu];
    [menu addItem:NSMenuItem.separatorItem];
    [self add:_ru ? @"Выход" : @"Quit" command:@"quit" to:menu];
    _item.menu = menu;
}
- (void)action:(NSMenuItem*)sender {
    NSString* cmd = sender.representedObject;
    if ([cmd isEqual:@"settings"]) { [_preferences show]; [self run:@"peek"]; return; }
    if ([cmd isEqual:@"quit"]) { [_task terminate]; [NSApp terminate:nil]; }
    else if ([cmd isEqual:@"usage"] && _state[@"usageUrl"]) [NSWorkspace.sharedWorkspace openURL:[NSURL URLWithString:_state[@"usageUrl"]]];
    else [self run:cmd];
}
@end

int main() {
    @autoreleasepool {
        NSApplication* app = NSApplication.sharedApplication;
        __attribute__((objc_precise_lifetime)) QuotaBar* delegate = [QuotaBar new];
        app.delegate = delegate;
        [app run];
    }
    return 0;
}
