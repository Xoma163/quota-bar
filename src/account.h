#pragma once

#include "quota.h"
#include <functional>
#include <string_view>

namespace account {
bool signedIn();
struct SignOutResult {
    bool revocationConfirmed;
    bool localCredentialsCleared;
};
SignOutResult signOut();
// Call on the single network worker. The callback presents the code locally.
using Ready = std::function<bool()>;
using CodePrompt = std::function<bool(const std::string&, const Ready&)>;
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
