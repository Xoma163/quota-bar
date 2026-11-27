#include "quota.h"

namespace quota {
std::wstring countdown(std::time_t seconds, bool russian) {
    if (seconds <= 0) return L"…";
    const auto minutes = seconds / 60 + (seconds % 60 != 0);
    const auto hours = minutes / 60;
    const auto h = russian ? L"ч" : L"h";
    const auto m = russian ? L"м" : L"m";
    if (hours >= 24) return std::to_wstring(hours / 24) + (russian ? L"д " : L"d ") + std::to_wstring(hours % 24) + h;
    if (hours) return std::to_wstring(hours) + h + L" " + std::to_wstring(minutes % 60) + m;
    return std::to_wstring(minutes) + m;
}

bool belowThreshold(int remaining, int threshold) {
    return threshold == 0 ? remaining == 0 : remaining < threshold;
}

AlertAction alertAction(int remaining, int threshold, bool alreadyNotified) {
    if (threshold < 0 || threshold > 100 || remaining < 0 || remaining > 100) return AlertAction::None;
    if (!alreadyNotified) return belowThreshold(remaining, threshold) ? AlertAction::Notify : AlertAction::None;
    // At the maximum selectable threshold, a full refill is the only possible recovery.
    return remaining > threshold || (remaining == 100 && threshold == 100) ? AlertAction::Rearm : AlertAction::None;
}
}
