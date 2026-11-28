#import <AppKit/AppKit.h>
#import <Security/Security.h>
#import <SystemConfiguration/SystemConfiguration.h>
#include <netinet/in.h>
#include "desktop.h"
#include "vault.h"
#include "route_posix.h"
#include <stdexcept>

namespace {
NSMutableDictionary* query() {
    return [@{(__bridge id)kSecClass: (__bridge id)kSecClassGenericPassword,
              (__bridge id)kSecAttrService: @"org.codexquotabar.session",
              (__bridge id)kSecAttrAccount: [NSString stringWithUTF8String:routeposix::credentialAccount().c_str()]} mutableCopy];
}
void check(OSStatus status) {
    if (status != errSecSuccess) throw std::runtime_error("Keychain unavailable");
}
}
namespace vault {
std::string load() {
    auto q = query();
    q[(__bridge id)kSecReturnData] = @YES;
    CFTypeRef item = nullptr;
    auto status = SecItemCopyMatching((__bridge CFDictionaryRef)q, &item);
    if (status == errSecItemNotFound) return {};
    check(status);
    NSData* data = CFBridgingRelease(item);
    return {static_cast<const char*>(data.bytes), data.length};
}
void save(const std::string& token) {
    auto q = query();
    NSDictionary* value = @{(__bridge id)kSecValueData: [NSData dataWithBytes:token.data() length:token.size()]};
    auto rc = SecItemUpdate((__bridge CFDictionaryRef)q, (__bridge CFDictionaryRef)value);
    if (rc == errSecItemNotFound) {
        [q addEntriesFromDictionary:value];
        rc = SecItemAdd((__bridge CFDictionaryRef)q, nullptr);
    }
    check(rc);
}
void clear() {
    auto rc = SecItemDelete((__bridge CFDictionaryRef)query());
    if (rc != errSecItemNotFound) check(rc);
}
}
namespace desktop {
bool online() {
    sockaddr_in addr{}; addr.sin_len=sizeof addr; addr.sin_family=AF_INET;
    auto ref=SCNetworkReachabilityCreateWithAddress(nullptr,reinterpret_cast<const sockaddr*>(&addr));
    if (!ref) return true;
    SCNetworkReachabilityFlags flags{};
    bool known=SCNetworkReachabilityGetFlags(ref,&flags); CFRelease(ref);
    return !known || (flags & kSCNetworkReachabilityFlagsReachable);
}
bool russian() { return [NSLocale.preferredLanguages.firstObject hasPrefix:@"ru"]; }
bool presentCode(const std::string& code,const std::string& url, bool ru, const account::Ready& ready) {
    [NSApplication sharedApplication];
    [NSApp setActivationPolicy:NSApplicationActivationPolicyAccessory];
    NSString* address = [NSString stringWithUTF8String:url.c_str()];
    NSURL* page = address.length ? [NSURL URLWithString:address] : nil;
    BOOL opened = page && [NSWorkspace.sharedWorkspace openURL:page];
    [NSApp activateIgnoringOtherApps:YES];
    NSAlert* alert = [NSAlert new];
    alert.messageText = [NSString stringWithUTF8String:code.c_str()];
    NSString* instruction = opened ? (ru ? @"Введите код на странице:" : @"Enter this code at:")
        : (ru ? @"Не удалось открыть браузер. Откройте ссылку вручную и введите код:" : @"Couldn’t open the browser. Open this link manually and enter the code:");
    alert.informativeText = [NSString stringWithFormat:@"%@\n%@\n\n%@", instruction, address,
        ru ? @"После подтверждения окно закроется само." : @"This window closes automatically after confirmation."];
    [alert addButtonWithTitle:ru ? @"Копировать код" : @"Copy code"];
    [alert addButtonWithTitle:ru ? @"Отмена" : @"Cancel"];
    [alert addButtonWithTitle:ru ? @"Копировать ссылку" : @"Copy link"];
    NSTimer* timer = [NSTimer timerWithTimeInterval:0.2 repeats:YES block:^(NSTimer*) {
        if (ready()) [NSApp stopModalWithCode:NSModalResponseOK];
    }];
    [[NSRunLoop currentRunLoop] addTimer:timer forMode:NSModalPanelRunLoopMode];
    for (;;) {
        auto result = [alert runModal];
        if (result != NSAlertFirstButtonReturn && result != NSAlertThirdButtonReturn) { [timer invalidate]; return result == NSModalResponseOK; }
        [NSPasteboard.generalPasteboard clearContents];
        [NSPasteboard.generalPasteboard setString:(result == NSAlertFirstButtonReturn ? alert.messageText : address) forType:NSPasteboardTypeString];
    }
}
bool notify(const std::string& message) {
    NSUserNotification* notification = [NSUserNotification new];
    notification.title = @"QuotaBar";
    notification.informativeText = [NSString stringWithUTF8String:message.c_str()];
    [NSUserNotificationCenter.defaultUserNotificationCenter deliverNotification:notification];
    return true;
}
}
