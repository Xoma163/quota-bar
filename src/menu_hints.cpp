#include "menu_hints.h"
#include <commctrl.h>
#include <algorithm>

namespace menu {
namespace {
std::wstring hint(UINT id, const State& s) {
    auto tr = [&s](auto ru, auto en) { return s.russian ? ru : en; };
    if (s.busy && (id == Refresh || id == Login || id == Logout))
        return tr(L"Дождитесь завершения текущей операции.", L"Wait for the current operation to finish.");
    switch (id) {
    case Settings: return tr(L"Открыть настройки виджета и аккаунта.", L"Open widget and account settings.");
    case AppearanceGroup: return tr(L"Лимиты, формат и размещение на панели задач.", L"Choose the displayed limits, format and taskbar placement.");
    case BehaviorGroup: return tr(L"Обновление лимитов, уведомления, язык и автозапуск.", L"Configure usage checks, alerts, language and startup.");
    case StyleList: case WithTimer: case OnlyPercent: case OnlyTime: case WithDate:
        return tr(L"Выберите формат надписи на панели задач.", L"Choose the taskbar label format.");
    case Both: return tr(L"Показывать пятичасовой и недельный лимиты рядом.", L"Show the five-hour and weekly windows side by side.");
    case ShowIcon: return tr(L"Показать или скрыть значок перед текстом.", L"Show or hide the icon before the label.");
    case IntervalList: return tr(L"Интервал между запросами лимитов. На отсчёт времени не влияет.", L"Time between quota requests. The countdown runs independently.");
    case MonitorList: case AllDisplays: return tr(L"Выберите одну панель задач или все сразу.", L"Choose one taskbar or all taskbars.");
    case Build: return tr(L"Номер сборки GitHub Actions, если он доступен.", L"GitHub Actions build number, when available.");
    case Updates: return tr(L"Проверить последний релиз на GitHub без автоматической установки.", L"Check the latest GitHub release without installing anything.");
    case OpenGitHub: return tr(L"Открыть репозиторий QuotaBar в браузере.", L"Open the QuotaBar repository in your browser.");
    case LanguageList: case SystemLanguage: case RussianLanguage: case EnglishLanguage:
        return tr(L"Язык меню и индикатора. Перезапуск не требуется.", L"Menu and indicator language. No restart required.");
    case Account: return s.demo ? tr(L"Демонстрационные данные, без входа.", L"Demo data; no account is connected.") :
        s.signedIn ? tr(L"Аккаунт, для которого показаны лимиты.", L"The account whose limits are displayed.") : tr(L"Вход в аккаунт не выполнен.", L"No account is signed in.");
    case Label: return tr(L"Остаток выбранного лимита и время до сброса.", L"Remaining quota and time until the selected limit resets.");
    case Status: return tr(L"Местное время последнего успешного обновления.", L"Local time of the last successful update.");
    case Refresh: return !s.demo && !s.signedIn ? tr(L"Для обновления нужен вход в аккаунт.", L"Sign in to refresh your usage.") : tr(L"Проверить лимиты, не дожидаясь автообновления.", L"Check usage without waiting for the next refresh.");
    case Login: return s.signedIn ? tr(L"Вы уже вошли. Для смены аккаунта сначала выйдите.", L"Already signed in. Sign out first to switch accounts.") : tr(L"Получить одноразовый код для входа через браузер.", L"Get a one-time code to sign in with your browser.");
    case Logout: return s.signedIn ? tr(L"Запросить отзыв токена и удалить его с устройства.", L"Request token revocation and remove the local credential.") : tr(L"Вы ещё не вошли в аккаунт.", L"You are not signed in.");
    case Usage: return tr(L"Открыть лимиты ChatGPT в браузере.", L"View your ChatGPT usage limits in your browser.");
    case Startup: return tr(L"Запускать виджет при входе в систему.", L"Launch the widget when you sign in to your computer.");
    case Quit: return tr(L"Закрыть виджет, не выходя из аккаунта.", L"Close the widget without signing out.");
    case ResetList: return tr(L"Сроки действия доступных сбросов, ближайшие сверху.", L"Available reset credits, earliest expiry first.");
    case ResetDate: return tr(L"Срок указан по местному времени. Сброс не расходуется.", L"Expiry uses local time. No reset is spent here.");
    case WindowList: case Weekly: case FiveHour: return tr(L"Выбрать лимит для индикатора на панели.", L"Choose which limit the taskbar displays.");
    case AlertList: return tr(L"Выбрать порог уведомления для текущего лимита.", L"Choose a notification threshold for the displayed limit.");
    case Off: return tr(L"Не показывать уведомления о низком остатке.", L"Do not show low-quota notifications.");
    case Threshold: return tr(L"Уведомить, когда остаток достигнет нуля.", L"Notify when no quota remains.");
    default:
        if (id > Threshold && id <= Threshold + 100)
            return tr(L"Уведомить, когда остаток меньше ", L"Notify when remaining quota falls below ") + std::to_wstring(id - Threshold) + L"%.";
        return {};
    }
}

// A tracking tooltip works inside TrackPopupMenuEx's modal loop, including disabled rows.
class HoverTip {
public:
    HoverTip(HWND owner, const State& state) : owner_(owner), state_(state) {
        window_ = CreateWindowExW(WS_EX_TOPMOST | WS_EX_NOACTIVATE | WS_EX_TRANSPARENT, TOOLTIPS_CLASSW, nullptr,
            WS_POPUP | TTS_ALWAYSTIP | TTS_NOPREFIX, 0, 0, 0, 0, owner, nullptr, GetModuleHandleW(nullptr), nullptr);
        if (!window_) return;
        tool_.cbSize = sizeof tool_;
        tool_.hwnd = owner;
        tool_.uId = 1;
        tool_.uFlags = TTF_TRACK | TTF_ABSOLUTE | TTF_TRANSPARENT;
        tool_.lpszText = const_cast<wchar_t*>(L" ");
        SendMessageW(window_, TTM_ADDTOOLW, 0, reinterpret_cast<LPARAM>(&tool_));
        SendMessageW(window_, TTM_SETMAXTIPWIDTH, 0, MulDiv(300, GetDpiForWindow(owner), 96));
        if (SetPropW(owner, property, this)) SetTimer(owner, timerId, 80, onTimer);
    }
    ~HoverTip() {
        KillTimer(owner_, timerId);
        RemovePropW(owner_, property);
        if (window_) DestroyWindow(window_);
    }

private:
    void showBesideMenu(HWND popup, POINT cursor) {
        HMONITOR monitor = MonitorFromWindow(popup, MONITOR_DEFAULTTONEAREST);
        MONITORINFO info{sizeof info};
        RECT menus{};
        if (!GetMonitorInfoW(monitor, &info) || !GetWindowRect(popup, &menus)) return;
        // Keep the tooltip clear of the parent menu as well as any open submenu.
        EnumThreadWindows(GetCurrentThreadId(), [](HWND w, LPARAM param) -> BOOL {
            auto& rect = *reinterpret_cast<RECT*>(param);
            if (IsWindowVisible(w) && GetClassLongPtrW(w, GCW_ATOM) == 32768) {
                RECT r{};
                if (GetWindowRect(w, &r)) UnionRect(&rect, &rect, &r);
            }
            return TRUE;
        }, reinterpret_cast<LPARAM>(&menus));
        const auto dpi = GetDpiForWindow(popup);
        const LONG gap = MulDiv(6, dpi, 96);
        RECT work = info.rcWork;
        InflateRect(&work, -gap, -gap);
        RECT slots[]{ {menus.right + gap, work.top, work.right, work.bottom},
                      {work.left, work.top, menus.left - gap, work.bottom},
                      {work.left, menus.bottom + gap, work.right, work.bottom},
                      {work.left, work.top, work.right, menus.top - gap} };
        if (slots[1].right - slots[1].left > slots[0].right - slots[0].left) std::swap(slots[0], slots[1]);
        for (const auto& slot : slots) {
            RECT area{};
            if (!IntersectRect(&area, &work, &slot)) continue;
            const LONG width = area.right - area.left, height = area.bottom - area.top;
            const LONG wrap = std::min<LONG>(MulDiv(300, dpi, 96), width - 2 * gap);
            if (wrap < MulDiv(60, dpi, 96)) continue;
            SendMessageW(window_, TTM_SETMAXTIPWIDTH, 0, wrap);
            auto size = SendMessageW(window_, TTM_GETBUBBLESIZE, 0, reinterpret_cast<LPARAM>(&tool_));
            LONG w = LOWORD(size), h = HIWORD(size);
            if (!w || !h || w > width || h > height) continue;
            LONG x = std::clamp(cursor.x, area.left, area.right - w);
            LONG y = std::clamp(cursor.y, area.top, area.bottom - h);
            SendMessageW(window_, TTM_TRACKPOSITION, 0, MAKELPARAM(x, y));
            SendMessageW(window_, TTM_TRACKACTIVATE, TRUE, reinterpret_cast<LPARAM>(&tool_));
            // Theme borders and per-monitor DPI can change the native window's final size.
            RECT actual{};
            if (GetWindowRect(window_, &actual)) {
                w = actual.right - actual.left; h = actual.bottom - actual.top;
                if (w <= width && h <= height) {
                    SetWindowPos(window_, HWND_TOPMOST, std::clamp(x, area.left, area.right - w),
                                 std::clamp(y, area.top, area.bottom - h), 0, 0, SWP_NOACTIVATE | SWP_NOSIZE);
                    return;
                }
            }
            SendMessageW(window_, TTM_TRACKACTIVATE, FALSE, reinterpret_cast<LPARAM>(&tool_));
        }
    }
    static constexpr auto property = L"QuotaBar.MenuHoverTip";
    static constexpr UINT_PTR timerId = 317;
    static void CALLBACK onTimer(HWND owner, UINT, UINT_PTR, DWORD) {
        if (auto self = static_cast<HoverTip*>(GetPropW(owner, property))) self->update();
    }
    void update() {
        POINT pt{};
        GetCursorPos(&pt);
        HWND popup = WindowFromPoint(pt);
        MENUBARINFO bar{sizeof bar};
        int row = -1;
        if (GetWindowThreadProcessId(popup, nullptr) == GetCurrentThreadId() &&
            GetClassLongPtrW(popup, GCW_ATOM) == 32768 && GetMenuBarInfo(popup, OBJID_CLIENT, 0, &bar))
            row = MenuItemFromPoint(nullptr, bar.hMenu, pt);
        if (bar.hMenu != menu_ || row != row_) {
            SendMessageW(window_, TTM_TRACKACTIVATE, FALSE, reinterpret_cast<LPARAM>(&tool_));
            menu_ = bar.hMenu; row_ = row; since_ = GetTickCount64(); shown_ = false;
        }
        if (row < 0 || shown_ || GetTickCount64() - since_ < 550) return;
        shown_ = true;
        MENUITEMINFOW item{sizeof item};
        item.fMask = MIIM_ID | MIIM_FTYPE | MIIM_DATA;
        if (!GetMenuItemInfoW(menu_, row, TRUE, &item) || (item.fType & MFT_SEPARATOR)) return;
        text_ = hint(item.dwItemData ? static_cast<UINT>(item.dwItemData) : item.wID, state_);
        if (text_.empty()) return;
        tool_.lpszText = text_.data();
        SendMessageW(window_, TTM_UPDATETIPTEXTW, 0, reinterpret_cast<LPARAM>(&tool_));
        showBesideMenu(popup, pt);
    }
    HWND owner_, window_{};
    const State& state_;
    TOOLINFOW tool_{};
    HMENU menu_{};
    int row_ = -1;
    ULONGLONG since_{};
    bool shown_{};
    std::wstring text_;
};
}

int trackWithHints(HWND owner, HMENU root, POINT anchor, const State& state) {
    HoverTip tip(owner, state);
    return TrackPopupMenuEx(root, TPM_RETURNCMD | TPM_RIGHTBUTTON, anchor.x, anchor.y, owner, nullptr);
}
}
