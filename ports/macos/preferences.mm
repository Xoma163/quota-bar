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
    NSButton *_test, *_save;
    BOOL _busy, _signedIn, _ru;
}
- (NSWindow*)window { return _window; }
- (void)show {
    if (!_window) {
        _window=[[NSWindow alloc] initWithContentRect:NSMakeRect(0,0,396,450)
            styleMask:NSWindowStyleMaskTitled|NSWindowStyleMaskClosable backing:NSBackingStoreBuffered defer:NO];
        _window.releasedWhenClosed=NO; _window.title=@"QuotaBar"; [_window center];
    }
    [NSApp activateIgnoringOtherApps:YES]; [_window makeKeyAndOrderFront:nil];
}
- (void)enableRoute {
    BOOL custom=_server.indexOfSelectedItem==1;
    _server.enabled=!_busy;
    _address.enabled=_test.enabled=custom && !_busy;
    _save.enabled=!_busy;
}
- (void)action:(NSControl*)sender {
    if(sender==_server) { [self enableRoute]; return; }
    if(sender==_address) return;
    if(sender==_test || sender==_save) {
        if(!sender.enabled || !self.command) return;
        BOOL test=sender==_test, custom=_server.indexOfSelectedItem==1;
        if(!test && _signedIn) {
            NSAlert* alert=[NSAlert new];
            alert.messageText=_ru ? @"Сначала выйдите из аккаунта, чтобы сменить сервер." : @"Sign out before changing servers.";
            [alert runModal]; return;
        }
        NSString* mode=custom ? @"api" : @"official";
        NSString* address=custom ? _address.stringValue : @"";
        if ([address rangeOfCharacterFromSet:[NSCharacterSet characterSetWithCharactersInString:@"@?#|\r\n"]].location!=NSNotFound) {
            NSAlert* alert=[NSAlert new];
            alert.messageText=_ru ? @"Укажите адрес без учётных данных, параметров или фрагмента." : @"Enter an address without credentials, query parameters, or fragments.";
            [alert runModal]; return;
        }
        if(!test && [mode isEqual:@"api"]) {
            auto alert=[[NSAlert alloc] init]; alert.alertStyle=NSAlertStyleWarning;
            alert.messageText=_ru ? @"Вы доверяете этому серверу?" : @"Do you trust this server?";
            NSString* warning=_ru ? @"Токены входа, выданные через этот сервер, будут отправляться на него." : @"Login tokens issued through this server will be sent to it.";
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
    NSString* mode=model[@"routeMode"];
    BOOL custom=_server ? _server.indexOfSelectedItem==1 : ([mode isEqual:@"api"] || [mode isEqual:@"proxy"]);
    NSText* editor=_address.currentEditor;
    NSRange selection=editor ? editor.selectedRange : NSMakeRange(NSNotFound,0);
    NSString* address=editor.string ?: _address.stringValue ?: ([mode isEqual:@"api"] ? model[@"routeAddress"] : nil) ?: @"";
    _fields=fields; _window.title=model[@"title"];
    NSString* selected=_tabs.selectedTabViewItem.identifier;
    _tabs=[[NSTabView alloc] initWithFrame:NSMakeRect(0,0,424,360)];
    CGFloat height=0;
    for(NSDictionary* tab in model[@"tabs"]) {
    auto entry=[[NSTabViewItem alloc] initWithIdentifier:tab[@"id"]]; entry.label=tab[@"label"];
    auto page=[[QBFlippedView alloc] initWithFrame:NSMakeRect(0,0,396,320)];
    entry.view=page; [_tabs addTabViewItem:entry];
    CGFloat y=10; NSInteger row=-1, column=0;
    for(NSDictionary* f in fields) {
        if(![f[@"tab"] isEqual:tab[@"id"]]) continue;
        NSString* k=f[@"kind"], *caption=f[@"label"], *key=f[@"id"];
        if([k isEqual:@"group"]) {
            if(row>=0) y+=29;
            auto heading=[NSTextField labelWithString:caption]; heading.font=[NSFont boldSystemFontOfSize:13];
            heading.frame=NSMakeRect(12,y,370,19); [page addSubview:heading]; y+=22; row=-1; continue;
        }
        NSInteger next=[f[@"row"] integerValue];
        if(row!=next) { if(row>=0) y+=26; row=next; column=0; }
        NSControl* c=nil;
        if([k isEqual:@"choice"]) {
            auto label=[NSTextField labelWithString:caption]; label.frame=NSMakeRect(12,y+2,164,21); [page addSubview:label];
            auto box=[[NSPopUpButton alloc] initWithFrame:NSMakeRect(180,y,205,24) pullsDown:NO];
            if([key isEqual:@"SERVER"]) {
                _server=box; [box addItemsWithTitles:_ru ? @[@"Официальный",@"Другой"] : @[@"Official",@"Custom"]];
                [box selectItemAtIndex:custom ? 1 : 0];
            } else for(NSDictionary* opt in f[@"options"]) {
                [box addItemWithTitle:opt[@"text"]]; box.lastItem.representedObject=opt[@"command"];
                if([opt[@"command"] isEqual:f[@"value"]]) [box selectItem:box.lastItem];
            }
            c=box;
        } else if([key isEqual:@"ROUTE_ADDRESS"]) {
            auto label=[NSTextField labelWithString:caption]; label.frame=NSMakeRect(12,y+2,372,21); [page addSubview:label]; y+=23;
            _address=[[NSTextField alloc] initWithFrame:NSMakeRect(12,y,372,46)];
            [_address.cell setUsesSingleLineMode:NO]; [_address.cell setScrollable:NO]; [_address.cell setWraps:YES];
            _address.lineBreakMode=NSLineBreakByCharWrapping; y+=23;
            _address.stringValue=address; c=_address;
        } else if([k isEqual:@"value"]) {
            auto text=[NSTextField labelWithString:caption]; text.frame=NSMakeRect(12,y,372,23);
            text.lineBreakMode=NSLineBreakByTruncatingTail; text.toolTip=caption; [page addSubview:text]; continue;
        } else if([k isEqual:@"toggle"]) {
            auto b=[NSButton checkboxWithTitle:caption target:self action:@selector(action:)]; b.frame=NSMakeRect(12,y,370,24);
            b.state=[f[@"value"] isEqual:@"1"] ? NSControlStateValueOn : NSControlStateValueOff; c=b;
        } else {
            auto b=[NSButton buttonWithTitle:caption target:self action:@selector(action:)];
            if([key isEqual:@"ROUTE_TEST"]) _test=b;
            if([key isEqual:@"ROUTE_SAVE"]) _save=b;
            b.frame=NSMakeRect(10+column++*188,y,185,25); c=b;
        }
        c.target=self; c.action=@selector(action:); c.identifier=f[@"command"]; c.enabled=[f[@"enabled"] boolValue]; [page addSubview:c];
    }
    height=MAX(height,y+36);
    }
    if(selected) [_tabs selectTabViewItemWithIdentifier:selected];
    [_window setContentSize:NSMakeSize(424,height+48)]; _tabs.frame=_window.contentView.bounds; _window.contentView=_tabs;
    [self enableRoute];
    if(selection.location!=NSNotFound && _address.enabled && [_window makeFirstResponder:_address])
        _address.currentEditor.selectedRange=selection;
}
@end
