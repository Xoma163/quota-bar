#include "displays.h"
#include <algorithm>
#include <cwchar>

std::vector<PanelDisplay> Displays::enumerate() {
    std::vector<PanelDisplay> result;
    for (auto name : {L"Shell_TrayWnd", L"Shell_SecondaryTrayWnd"}) {
        HWND bar = nullptr;
        while ((bar = FindWindowExW(nullptr, bar, name, nullptr))) {
            MONITORINFOEXW info{};
            info.cbSize = sizeof info;
            if (!GetMonitorInfoW(MonitorFromWindow(bar, MONITOR_DEFAULTTONEAREST), &info)) continue;
            const wchar_t* digits = info.szDevice + std::wcslen(info.szDevice);
            while (digits > info.szDevice && digits[-1] >= L'0' && digits[-1] <= L'9') --digits;
            int number = _wtoi(digits);
            result.push_back({bar, number > 0 ? number : static_cast<int>(result.size() + 1), bool(info.dwFlags & MONITORINFOF_PRIMARY)});
        }
    }
    std::sort(result.begin(), result.end(), [](auto a, auto b) { return a.number < b.number; });
    return result;
}

std::wstring Displays::labelAtCursor(const std::wstring& fallback) const {
    POINT cursor{};
    GetCursorPos(&cursor);
    auto monitor = MonitorFromPoint(cursor, MONITOR_DEFAULTTONEAREST);
    for (const auto& [bar, widget] : widgets_)
        if (MonitorFromWindow(bar, MONITOR_DEFAULTTONULL) == monitor) return widget.displayed();
    return fallback;
}

void Displays::update(HWND owner, const indicator::Label& text, bool dim, int selected) {
    const auto panels = enumerate();
    const bool missing = selected && std::none_of(panels.begin(), panels.end(), [=](auto p) { return p.number == selected; });
    auto enabled = [&](auto p) { return !selected || p.number == selected || (missing && p.primary); };
    for (auto it = widgets_.begin(); it != widgets_.end();) {
        if (std::any_of(panels.begin(), panels.end(), [&](auto p) { return p.bar == it->first && enabled(p); })) ++it;
        else { it->second.close(); it = widgets_.erase(it); }
    }
    for (auto p : panels) if (enabled(p)) widgets_[p.bar].update(p.bar, owner, text, dim);
}

void Displays::close() {
    for (auto& pair : widgets_) pair.second.close();
    widgets_.clear();
}
