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
bool presentCode(const std::string& code, bool ru, const account::Ready& ready) {
    [NSApplication sharedApplication];
    [NSApp setActivationPolicy:NSApplicationActivationPolicyAccessory];
    [NSWorkspace.sharedWorkspace openURL:[NSURL URLWithString:[NSString stringWithUTF8String:account::activeProvider().deviceUrl]]];
    [NSApp activateIgnoringOtherApps:YES];
    NSAlert* alert = [NSAlert new];
    alert.messageText = [NSString stringWithUTF8String:code.c_str()];
    alert.informativeText = [NSString stringWithFormat:(ru ? @"Введите код на странице %s. После подтверждения окно закроется само." : @"Enter this code at %s. This window closes automatically after confirmation."), account::activeProvider().deviceUrl];
    [alert addButtonWithTitle:ru ? @"Копировать код" : @"Copy code"];
    [alert addButtonWithTitle:ru ? @"Отмена" : @"Cancel"];
    NSTimer* timer = [NSTimer timerWithTimeInterval:0.2 repeats:YES block:^(NSTimer*) {
        if (ready()) [NSApp stopModalWithCode:NSModalResponseOK];
    }];
    [[NSRunLoop currentRunLoop] addTimer:timer forMode:NSModalPanelRunLoopMode];
    for (;;) {
        auto result = [alert runModal];
        if (result != NSAlertFirstButtonReturn) { [timer invalidate]; return result == NSModalResponseOK; }
        [NSPasteboard.generalPasteboard clearContents];
        [NSPasteboard.generalPasteboard setString:alert.messageText forType:NSPasteboardTypeString];
    }
}
void notify(const std::string& message) {
    NSUserNotification* notification = [NSUserNotification new];
    notification.title = @"QuotaBar";
    notification.informativeText = [NSString stringWithUTF8String:message.c_str()];
    [NSUserNotificationCenter.defaultUserNotificationCenter deliverNotification:notification];
}
}
