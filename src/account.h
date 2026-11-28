#pragma once

#include "quota.h"
#include <functional>
#include <stdexcept>
#include <string_view>

namespace account {
struct DeviceStartError : std::runtime_error {
    unsigned status;
    explicit DeviceStartError(unsigned code):std::runtime_error("Device authorization unavailable"),status(code){}
};
inline std::string deviceStartMessage(unsigned status,bool ru) {
    std::string text=ru?"Не удалось получить код входа":"Could not obtain a sign-in code";
    if(status) text+=" (HTTP "+std::to_string(status)+")";
    return text+(ru?". Проверьте адрес и поддержку входа по коду Codex на сервере.":". Check the server address and support for Codex device authorization.");
}
bool signedIn();
struct SignOutResult {
    bool revocationConfirmed;
    bool localCredentialsCleared;
};
SignOutResult signOut();
// Call on the single network worker. The callback presents the code locally.
using Ready = std::function<bool()>;
// The optional verification URI is untrusted until checked against the active route.
using CodePrompt = std::function<bool(const std::string&, const std::string&, const std::string&, const Ready&)>;
void signIn(const CodePrompt& presentCode, const std::function<bool()>& cancelled);
quota::Snapshot readUsage();

// IDs are stable storage keys, not display labels. URLs are trusted ASCII literals.
struct Provider {
    std::string_view id;
    const char* name;
    const char* menuHeading;
    const char* deviceUrl;
    const char* usageUrl;
    bool (*signedIn)();
    SignOutResult (*signOut)();
    void (*signIn)(const CodePrompt&, const std::function<bool()>&);
    quota::Snapshot (*readUsage)();
};
const Provider* findProvider(std::string_view id);
const Provider& activeProvider();
}
