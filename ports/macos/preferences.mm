#import "preferences.h"
#include "../../src/global_proxy.h"

@interface QBFlippedView : NSView
@end
@implementation QBFlippedView
- (BOOL)isFlipped { return YES; }
@end

@interface QBPreferences () <NSWindowDelegate, NSTextFieldDelegate>
@end

@implementation QBPreferences {
    NSWindow* _window;
    NSArray* _fields;
    NSTabView* _tabs;
    NSTextField* _proxy;
    id _proxyKeyMonitor;
    BOOL _busy, _ru;
    BOOL _proxyEdited;
    NSUInteger _proxyTestGeneration;
}
- (NSWindow*)window { return _window; }
- (void)dealloc {
    if(_proxyKeyMonitor) [NSEvent removeMonitor:_proxyKeyMonitor];
}
- (void)show {
    if (!_window) {
        _window=[[NSWindow alloc] initWithContentRect:NSMakeRect(0,0,480,450)
            styleMask:NSWindowStyleMaskTitled|NSWindowStyleMaskClosable backing:NSBackingStoreBuffered defer:NO];
        _window.releasedWhenClosed=NO; _window.title=@"QuotaBar"; [_window center]; _window.delegate=self;
        __weak QBPreferences* weakSelf=self;
        _proxyKeyMonitor=[NSEvent addLocalMonitorForEventsMatchingMask:NSEventMaskKeyDown handler:^NSEvent*(NSEvent* event) {
            QBPreferences* prefs=weakSelf;
            if(!prefs || (event.window && event.window!=prefs->_window) || !prefs->_window.isKeyWindow) return event;
            NSText* editor=prefs->_proxy.currentEditor;
            if(!editor || prefs->_window.firstResponder!=editor || !prefs->_proxy.enabled) return event;
            auto modifiers=event.modifierFlags & (NSEventModifierFlagDeviceIndependentFlagsMask & ~NSEventModifierFlagCapsLock);
            if(modifiers!=NSEventModifierFlagCommand && modifiers!=NSEventModifierFlagControl) return event;
            NSString* key=event.charactersIgnoringModifiers.lowercaseString;
            if([key isEqualToString:@"a"] || event.keyCode==0x00) [editor selectAll:nil];
            else if([key isEqualToString:@"v"] || event.keyCode==0x09) [editor paste:nil];
            else return event;
            return nil;
        }];
    }
    [NSApp activateIgnoringOtherApps:YES]; [_window makeKeyAndOrderFront:nil];
}
- (void)windowWillClose:(NSNotification*)note {
    ++_proxyTestGeneration;
    [_window endEditingFor:nil];
    _proxyEdited=NO;
    _proxy=nil; _tabs=nil; _fields=nil;
    _window.contentView=[NSView new];
}
- (void)controlTextDidChange:(NSNotification*)note {
    if(note.object==_proxy) _proxyEdited=YES;
}
- (void)action:(NSControl*)sender {
    if(_busy || !sender.enabled || sender==_proxy) return;
    if([sender.identifier isEqual:@"PROXY_TEST"]) {
        NSString* draft=[(_proxy.currentEditor.string ?: _proxy.stringValue) copy];
        NSUInteger generation=++_proxyTestGeneration;
        __weak QBPreferences* weakSelf=self;
        dispatch_async(dispatch_get_global_queue(QOS_CLASS_USER_INITIATED,0), ^{
            bool ok=false;
            try {
                ok=proxysettings::test(std::string(draft.UTF8String,[draft lengthOfBytesUsingEncoding:NSUTF8StringEncoding]));
            } catch(...) {}
            dispatch_async(dispatch_get_main_queue(), ^{
                QBPreferences* prefs=weakSelf;
                if(!prefs || prefs->_proxyTestGeneration!=generation || !prefs->_window.visible) return;
                NSAlert* alert=[NSAlert new];
                alert.messageText=ok ? (prefs->_ru ? @"Подключение установлено." : @"Connection succeeded.")
                                     : (prefs->_ru ? @"Не удалось подключиться." : @"Connection failed.");
                [alert beginSheetModalForWindow:prefs->_window completionHandler:nil];
            });
        });
        return;
    }
    if([sender.identifier isEqual:@"PROXY_SAVE"]) {
        if(!_proxyEdited) return;
        NSString* draft=_proxy.currentEditor.string ?: _proxy.stringValue;
        if(!draft.length) {
            NSAlert* alert=[NSAlert new];
            alert.messageText=_ru ? @"Удалить сохранённый прокси?" : @"Clear the saved proxy?";
            [alert addButtonWithTitle:_ru ? @"Отмена" : @"Cancel"];
            [alert addButtonWithTitle:_ru ? @"Удалить" : @"Clear"];
            if([alert runModal]!=NSAlertSecondButtonReturn || _busy) return;
        }
        try {
            proxysettings::save(std::string(draft.UTF8String,[draft lengthOfBytesUsingEncoding:NSUTF8StringEncoding]));
            _proxyEdited=NO;
        } catch(...) {
            NSAlert* alert=[NSAlert new];
            alert.messageText=_ru ? @"Не удалось сохранить настройки прокси." : @"Could not save proxy settings.";
            [alert runModal]; return;
        }
        return;
    }
    for(NSDictionary* f in _fields) {
        NSString* key=f[@"id"];
        if(![key isEqual:sender.identifier]) continue;
        NSString* cmd=[f[@"kind"] isEqual:@"choice"] ? ((NSPopUpButton*)sender).selectedItem.representedObject : f[@"command"];
        if(cmd.length && self.command) self.command(cmd);
        return;
    }
}
- (void)render:(NSDictionary*)model {
    NSString* theme=model[@"THEME"];
    _window.appearance=[theme isEqual:@"dark"] ? [NSAppearance appearanceNamed:NSAppearanceNameDarkAqua] :
        [theme isEqual:@"light"] ? [NSAppearance appearanceNamed:NSAppearanceNameAqua] : nil;
    NSArray* fields=model[@"fields"];
    _busy=[model[@"busy"] boolValue]; _ru=[model[@"russian"] boolValue];
    if(!fields || !_window) return;
    if([_fields isEqual:fields]) return;
    NSText* editor=_proxy.currentEditor;
    NSString* proxyDraft=[(editor.string ?: _proxy.stringValue) copy];
    if(!proxyDraft) {
        try {
            auto saved=proxysettings::load();
            proxyDraft=[[NSString alloc] initWithBytes:saved.data() length:saved.size() encoding:NSUTF8StringEncoding];
        } catch(...) {}
    }
    NSRange selection=editor ? editor.selectedRange : NSMakeRange(NSNotFound,0);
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
            for(NSDictionary* opt in f[@"options"]) {
                [box addItemWithTitle:opt[@"text"]]; box.lastItem.representedObject=opt[@"command"];
                if([opt[@"command"] isEqual:f[@"value"]]) [box selectItem:box.lastItem];
            }
            c=box;
        } else if([key isEqual:@"PROXY_URL"] && [k isEqual:@"secret"]) {
            auto label=[NSTextField labelWithString:caption]; label.frame=NSMakeRect(12,y,428,21); [page addSubview:label];
            _proxy=[[NSTextField alloc] initWithFrame:NSMakeRect(12,y+22,428,60)];
            NSTextFieldCell* cell=(NSTextFieldCell*)_proxy.cell;
            cell.usesSingleLineMode=NO; cell.scrollable=NO; cell.wraps=YES;
            cell.lineBreakMode=NSLineBreakByCharWrapping;
            y+=62;
            _proxy.placeholderString=_ru ? @"Новый URL прокси" : @"New proxy URL";
            _proxy.stringValue=proxyDraft ?: @""; _proxy.delegate=self; c=_proxy;
        } else if([k isEqual:@"value"]) {
            auto text=[NSTextField labelWithString:caption]; text.frame=NSMakeRect(12,y,428,23);
            text.lineBreakMode=NSLineBreakByTruncatingTail; text.toolTip=caption; [page addSubview:text]; continue;
        } else if([k isEqual:@"toggle"]) {
            auto b=[NSButton checkboxWithTitle:caption target:self action:@selector(action:)]; b.frame=NSMakeRect(12,y,428,24);
            b.state=[f[@"value"] isEqual:@"1"] ? NSControlStateValueOn : NSControlStateValueOff; c=b;
        } else {
            auto b=[NSButton buttonWithTitle:caption target:self action:@selector(action:)];
            if([key isEqual:@"UNINSTALL"]) b.bezelColor=NSColor.systemRedColor;
            b.frame=NSMakeRect(10+column++*216,y,213,25); c=b;
        }
        c.target=self; c.action=@selector(action:); c.identifier=key; c.enabled=[f[@"enabled"] boolValue]; [page addSubview:c];
    }
    height=MAX(height,y+38);
    }
    if(selected) [_tabs selectTabViewItemWithIdentifier:selected];
    [_window setContentSize:NSMakeSize(480,height+48)]; _tabs.frame=_window.contentView.bounds; _window.contentView=_tabs;
    if(selection.location!=NSNotFound && _proxy.enabled && [_window makeFirstResponder:_proxy])
        _proxy.currentEditor.selectedRange=selection;
}
@end
