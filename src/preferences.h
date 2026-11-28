#pragma once
#include "menu.h"

class Preferences {
public:
    static constexpr UINT commandMessage = WM_APP + 4;
    bool show(HWND owner);
    HWND handle() const { return window_; }
    void sync(const menu::State& state);
    static void applyMenuTheme();
private:
    static INT_PTR CALLBACK procedure(HWND, UINT, WPARAM, LPARAM);
    HWND window_{};
    bool demo_{true};
    bool proxyLoaded_{};
    UINT_PTR proxyTest_{};
};
