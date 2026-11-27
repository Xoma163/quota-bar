#include "usage.h"
#include "json.h"
#include "identity.h"
#include <cmath>
#include <limits>
#include <algorithm>
#include <iomanip>
#include <sstream>

namespace account::codex {
using quota::Snapshot;
using quota::Window;
namespace {
// The API uses RFC 3339. Normalize offsets before sorting or displaying local time.
std::optional<std::time_t> expiryTime(const std::string& text) {
    std::istringstream in(text);
    std::tm tm{};
    in >> std::get_time(&tm, "%Y-%m-%dT%H:%M:%S");
    if (in.fail()) return {};
    if (in.peek() == '.') {
        in.get();
        if (!std::isdigit(in.peek())) return {};
        while (std::isdigit(in.peek())) in.get();
    }
    const int zone = in.get();
    int offset = 0;
    if (zone == '+' || zone == '-') {
        auto pair = [&in]() { int a = in.get(), b = in.get();
            return std::isdigit(a) && std::isdigit(b) ? (a - '0') * 10 + b - '0' : -1; };
        int hour = pair();
        if (in.get() != ':') return {};
        int minute = pair();
        if (hour < 0 || hour > 23 || minute < 0 || minute > 59) return {};
        offset = (zone == '+' ? 1 : -1) * (hour * 3600 + minute * 60);
    } else if (zone != 'Z') return {};
    if (in.peek() != std::char_traits<char>::eof()) return {};
    int day = tm.tm_mday;
#ifdef _WIN32
    auto utc = _mkgmtime(&tm);
#else
    auto utc = timegm(&tm);
#endif
    if (utc < 0 || tm.tm_mday != day) return {};
    return utc - offset;
}
}

void addResetDetails(Snapshot& snapshot, const std::string& body) {
    const auto root = json::parse(body);
    const auto& credits = root.get("credits");
    if (!credits.is<picojson::array>()) throw std::runtime_error("Missing reset credit list");
    std::vector<std::optional<std::time_t>> expiries;
    for (const auto& credit : credits.get<picojson::array>()) {
        if (!credit.is<picojson::object>()) continue;
        const auto& status = credit.get("status");
        if (!status.is<std::string>() || status.get<std::string>() != "available") continue;
        const auto& end = credit.get("expires_at");
        expiries.push_back(end.is<std::string>() ? expiryTime(end.get<std::string>()) : std::nullopt);
    }
    std::sort(expiries.begin(), expiries.end(), [](auto a, auto b) { return a && (!b || *a < *b); });
    const auto& count = root.get("available_count");
    if (count.is<double>() && count.get<double>() >= 0 && count.get<double>() <= std::numeric_limits<int>::max() &&
        std::floor(count.get<double>()) == count.get<double>()) snapshot.resetCredits = static_cast<int>(count.get<double>());
    else if (!snapshot.resetCredits) snapshot.resetCredits = static_cast<int>(expiries.size());
    snapshot.resetExpiries = std::move(expiries);
}

Snapshot parseUsage(const std::string& body) {
    const auto root = json::parse(body);
    const auto& limits = root.get("rate_limit");
    Snapshot snapshot;
    snapshot.email = identity::email(root);
    if (limits.is<picojson::object>()) {
        for (const char* key : {"primary_window", "secondary_window"}) {
            const auto& window = limits.get(key);
            if (!window.is<picojson::object>()) continue;
            const auto& used = window.get("used_percent");
            const auto& reset = window.get("reset_at");
            const auto& span = window.get("limit_window_seconds");
            if (!used.is<double>() || !reset.is<double>() || !span.is<double>()) continue;
            if (!(used.get<double>() >= 0 && used.get<double>() <= 100 &&
                  reset.get<double>() > 0 && reset.get<double>() < 32503680000.0)) continue;
            Window value{static_cast<int>(std::round(100 - used.get<double>())),
                         static_cast<std::time_t>(reset.get<double>())};
            if (span.get<double>() == 604800) snapshot.weekly = value;
            if (span.get<double>() == 18000) snapshot.fiveHour = value;
        }
    }
    if (!snapshot.weekly && !snapshot.fiveHour) throw std::runtime_error("No supported limit window");
    const auto& credits = root.get("rate_limit_reset_credits");
    if (credits.is<picojson::object>()) {
        const auto& count = credits.get("available_count");
        if (count.is<double>() && count.get<double>() >= 0 &&
            count.get<double>() <= std::numeric_limits<int>::max() && std::floor(count.get<double>()) == count.get<double>())
            snapshot.resetCredits = static_cast<int>(count.get<double>());
    }
    return snapshot;
}

}
