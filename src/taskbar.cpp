#include "taskbar.h"
#include "settings.h"
#include "logo.h"
#include <algorithm>
#include <cstdint>
#include <commctrl.h>

namespace {
constexpr auto widgetClass = L"CodexQuotaBar.Widget";

LRESULT CALLBACK widgetProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == WM_NCCREATE) {
        auto create = reinterpret_cast<CREATESTRUCTW*>(lp);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(create->lpCreateParams));
    }
    if (msg == WM_LBUTTONUP || msg == WM_RBUTTONUP) {
        auto owner = reinterpret_cast<HWND>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
        PostMessageW(owner, TaskbarWidget::menuMessage, 0, 0);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

HWND attach(HWND bar, HWND owner) {
    WNDCLASSW wc{};
    wc.lpfnWndProc = widgetProc;
    wc.hInstance = GetModuleHandleW(nullptr);
    wc.lpszClassName = widgetClass;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    RegisterClassW(&wc);
    return CreateWindowExW(WS_EX_LAYERED | WS_EX_NOACTIVATE, widgetClass, L"QuotaBar", WS_CHILD,
                           0, 0, 1, 1, bar, nullptr, wc.hInstance, owner);
}

HFONT labelFont(HDC dc, UINT dpi) {
    auto makeFont = [dpi](int size, const wchar_t* face) {
        return CreateFontW(-MulDiv(size, dpi, 96), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                           OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, face);
    };
    constexpr auto preferred = L"Segoe UI Variable Text";
    HFONT font = makeFont(13, preferred);
    if (font) {
        auto previous = SelectObject(dc, font);
        wchar_t actual[LF_FACESIZE]{};
        GetTextFaceW(dc, LF_FACESIZE, actual);
        SelectObject(dc, previous);
        if (!_wcsicmp(actual, preferred)) return font;
        DeleteObject(font);
    }
    return makeFont(12, L"Segoe UI");
}

// GDI supplies glyph coverage; a premultiplied DIB keeps the space around it transparent.
int render(HWND window, const indicator::Label& label, std::wstring& text, int budget, int height, UINT dpi, bool dim, bool light) {
    auto px = [dpi](int n) { return MulDiv(n, dpi, 96); };
    HDC dc = CreateCompatibleDC(nullptr);
    HFONT font = labelFont(dc, dpi);
    auto oldFont = SelectObject(dc, font);
    SIZE extent{};
    const int icon = label.icon ? std::min(px(16), height) : 0;
    const int textLeft = px(2) + (icon ? icon + px(5) : 0);
    text = label.full;
    GetTextExtentPoint32W(dc, text.data(), static_cast<int>(text.size()), &extent);
    if (textLeft + extent.cx + px(2) > budget && !label.compact.empty()) {
        text = label.compact;
        GetTextExtentPoint32W(dc, text.data(), static_cast<int>(text.size()), &extent);
    }
    const int width = textLeft + extent.cx + px(2);
    BITMAPINFO info{};
    info.bmiHeader = {sizeof(BITMAPINFOHEADER), width, -height, 1, 32, BI_RGB};
    void* bits = nullptr;
    HBITMAP bitmap = CreateDIBSection(dc, &info, DIB_RGB_COLORS, &bits, nullptr, 0);
    if (!bitmap) { SelectObject(dc, oldFont); DeleteObject(font); DeleteDC(dc); return 0; }
    auto oldBitmap = SelectObject(dc, bitmap);
    PatBlt(dc, 0, 0, width, height, light ? WHITENESS : BLACKNESS);
    SetTextColor(dc, light ? RGB(0, 0, 0) : RGB(255, 255, 255));
    SetBkMode(dc, TRANSPARENT);
    TextOutW(dc, textLeft, (height - extent.cy) / 2, text.data(), static_cast<int>(text.size()));
    GdiFlush();
    auto pixels = static_cast<std::uint32_t*>(bits);
    const int top = (height - icon) / 2;
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            auto& pixel = pixels[y * width + x];
            // Average ClearType's three subpixels into the same grayscale mask as BatteryHub.
            const unsigned gray = ((pixel & 255) + ((pixel >> 8) & 255) + ((pixel >> 16) & 255)) / 3;
            unsigned alpha = light ? 255 - gray : gray;
            if (y >= top && y < top + icon && x >= px(2) && x < px(2) + icon)
                alpha = logo[(y - top) * 48 / icon][(x - px(2)) * 48 / icon];
            // A nearly transparent backing makes the spaces between glyphs clickable.
            pixel = (std::max(3u, alpha) << 24) | (light ? 0 : alpha * 0x010101u);
        }
    }
    SIZE size{width, height};
    POINT source{};
    BLENDFUNCTION blend{AC_SRC_OVER, 0, static_cast<BYTE>(dim ? 120 : 255), AC_SRC_ALPHA};
    const BOOL ok = UpdateLayeredWindow(window, nullptr, nullptr, &size, dc, &source, 0, &blend, ULW_ALPHA);
    SelectObject(dc, oldBitmap);
    SelectObject(dc, oldFont);
    DeleteObject(bitmap);
    DeleteObject(font);
    DeleteDC(dc);
    return ok ? width : 0;
}
}

