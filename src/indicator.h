#pragma once
#include "quota.h"

namespace indicator {
enum class Limits { Weekly, FiveHour, Both };
enum class Format { Countdown, Percent, Time, Date };
struct Style {
    Limits limits = Limits::Weekly;
    Format format = Format::Countdown;
    bool icon = true;
};
struct Label {
    std::wstring full, compact;
    bool icon;
    std::wstring tooltip;
};

inline std::wstring resetDate(std::time_t reset) {
    std::tm local{};
#ifdef _WIN32
    if (localtime_s(&local, &reset)) return L"—";
#else
    if (!localtime_r(&reset, &local)) return L"—";
#endif
    wchar_t text[32]{};
    std::wcsftime(text, 32, L"%d.%m %H:%M", &local);
    return text;
}
inline Label label(const quota::Snapshot& data, Style style, std::time_t now, bool ru) {
    const bool both = style.limits == Limits::Both && data.weekly && data.fiveHour;
    auto format = [&](quota::Window w, Format f) {
        auto pct = std::to_wstring(w.remaining) + L"%";
        if (f == Format::Percent) return pct;
        if (!w.reset) return f == Format::Time ? L"—" : pct;
        auto time = f == Format::Date ? resetDate(w.reset) : quota::countdown(w.reset - now, ru);
        if (f == Format::Time) return time;
        return both ? pct + L" (" + time + L")" : pct + L" | " + time;
    };
    auto line = [&](Format f) -> std::wstring {
        if (both) return (ru ? L"5ч: " : L"5h: ") + format(*data.fiveHour, f) +
                         (ru ? L" · Нед: " : L" · Wk: ") + format(*data.weekly, f);
        auto window = (style.limits == Limits::FiveHour && data.fiveHour) || !data.weekly ? data.fiveHour : data.weekly;
        return window ? format(*window, f) : (ru ? L"Лимит: —" : L"Quota: —");
    };
    return {line(style.format), line(Format::Percent), style.icon};
}
inline std::wstring preview(const quota::Snapshot& data, Style style, std::time_t now, bool ru) {
    if (data.weekly || data.fiveHour) return label(data,style,now,ru).full;
    quota::Snapshot sample;
    sample.weekly=quota::Window{63,now+61*3600};
    sample.fiveHour=quota::Window{28,now+2*3600};
    return label(sample,style,now,ru).full + (ru ? L" (пример)" : L" (sample)");
}
}
