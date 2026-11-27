#pragma once
#include "json.h"
#include <cstdint>
#include <string_view>

namespace identity {
inline std::string email(const json::Value& claims) {
    const auto& field = claims.get("email");
    if (!field.is<std::string>()) return {};
    const auto& text = field.get<std::string>();
    if (text.size() > 320 || text.find('@') == std::string::npos) return {};
    for (unsigned char c : text) if (c < 32 || c == 127) return {};
    return text;
}

// Display only. Authentication decisions never depend on locally decoded claims.
inline std::string alias(const json::Value& claims) {
    for(auto key:{"preferred_username","nickname"}) {
        const auto& field=claims.get(key);
        if(!field.is<std::string>()) continue;
        const auto& s=field.get<std::string>();
        if(s.empty() || s.size()>80 || s.find('@')!=s.npos) continue;
        bool valid=true; for(unsigned char c:s) if(c<32 || c==127) valid=false;
        if(valid) return s;
    }
    return {};
}
inline std::string tokenField(const std::string& jwt, bool wantAlias) {
    auto first = jwt.find('.');
    if (first == jwt.npos) return {};
    auto end = jwt.find('.', first + 1);
    if (end == jwt.npos || end - first > 32768) return {};
    constexpr std::string_view alphabet = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";
    std::string payload;
    std::uint32_t buffer = 0;
    int bits = 0;
    for (auto i = first + 1; i < end; ++i) {
        auto value = alphabet.find(jwt[i]);
        if (value == alphabet.npos) return {};
        buffer = (buffer << 6) | static_cast<unsigned>(value);
        bits += 6;
        if (bits >= 8) { bits -= 8; payload.push_back(static_cast<char>((buffer >> bits) & 255)); }
    }
    try {
        auto claims = json::parse(payload);
        auto get=wantAlias ? alias : email;
        auto result = get(claims);
        const auto& profile = claims.get("https://api.openai.com/profile");
        return result.empty() && profile.is<picojson::object>() ? get(profile) : result;
    } catch (const std::exception&) { return {}; }
}
inline std::string tokenEmail(const std::string& jwt) { return tokenField(jwt,false); }
}
