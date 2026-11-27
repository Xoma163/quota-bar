#pragma once
#include "taskbar.h"
#include <map>
#include <vector>

struct PanelDisplay { HWND bar; int number; bool primary; };
class Displays {
public:
    static std::vector<PanelDisplay> enumerate();
    void update(HWND owner, const indicator::Label& text, bool dim, int selected);
    std::wstring labelAtCursor(const std::wstring& fallback) const;
    void close();
private:
    std::map<HWND, TaskbarWidget> widgets_;
};
