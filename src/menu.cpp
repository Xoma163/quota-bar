#include "menu.h"
#include "menu_hints.h"
#include "account_label.h"
#include "account.h"

namespace menu {
int show(HWND owner, const State& s) {
    auto tr = [&s](auto ru, auto en) { return s.russian ? ru : en; };
    HMENU root = CreatePopupMenu();
    auto add = [root](UINT id, const std::wstring& text, UINT flags = 0) {
        AppendMenuW(root, MF_STRING | flags, id, text.c_str());
    };
    std::wstring label;
    if (s.demo) label = L"DEMO";
    else if(s.commandMode && s.limits.email.empty() && !s.privacy) label=tr(L"Источник: команда",L"Source: command");
    else {
        const auto email = s.commandMode ? (s.privacy ? "user@example.com" : s.limits.email) :
            identity::menuAccount(account::activeProvider().name,s.signedIn,s.privacy,s.russian,s.limits.email);
        int n = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, email.c_str(), -1, nullptr, 0);
        if (n) {
            label.resize(n);
            MultiByteToWideChar(CP_UTF8, 0, email.c_str(), -1, label.data(), n);
            label.pop_back();
            for (size_t i = 0; (i = label.find(L'&', i)) != label.npos; i += 2) label.insert(i, 1, L'&');
        }
    }
    add(Account, label, MF_GRAYED);
    add(Label, s.trayLabel, MF_GRAYED);
    add(Status, s.status, MF_GRAYED);
    AppendMenuW(root, MF_SEPARATOR, 0, nullptr);
    add(Refresh, tr(L"Обновить сейчас", L"Refresh now"), s.busy || (!s.signedIn && !s.demo && !s.commandMode) ? MF_GRAYED : 0);
    if (s.signedIn || s.commandMode) {
    AppendMenuW(root, MF_SEPARATOR, 0, nullptr);
    std::string_view heading=account::activeProvider().menuHeading;
    add(0,std::wstring(heading.begin(),heading.end()),MF_GRAYED);
    if (s.limits.resetCredits == 0) add(ResetList, tr(L"Доступно сбросов: 0", L"Available resets: 0"), MF_GRAYED);
    else if (s.limits.resetCredits) {
        HMENU resets = CreatePopupMenu();
        const auto& dates = s.limits.resetExpiries;
        if (dates) for (const auto& expiry : *dates) {
            wchar_t date[48]{};
            std::tm local{};
            if (expiry && localtime_s(&local, &*expiry) == 0)
                std::wcsftime(date, 48, s.russian ? L"%d.%m.%Y %H:%M" : L"%Y-%m-%d %H:%M", &local);
            std::wstring text = *date ? tr(L"До ", L"Expires ") + std::wstring(date) : tr(L"Срок не указан", L"No expiry specified");
            AppendMenuW(resets, MF_GRAYED, ResetDate, text.c_str());
        }
        if (!dates || dates->size() < static_cast<size_t>(*s.limits.resetCredits))
            AppendMenuW(resets, MF_GRAYED, ResetList, tr(L"Не все сроки доступны", L"Expiry details unavailable for some resets"));
        auto title = tr(L"Доступно сбросов: ", L"Available resets: ") + std::to_wstring(*s.limits.resetCredits);
        MENUITEMINFOW item{sizeof item};
        item.fMask = MIIM_STRING | MIIM_SUBMENU | MIIM_DATA;
        item.dwTypeData = title.data(); item.hSubMenu = resets; item.dwItemData = ResetList;
        InsertMenuItemW(root, GetMenuItemCount(root), TRUE, &item);
    }
    if(!s.commandMode) add(Usage, tr(L"Открыть Usage", L"Open Usage"));
    }
    AppendMenuW(root, MF_SEPARATOR, 0, nullptr);
    add(Settings, tr(L"Настройки…", L"Settings…"));
    AppendMenuW(root, MF_SEPARATOR, 0, nullptr);
    add(Quit, tr(L"Выход", L"Exit"));
    POINT point{};
    GetCursorPos(&point);
    SetForegroundWindow(owner);
    int result = trackWithHints(owner, root, point, s);
    DestroyMenu(root);
    return result;
}
}
