#import <AppKit/AppKit.h>
#import "preferences.h"
#include "../../src/global_proxy.h"
#ifdef QUOTABAR_SPARKLE
#import <Sparkle/Sparkle.h>
#import "update_feed.h"
#endif

@interface QuotaBar : NSObject <NSApplicationDelegate>
@end
#ifdef QUOTABAR_SPARKLE
@interface QuotaBar () <SPUUpdaterDelegate>
@end
#endif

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
    BOOL _stopping;
    NSURL* _launchedBundle;
    NSImage* _icon;
#ifdef QUOTABAR_SPARKLE
    SPUStandardUpdaterController* _updater;
    QBUpdateFeed* _feed;
#endif
}
- (void)applicationDidFinishLaunching:(NSNotification*)notification {
    if([NSProcessInfo.processInfo.arguments containsObject:@"--privacy"]) setenv("QUOTABAR_PRIVACY","1",1);
    _ru = [NSLocale.preferredLanguages.firstObject hasPrefix:@"ru"];
    _preferences=[QBPreferences new];
    _launchedBundle=NSBundle.mainBundle.bundleURL.fileReferenceURL;
    _queued=[NSMutableArray new];
#ifdef QUOTABAR_SPARKLE
    _updater=[[SPUStandardUpdaterController alloc] initWithStartingUpdater:YES updaterDelegate:self userDriverDelegate:nil];
#endif
    __weak QuotaBar* weakSelf=self;
    _preferences.command=^(NSString* command) {
        if([command isEqual:@"github"]) [weakSelf openLink:@"https://github.com/Xoma163/quota-bar"];
        else if (![command isEqual:@"uninstall-confirmed"]) [weakSelf run:command];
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
#ifdef QUOTABAR_SPARKLE
- (NSString*)feedURLStringForUpdater:(SPUUpdater*)updater {return _feed.address;}
#endif
- (void)run:(NSString*)command {
    if (_stopping) return;
    if ([command isEqual:@"uninstall"]) {
        NSAlert* alert=[NSAlert new];
        alert.alertStyle=NSAlertStyleWarning;
        alert.messageText=_ru ? @"Удалить QuotaBar?" : @"Uninstall QuotaBar?";
        alert.informativeText=_ru ? @"Будут удалены:\n— данные входа QuotaBar из Связки ключей (Keychain);\n— настройки и кэш QuotaBar;\n— текущее приложение QuotaBar.app (в Корзину, если установлено в /Applications или ~/Applications).\n\nЭто действие нельзя отменить"
            : @"This will remove:\n— QuotaBar credentials from Keychain;\n— QuotaBar settings and cache;\n— the running QuotaBar.app (moved to Trash if installed in /Applications or ~/Applications).\n\nThis action cannot be undone.";
        NSButton* no=[alert addButtonWithTitle:_ru ? @"Нет" : @"No"];
        [alert addButtonWithTitle:_ru ? @"Да" : @"Yes"];
        alert.window.defaultButtonCell=(NSButtonCell*)no.cell;
        if ([alert runModal] != NSAlertSecondButtonReturn) return;
        command=@"uninstall-confirmed";
    }
#ifdef QUOTABAR_SPARKLE
    if ([command isEqual:@"updates"]) {
        if(_updater.updater.sessionInProgress){[_updater checkForUpdates:nil];return;}
        try {
            auto proxy=proxysettings::curlUrl(proxysettings::load());
            _feed=[[QBUpdateFeed alloc] initWithProxy:[NSString stringWithUTF8String:proxy.c_str()]];
            if(_feed){[_updater checkForUpdates:nil];return;}
        } catch(...) {}
        NSAlert* alert=[NSAlert new];
        alert.messageText=_ru?@"Не удалось начать обновление. Проверьте настройки прокси.":@"Could not start the update. Check your proxy settings.";
        [alert runModal];return;
    }
#endif
    if (_task) { if(![command isEqual:@"status"]) [_queued addObject:command]; return; }
    NSTask* task = [NSTask new];
    task.executableURL = [NSBundle.mainBundle.executableURL.URLByDeletingLastPathComponent URLByAppendingPathComponent:@"codex-quota-bar"];
    BOOL uninstall=[command isEqual:@"uninstall-confirmed"];
    BOOL form = !uninstall && _preferences.window.visible;
    task.arguments = form ? @[command,@"--form"] : @[command];
    NSPipe* pipe = [NSPipe pipe];
    task.standardOutput = pipe;
    _task = task;
    if (![task launchAndReturnError:nullptr]) {
        dispatch_async(dispatch_get_main_queue(), ^{ [self finish:nil uninstall:uninstall]; });
        return;
    }
    dispatch_async(dispatch_get_global_queue(QOS_CLASS_UTILITY,0), ^{
        NSData* data = [pipe.fileHandleForReading readDataToEndOfFile];
        [task waitUntilExit];
        id result = task.terminationStatus == 0 && data.length ? [NSJSONSerialization JSONObjectWithData:data options:0 error:nullptr] : nil;
        NSDictionary* state = (uninstall ? [result isKindOfClass:NSDictionary.class] : validState(result, form)) ? result : nil;
        dispatch_async(dispatch_get_main_queue(), ^{ [self finish:state uninstall:uninstall]; });
    });
}
- (void)finish:(NSDictionary*)state uninstall:(BOOL)uninstall {
    if (uninstall) {
        id removed=state[@"uninstalled"];
        NSString* message=nil;
        if (removed && CFGetTypeID((__bridge CFTypeRef)removed)==CFBooleanGetTypeID() && [removed boolValue]) {
            _stopping=YES;
            [_timer invalidate];
            [_queued removeAllObjects];
            NSURL* url=NSBundle.mainBundle.bundleURL;
            NSString* path=url.path;
            NSString* userApp=[NSHomeDirectory() stringByAppendingPathComponent:@"Applications/QuotaBar.app"];
            NSDictionary* info=[NSDictionary dictionaryWithContentsOfURL:[url URLByAppendingPathComponent:@"Contents/Info.plist"]];
            NSString* identifier=@"org.codexquotabar.widget";
            if (!([path isEqual:@"/Applications/QuotaBar.app"] || [path isEqual:userApp]) ||
                ![path isEqual:url.URLByResolvingSymlinksInPath.path] || ![path isEqual:_launchedBundle.filePathURL.path] ||
                ![NSBundle.mainBundle.bundleIdentifier isEqual:identifier] || ![info[@"CFBundleIdentifier"] isEqual:identifier]) {
                message=_ru ? @"Данные QuotaBar удалены. Текущая копия не прошла проверку установки и не перемещена в Корзину."
                    : @"QuotaBar data was removed. The running copy did not pass the installation check and was not moved to Trash.";
            } else {
                NSError* error=nil;
                if (![NSFileManager.defaultManager trashItemAtURL:_launchedBundle resultingItemURL:nullptr error:&error])
                    message=[NSString stringWithFormat:_ru ? @"Данные QuotaBar удалены, но приложение не перемещено в Корзину. %@" : @"QuotaBar data was removed, but the app was not moved to Trash. %@", error.localizedDescription ?: @""];
            }
        } else {
            message=_ru ? @"Служебная программа не подтвердила удаление данных. Приложение не перемещено в Корзину."
                : @"The helper did not confirm data removal. The app was not moved to Trash.";
            if ([state[@"notice"] isKindOfClass:NSString.class]) message=[message stringByAppendingFormat:@"\n%@",state[@"notice"]];
        }
        if (message) { NSAlert* alert=[NSAlert new]; alert.messageText=message; [alert runModal]; }
        if (_stopping) { _task=nil; [NSApp terminate:nil]; return; }
        state=nil;
    }
    _helperFailed = !uninstall && !state;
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
- (void)openLink:(NSString*)address {
    NSURL* page = address.length ? [NSURL URLWithString:address] : nil;
    if (page && [NSWorkspace.sharedWorkspace openURL:page]) return;
    NSAlert* alert = [NSAlert new];
    alert.messageText = _ru ? @"Не удалось открыть ссылку в браузере" : @"Couldn’t open the link in your browser";
    if (address.length) {
        alert.informativeText = [NSString stringWithFormat:(_ru ? @"Откройте этот адрес вручную:\n%@" : @"Open this address manually:\n%@"), address];
        [alert addButtonWithTitle:_ru ? @"Копировать ссылку" : @"Copy link"];
    } else {
        alert.informativeText = _ru ? @"Адрес недоступен. Обновите данные и повторите попытку." : @"No address is available. Refresh and try again.";
    }
    [alert addButtonWithTitle:_ru ? @"Закрыть" : @"Close"];
    if ([alert runModal] == NSAlertFirstButtonReturn && address.length) {
        [NSPasteboard.generalPasteboard clearContents];
        [NSPasteboard.generalPasteboard setString:address forType:NSPasteboardTypeString];
    }
}
- (void)action:(NSMenuItem*)sender {
    NSString* cmd = sender.representedObject;
    if ([cmd isEqual:@"settings"]) { [_preferences show]; [self run:@"peek"]; return; }
    if ([cmd isEqual:@"quit"]) { [_task terminate]; [NSApp terminate:nil]; }
    else if ([cmd isEqual:@"usage"]) [self openLink:_state[@"usageUrl"]];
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
