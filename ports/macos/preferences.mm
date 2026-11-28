#import "preferences.h"
#include "../../src/usage_command.h"
#include <cmath>
#include <stdexcept>

@interface QBFlippedView : NSView
@end
@implementation QBFlippedView
- (BOOL)isFlipped { return YES; }
@end

@interface QBPreferences () <NSWindowDelegate>
@end

@implementation QBPreferences {
    NSWindow* _window;
    NSArray* _fields;
    NSTabView* _tabs;
    NSTextView* _commandText;
    NSButton* _commandMode;
    id _commandKeyMonitor;
    BOOL _busy, _ru;
}
- (NSWindow*)window { return _window; }
- (void)dealloc {
    if(_commandKeyMonitor) [NSEvent removeMonitor:_commandKeyMonitor];
}
- (void)show {
    if (!_window) {
        _window=[[NSWindow alloc] initWithContentRect:NSMakeRect(0,0,480,450)
            styleMask:NSWindowStyleMaskTitled|NSWindowStyleMaskClosable backing:NSBackingStoreBuffered defer:NO];
        _window.releasedWhenClosed=NO; _window.title=@"QuotaBar"; [_window center]; _window.delegate=self;
        __weak QBPreferences* weakSelf=self;
        _commandKeyMonitor=[NSEvent addLocalMonitorForEventsMatchingMask:NSEventMaskKeyDown handler:^NSEvent*(NSEvent* event) {
            QBPreferences* prefs=weakSelf;
            if(!prefs || (event.window && event.window!=prefs->_window) || !prefs->_window.isKeyWindow) return event;
            NSTextView* editor=prefs->_commandText;
            if(!editor || prefs->_window.firstResponder!=editor) return event;
            auto modifiers=event.modifierFlags & (NSEventModifierFlagDeviceIndependentFlagsMask & ~NSEventModifierFlagCapsLock);
            if(modifiers!=NSEventModifierFlagCommand && modifiers!=NSEventModifierFlagControl) return event;
            NSString* key=event.charactersIgnoringModifiers.lowercaseString;
            if([key isEqualToString:@"a"] || event.keyCode==0x00) [editor selectAll:nil];
            else if([key isEqualToString:@"c"] || event.keyCode==0x08) [editor copy:nil];
            else if(editor.editable && ([key isEqualToString:@"v"] || event.keyCode==0x09)) [editor paste:nil];
            else if(editor.editable && ([key isEqualToString:@"x"] || event.keyCode==0x07)) [editor cut:nil];
            else return event;
            return nil;
        }];
    }
    [NSApp activateIgnoringOtherApps:YES]; [_window makeKeyAndOrderFront:nil];
}
- (void)windowWillClose:(NSNotification*)note {
    [_window endEditingFor:nil];
    _commandText=nil; _commandMode=nil; _tabs=nil; _fields=nil;
    _window.contentView=[NSView new];
}
- (void)saveCommand:(NSButton*)sender {
    if(_busy || !sender.enabled) return;
    BOOL enabled=_commandMode.state==NSControlStateValueOn;
    NSString* draft=_commandText.string ?: @"";
    if(enabled && ![draft stringByTrimmingCharactersInSet:NSCharacterSet.whitespaceAndNewlineCharacterSet].length) {
        NSAlert* alert=[NSAlert new];
        alert.messageText=_ru ? @"Введите команду перед сохранением." : @"Enter a command before saving.";
        [alert beginSheetModalForWindow:_window completionHandler:nil];
        return;
    }
    try {
        const char* utf8=draft.UTF8String;
        if(!utf8) throw std::runtime_error("invalid command encoding");
        usagecmd::save({bool(enabled),std::string(utf8,[draft lengthOfBytesUsingEncoding:NSUTF8StringEncoding])});
    } catch(...) {
        if(sender==_commandMode) {
            _commandMode.state=NSControlStateValueOn;
            _commandText.editable=YES;
        }
        NSAlert* alert=[NSAlert new];
        alert.messageText=_ru ? @"Не удалось сохранить настройки команды." : @"Could not save command settings.";
        [alert beginSheetModalForWindow:_window completionHandler:nil];
        return;
    }
    if(self.command) self.command(@"refresh");
}
- (void)toggleCommand:(NSButton*)sender {
    if(_busy || !sender.enabled) return;
    _commandText.editable=sender.state==NSControlStateValueOn;
    if(!_commandText.editable) [self saveCommand:sender];
}
- (void)action:(NSControl*)sender {
    if(_busy || !sender.enabled) return;
    for(NSDictionary* f in _fields) {
        NSString* key=f[@"id"];
        if(![key isEqual:sender.identifier]) continue;
        NSString* cmd=[f[@"kind"] isEqual:@"choice"] ? ((NSPopUpButton*)sender).selectedItem.representedObject : f[@"command"];
        if([key isEqual:@"STARTUP"])
            ((NSButton*)sender).state=[f[@"value"] isEqual:@"1"] ? NSControlStateValueOn : NSControlStateValueOff;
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
    NSString* commandDraft=[_commandText.string copy];
    BOOL commandEnabled=_commandMode.state==NSControlStateValueOn;
    if(!commandDraft) try {
        auto config=usagecmd::load();
        commandEnabled=config.enabled;
        commandDraft=[[NSString alloc] initWithBytes:config.text.data() length:config.text.size() encoding:NSUTF8StringEncoding];
    } catch(...) {}
    NSRange selection=_commandText && _window.firstResponder==_commandText ? _commandText.selectedRange : NSMakeRange(NSNotFound,0);
    _commandText=nil; _commandMode=nil;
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
        } else if([key isEqual:@"COMMAND_TEXT"] && [k isEqual:@"edit"]) {
            auto label=[NSTextField labelWithString:caption]; label.frame=NSMakeRect(12,y,428,21); [page addSubview:label];
            auto scroll=[NSTextView scrollableTextView];
            _commandText=(NSTextView*)scroll.documentView;
            _commandText.richText=NO;
            _commandText.automaticQuoteSubstitutionEnabled=NO;
            _commandText.automaticDashSubstitutionEnabled=NO;
            _commandText.automaticTextReplacementEnabled=NO;
            _commandText.automaticSpellingCorrectionEnabled=NO;
            _commandText.smartInsertDeleteEnabled=NO;
            _commandText.font=[NSFont monospacedSystemFontOfSize:13 weight:NSFontWeightRegular];
            _commandText.textContainerInset=NSMakeSize(3,3);
            _commandText.editable=commandEnabled && [f[@"enabled"] boolValue];
            _commandText.string=commandDraft ?: @"";
            [_commandText setAccessibilityLabel:caption];
            CGFloat textHeight=6*std::ceil([_commandText.layoutManager defaultLineHeightForFont:_commandText.font])+8;
            scroll.borderType=NSBezelBorder;
            scroll.frame=NSMakeRect(12,y+22,428,textHeight);
            [page addSubview:scroll];
            y+=textHeight+2;
            continue;
        } else if([k isEqual:@"value"]) {
            auto text=[NSTextField labelWithString:caption]; text.frame=NSMakeRect(12,y,428,23);
            text.lineBreakMode=NSLineBreakByTruncatingTail; text.toolTip=caption; [page addSubview:text]; continue;
        } else if([k isEqual:@"toggle"]) {
            auto b=[NSButton checkboxWithTitle:caption target:self action:@selector(action:)]; b.frame=NSMakeRect(12,y,428,24);
            BOOL on=[f[@"value"] isEqual:@"1"];
            if([key isEqual:@"COMMAND_MODE"]) { _commandMode=b; on=commandEnabled; }
            b.state=on ? NSControlStateValueOn : NSControlStateValueOff; c=b;
        } else {
            auto b=[NSButton buttonWithTitle:caption target:self action:@selector(action:)];
            if([key isEqual:@"UNINSTALL"]) b.bezelColor=NSColor.systemRedColor;
            b.frame=NSMakeRect(10+column++*216,y,213,25); c=b;
        }
        c.target=self;
        c.action=c==_commandMode ? @selector(toggleCommand:) : [key isEqual:@"COMMAND_SAVE"] ? @selector(saveCommand:) : @selector(action:);
        c.identifier=key; c.enabled=[f[@"enabled"] boolValue]; [page addSubview:c];
    }
    height=MAX(height,y+38);
    }
    if(selected) [_tabs selectTabViewItemWithIdentifier:selected];
    [_window setContentSize:NSMakeSize(480,height+48)]; _tabs.frame=_window.contentView.bounds; _window.contentView=_tabs;
    if(selection.location!=NSNotFound && _commandText && [_window makeFirstResponder:_commandText])
        _commandText.selectedRange=selection;
}
@end
