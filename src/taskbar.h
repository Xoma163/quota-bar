#pragma once

#include <windows.h>
#include <string>
#include "indicator.h"

class TaskbarWidget {
public:
    static constexpr UINT menuMessage = WM_APP + 1;
    void update(HWND bar, HWND controller, const indicator::Label& label, bool dim);
    const std::wstring& displayed() const { return displayed_; }
    void close();

private:
    HWND window_ = nullptr;
    HWND tooltip_ = nullptr;
    std::wstring tooltipText_;
    std::wstring previousLabel_, previousCompact_, displayed_;
    bool icon_ = true;
    int budget_ = 0;
    int width_ = 0, height_ = 0;
    UINT dpi_ = 0;
    bool dim_ = false, light_ = false;
};