void TaskbarWidget::update(HWND bar, HWND controller, const indicator::Label& label, bool dim) {
    HWND tray = FindWindowExW(bar, nullptr, L"TrayNotifyWnd", nullptr);
    if (!IsWindow(window_) || GetParent(window_) != bar) {
        window_ = attach(bar, controller);
        width_ = 0;
    }
    if (!window_) return;
    TOOLINFOW tool{sizeof tool};
    tool.uFlags = TTF_IDISHWND | TTF_SUBCLASS;
    tool.hwnd = window_; tool.uId = reinterpret_cast<UINT_PTR>(window_);
    if (!IsWindow(tooltip_)) {
        tooltipText_ = label.tooltip;
        tooltip_ = CreateWindowExW(WS_EX_TOPMOST | WS_EX_NOACTIVATE, TOOLTIPS_CLASSW, nullptr,
            WS_POPUP | TTS_ALWAYSTIP | TTS_NOPREFIX,0,0,0,0,window_,nullptr,GetModuleHandleW(nullptr),nullptr);
        tool.lpszText = tooltipText_.data();
        SendMessageW(tooltip_, TTM_ADDTOOLW, 0, reinterpret_cast<LPARAM>(&tool));
        SendMessageW(tooltip_, TTM_SETMAXTIPWIDTH, 0, MulDiv(420,GetDpiForWindow(bar),96));
    } else if (tooltipText_ != label.tooltip) {
        tooltipText_ = label.tooltip; tool.lpszText = tooltipText_.data();
        SendMessageW(tooltip_, TTM_UPDATETIPTEXTW, 0, reinterpret_cast<LPARAM>(&tool));
    }
    HWND battery = FindWindowExW(bar, nullptr, L"WirelessBatteryWidget", nullptr);
    RECT anchor{}, bounds{};
    HWND reference = battery && IsWindowVisible(battery) ? battery : tray;
    if (reference) GetWindowRect(reference, &anchor);
    else {
        // Some secondary taskbars have no separate clock window; reserve space at the right edge.
        GetWindowRect(bar, &anchor);
        anchor.left = anchor.right - MulDiv(125, GetDpiForWindow(bar), 96);
    }
    GetClientRect(bar, &bounds);
    const auto dpi = GetDpiForWindow(bar);
    bool light = settings::lightTaskbar();
    POINT pos{anchor.left, anchor.top};
    ScreenToClient(bar, &pos);
    // Reserve most of the panel for application buttons; account for each monitor's anchor and DPI.
    int budget = std::min(pos.x - MulDiv(8, dpi, 96), bounds.right / 6L);
    if (!width_ || label.full != previousLabel_ || label.compact != previousCompact_ || label.icon != icon_ || budget != budget_ ||
        dim != dim_ || light != light_ || dpi != dpi_ || bounds.bottom != height_) {
        width_ = render(window_, label, displayed_, budget, bounds.bottom, dpi, dim, light);
        previousLabel_ = label.full; previousCompact_ = label.compact; icon_ = label.icon; budget_ = budget;
        dim_ = dim; light_ = light; dpi_ = dpi; height_ = bounds.bottom;
    }
    const int left = pos.x - width_ - MulDiv(8, dpi, 96);
    RECT current{};
    GetWindowRect(window_, &current);
    MapWindowPoints(HWND_DESKTOP, bar, reinterpret_cast<POINT*>(&current), 2);
    if (!IsWindowVisible(window_) || current.left != left || current.top != 0 ||
        current.right - current.left != width_ || current.bottom - current.top != height_)
        SetWindowPos(window_, HWND_TOP, left, 0, width_, height_, SWP_NOACTIVATE | SWP_SHOWWINDOW);
}

void TaskbarWidget::close() {
    if (IsWindow(tooltip_)) DestroyWindow(tooltip_);
    if (IsWindow(window_)) DestroyWindow(window_);
}
