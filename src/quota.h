#pragma once

#include <ctime>
#include <optional>
#include <string>
#include <vector>

namespace quota {
struct Window {
    int remaining;
    std::time_t reset;
};

struct Snapshot {
    std::optional<Window> weekly;
    std::optional<Window> fiveHour;
    std::optional<int> resetCredits;
    std::optional<std::vector<std::optional<std::time_t>>> resetExpiries;
    std::string email;
    bool resetDetailsFailed=false;
    std::optional<std::time_t> observedAt;
};

std::wstring countdown(std::time_t seconds, bool russian);
bool belowThreshold(int remaining, int threshold);
enum class AlertAction { None, Notify, Rearm };
AlertAction alertAction(int remaining, int threshold, bool alreadyNotified);
}
