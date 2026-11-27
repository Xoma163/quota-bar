#pragma once
#include <string>

namespace identity {
inline std::string menuAccount(const char* provider, bool signedIn, bool privacy, bool ru,
                               const std::string& nickname, const std::string& email) {
    if (!signedIn) return ru ? "Вход не выполнен" : "Not signed in";
    const auto user = privacy ? "example" : nickname.empty() ? email.substr(0, email.find('@')) : nickname;
    return std::string(ru ? "Вход выполнен · " : "Signed in · ") + provider + (user.empty() ? "" : " · " + user);
}
}
