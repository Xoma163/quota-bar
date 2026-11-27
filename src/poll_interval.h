#pragma once
#include <array>

namespace polling {
inline constexpr std::array<int, 8> minutes{1, 5, 10, 20, 30, 45, 60, 120};
constexpr int validated(int n) {
    for (auto allowed : minutes) if (n == allowed) return n;
    return 10;
}
}
