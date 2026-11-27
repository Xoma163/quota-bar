#pragma once
#include <charconv>
#include <string_view>

#ifndef QUOTABAR_BUILD
#define QUOTABAR_BUILD 0
#endif
namespace release {
inline constexpr int current = QUOTABAR_BUILD;
inline int number(std::string_view tag) {
    if (tag.substr(0, 6) != "build-") return -1;
    int n = 0;
    auto end = tag.data() + tag.size();
    auto result = std::from_chars(tag.data() + 6, end, n);
    return result.ec == std::errc{} && result.ptr == end && n > 0 ? n : -1;
}
// 0: no published release. -1: request failed or tag is not recognized.
int latest();
}
