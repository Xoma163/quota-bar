#import <Foundation/Foundation.h>
#import <Security/Security.h>
#include <stdexcept>
#include <string>

namespace proxysettings {
namespace {
NSMutableDictionary* query() {
    return [@{(__bridge id)kSecClass: (__bridge id)kSecClassGenericPassword,
              (__bridge id)kSecAttrService: @"org.codexquotabar.network-proxy",
              (__bridge id)kSecAttrAccount: @"network-proxy"} mutableCopy];
}
void check(OSStatus status) {
    if (status != errSecSuccess) throw std::runtime_error("Proxy secret store unavailable");
}
}

std::string readSecret() {
    auto q = query();
    q[(__bridge id)kSecReturnData] = @YES;
    CFTypeRef item = nullptr;
    auto status = SecItemCopyMatching((__bridge CFDictionaryRef)q, &item);
    if (status == errSecItemNotFound) return {};
    check(status);
    NSData* data = CFBridgingRelease(item);
    if (!data.length) return {};
    return {static_cast<const char*>(data.bytes), data.length};
}

void writeSecret(const std::string& value) {
    auto q = query();
    if (value.empty()) {
        auto status = SecItemDelete((__bridge CFDictionaryRef)q);
        if (status != errSecItemNotFound) check(status);
        return;
    }
    NSDictionary* data = @{(__bridge id)kSecValueData: [NSData dataWithBytes:value.data() length:value.size()]};
    auto status = SecItemUpdate((__bridge CFDictionaryRef)q, (__bridge CFDictionaryRef)data);
    if (status == errSecItemNotFound) {
        [q addEntriesFromDictionary:data];
        q[(__bridge id)kSecAttrLabel] = @"QuotaBar network proxy";
        status = SecItemAdd((__bridge CFDictionaryRef)q, nullptr);
    }
    check(status);
}
}
