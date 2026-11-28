#import "preferences.h"

@interface QBFlippedView : NSView
@end
@implementation QBFlippedView
- (BOOL)isFlipped { return YES; }
@end

@implementation QBPreferences {
    NSWindow* _window;
    NSArray* _fields;
    NSTabView* _tabs;
    NSPopUpButton* _server;
    NSTextField* _address;
    id _addressKeyMonitor;
    NSButton *_test, *_save;
    BOOL _busy, _signedIn, _ru;
}
- (NSWindow*)window { return _window; }
- (void)dealloc {
    if(_addressKeyMonitor) [NSEvent removeMonitor:_addressKeyMonitor];
}
- (void)show {
    if (!_window) {
        _window=[[NSWindow alloc] initWithContentRect:NSMakeRect(0,0,480,450)
            styleMask:NSWindowStyleMaskTitled|NSWindowStyleMaskClosable backing:NSBackingStoreBuffered defer:NO];
        _window.releasedWhenClosed=NO; _window.title=@"QuotaBar"; [_window center];
        __weak QBPreferences* weakSelf=self;
        _addressKeyMonitor=[NSEvent addLocalMonitorForEventsMatchingMask:NSEventMaskKeyDown handler:^NSEvent*(NSEvent* event) {
            QBPreferences* prefs=weakSelf;
            if(!prefs || event.window!=prefs->_window || !prefs->_window.isKeyWindow) return event;
            NSText* editor=prefs->_address.currentEditor;
            if(!editor || prefs->_window.firstResponder!=editor || !prefs->_address.enabled) return event;
            auto modifiers=event.modifierFlags & (NSEventModifierFlagDeviceIndependentFlagsMask & ~NSEventModifierFlagCapsLock);
            if(modifiers!=NSEventModifierFlagCommand && modifiers!=NSEventModifierFlagControl) return event;
            NSString* key=event.charactersIgnoringModifiers.lowercaseString;
            if([key isEqualToString:@"a"]) [editor selectAll:nil];
            else if([key isEqualToString:@"v"]) [editor paste:nil];
            else return event;
            return nil;
        }];
    }
    [NSApp activateIgnoringOtherApps:YES]; [_window makeKeyAndOrderFront:nil];
}
- (void)enableRoute {
    BOOL custom=_server.indexOfSelectedItem>0;
    _server.enabled=!_busy;
    _address.enabled=_test.enabled=custom && !_busy;
    _save.enabled=!_busy;
}
- (void)action:(NSControl*)sender {
    if(sender==_server) { [self enableRoute]; return; }
    if(sender==_address) return;
    if(sender==_test || sender==_save) {
        if(!sender.enabled || !self.command) return;
        BOOL test=sender==_test, custom=_server.indexOfSelectedItem>0;
        if(!test && _signedIn) {
            NSAlert* alert=[NSAlert new];
            alert.messageText=_ru ? @"Сначала выйдите из аккаунта, чтобы сменить сервер." : @"Sign out before changing servers.";
            [alert runModal]; return;
        }
        NSString* mode=_server.selectedItem.representedObject;
        NSString* address=custom ? _address.stringValue : @"";
        if ([address rangeOfCharacterFromSet:[NSCharacterSet characterSetWithCharactersInString:@"@?#|\r\n"]].location!=NSNotFound) {
            NSAlert* alert=[NSAlert new];
            alert.messageText=_ru ? @"Укажите адрес без учётных данных, параметров или фрагмента." : @"Enter an address without credentials, query parameters, or fragments.";
            [alert runModal]; return;
        }
        if(!test && custom) {
            auto alert=[[NSAlert alloc] init]; alert.alertStyle=NSAlertStyleWarning;
            alert.messageText=_ru ? @"Вы доверяете этому серверу?" : @"Do you trust this server?";
            NSString* warning=_ru ? @"Токены входа, выданные через этот сервер, будут отправляться на него." : @"Login tokens issued through this server will be sent to it.";
            if([mode isEqual:@"api-openai"]) warning=_ru ?
                @"Этот сервер получит только токен доступа OpenAI. Токен обновления отправляется только в OpenAI." :
                @"This gateway will receive only your OpenAI access token. Your refresh token is sent only to OpenAI.";
            alert.informativeText=[NSString stringWithFormat:@"%@\n\n%@",warning,address];
            [alert addButtonWithTitle:_ru ? @"Отмена" : @"Cancel"];
            [alert addButtonWithTitle:_ru ? @"Применить" : @"Apply"];
            if([alert runModal]!=NSAlertSecondButtonReturn || !_save.enabled || _signedIn) return;
        }
        self.command([NSString stringWithFormat:@"route-%@=%@|%@",test ? @"test" : @"save",mode,address]);
        return;
    }
    NSString* cmd=[sender isKindOfClass:NSPopUpButton.class] ? ((NSPopUpButton*)sender).selectedItem.representedObject : sender.identifier;
    if(cmd.length && self.command) self.command(cmd);
}
- (void)render:(NSDictionary*)model {
    NSString* theme=model[@"THEME"];
    _window.appearance=[theme isEqual:@"dark"] ? [NSAppearance appearanceNamed:NSAppearanceNameDarkAqua] :
        [theme isEqual:@"light"] ? [NSAppearance appearanceNamed:NSAppearanceNameAqua] : nil;
    NSArray* fields=model[@"fields"];
    _busy=[model[@"busy"] boolValue]; _signedIn=[model[@"signedIn"] boolValue]; _ru=[model[@"russian"] boolValue];
    if(!fields || !_window) return;
    if([_fields isEqual:fields]) { [self enableRoute]; return; }
    NSString* mode=_server.selectedItem.representedObject ?: model[@"routeMode"];
    BOOL hasApiAddress=[mode isEqual:@"api"] || [mode isEqual:@"api-openai"];
    if([mode isEqual:@"proxy"]) mode=@"api";
    NSText* editor=_address.currentEditor;
    NSRange selection=editor ? editor.selectedRange : NSMakeRange(NSNotFound,0);
    NSString* address=editor.string ?: _address.stringValue ?: (hasApiAddress ? model[@"routeAddress"] : nil) ?: @"";
    _fields=fields; _window.title=model[@"title"];
    NSString* selected=_tabs.selectedTabViewItem.identifier;
    _tabs=[[NSTabView alloc] initWithFrame:NSMakeRect(0,0,480,360)];
    CGFloat height=0;
    for(NSDictionary* tab in model[@"tabs"]) {
    auto entry=[[NSTabViewItem alloc] initWithIdentifier:tab[@"id"]]; entry.label=tab[@"label"];
    auto page=[[QBFlippedView alloc] initWithFrame:NSMakeRect(0,0,452,320)];
    entry.view=page; [_tabs addTabViewItem:entry];
    CGFloat y=10; NSInteger row=-1, column=0;
    for(NSDictionary* f in fields) {
        if(![f[@"tab"] isEqual:tab[@"id"]]) continue;
        NSString* k=f[@"kind"], *caption=f[@"label"], *key=f[@"id"];
        if([k isEqual:@"group"]) {
            if(row>=0) y+=29;
            auto heading=[NSTextField labelWithString:caption]; heading.font=[NSFont boldSystemFontOfSize:13];
            heading.frame=NSMakeRect(12,y,428,19); [page addSubview:heading]; y+=22; row=-1; continue;
        }
        NSInteger next=[f[@"row"] integerValue];
        if(row!=next) { if(row>=0) y+=26; row=next; column=0; }
        NSControl* c=nil;
        if([k isEqual:@"choice"]) {
            auto label=[NSTextField labelWithString:caption]; label.frame=NSMakeRect(12,y+2,164,21); [page addSubview:label];
            auto box=[[NSPopUpButton alloc] initWithFrame:NSMakeRect(180,y,260,24) pullsDown:NO];
            if([key isEqual:@"SERVER"]) {
                _server=box; [box addItemsWithTitles:_ru ? @[@"Официальный",@"Свой API: вход через API",@"Свой API: вход через OpenAI"] :
                    @[@"Official",@"Custom API: API login",@"Custom API: OpenAI login"]];
                NSArray* modes=@[@"official",@"api",@"api-openai"];
                for(NSInteger i=0;i<box.numberOfItems;++i) {
                    [box itemAtIndex:i].representedObject=modes[i];
                    if([modes[i] isEqual:mode]) [box selectItemAtIndex:i];
                }
            } else for(NSDictionary* opt in f[@"options"]) {
                [box addItemWithTitle:opt[@"text"]]; box.lastItem.representedObject=opt[@"command"];
                if([opt[@"command"] isEqual:f[@"value"]]) [box selectItem:box.lastItem];
            }
            c=box;
        } else if([key isEqual:@"ROUTE_ADDRESS"]) {
            auto label=[NSTextField labelWithString:caption]; label.frame=NSMakeRect(12,y+2,428,21); [page addSubview:label]; y+=23;
            _address=[[NSTextField alloc] initWithFrame:NSMakeRect(12,y,428,46)];
            [_address.cell setUsesSingleLineMode:NO]; [_address.cell setScrollable:NO]; [_address.cell setWraps:YES];
            _address.lineBreakMode=NSLineBreakByCharWrapping; y+=23;
            _address.stringValue=address; c=_address;
        } else if([k isEqual:@"value"]) {
            auto text=[NSTextField labelWithString:caption]; text.frame=NSMakeRect(12,y,428,23);
            text.lineBreakMode=NSLineBreakByTruncatingTail; text.toolTip=caption; [page addSubview:text]; continue;
        } else if([k isEqual:@"toggle"]) {
            auto b=[NSButton checkboxWithTitle:caption target:self action:@selector(action:)]; b.frame=NSMakeRect(12,y,428,24);
            b.state=[f[@"value"] isEqual:@"1"] ? NSControlStateValueOn : NSControlStateValueOff; c=b;
        } else {
            auto b=[NSButton buttonWithTitle:caption target:self action:@selector(action:)];
            if([key isEqual:@"UNINSTALL"]) b.bezelColor=NSColor.systemRedColor;
            if([key isEqual:@"ROUTE_TEST"]) _test=b;
            if([key isEqual:@"ROUTE_SAVE"]) _save=b;
            b.frame=NSMakeRect(10+column++*216,y,213,25); c=b;
        }
        c.target=self; c.action=@selector(action:); c.identifier=f[@"command"]; c.enabled=[f[@"enabled"] boolValue]; [page addSubview:c];
    }
    height=MAX(height,y+36);
    }
    if(selected) [_tabs selectTabViewItemWithIdentifier:selected];
    [_window setContentSize:NSMakeSize(480,height+48)]; _tabs.frame=_window.contentView.bounds; _window.contentView=_tabs;
    [self enableRoute];
    if(selection.location!=NSNotFound && _address.enabled && [_window makeFirstResponder:_address])
        _address.currentEditor.selectedRange=selection;
}
@end
