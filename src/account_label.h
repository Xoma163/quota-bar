#pragma once
#include <string>

namespace identity {
inline std::string menuAccount(const char* provider, bool signedIn, bool privacy, bool ru,
                               const std::string& email) {
    if (!signedIn) return ru ? "Вход не выполнен" : "Not signed in";
    const auto user = privacy ? "user@example.com" : email;
    return std::string(ru ? "Вход выполнен · " : "Signed in · ") + provider + (user.empty() ? "" : " · " + user);
}
}
