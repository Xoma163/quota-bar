#include "preferences.h"
#include "preferences_ids.h"
#include "poll_interval.h"
#include "route_win.h"
#include <thread>
#include "settings.h"
#include "release.h"
#include "settings_schema.h"
#include <utility>
#include <commctrl.h>
#include <uxtheme.h>
#include <dwmapi.h>

namespace {
using Choice = std::pair<int, std::wstring>;
constexpr UINT routeResult = WM_APP + 71;
LRESULT CALLBACK addressKeys(HWND w, UINT msg, WPARAM wp, LPARAM lp, UINT_PTR id, DWORD_PTR) {
    if (msg == WM_KEYDOWN && (wp == 'A' || wp == 'V') && (GetKeyState(VK_CONTROL) < 0) &&
        GetKeyState(VK_SHIFT) >= 0 && GetKeyState(VK_MENU) >= 0) {
        if (wp == 'A') SendMessageW(w, EM_SETSEL, 0, -1);
        else SendMessageW(w, WM_PASTE, 0, 0);
        return 0;
    }
    if (msg == WM_CHAR && (wp == 0x01 || wp == 0x16) &&
        GetKeyState(VK_SHIFT) >= 0 && GetKeyState(VK_MENU) >= 0) return 0;
    if (msg == WM_NCDESTROY) RemoveWindowSubclass(w, addressKeys, id);
    return DefSubclassProc(w, msg, wp, lp);
}
const wchar_t* routeText(HWND w, const wchar_t* ru, const wchar_t* en) {
    return GetPropW(w,L"QuotaBar.Russian") ? ru : en;
}
void invalidAddress(HWND w) {
    MessageBoxW(w,routeText(w,L"Неверный адрес API-сервера. Укажите адрес с https:// и используйте только символы ASCII.",
                              L"Invalid API server address. Use an https:// URL with ASCII characters only."),L"QuotaBar",MB_ICONWARNING);
}
constexpr COLORREF darkBg=RGB(32,32,32), darkControl=RGB(48,48,48), darkText=RGB(242,242,242);
// Keep native hit testing, keyboard handling and accessibility. Only replace the
// dark paint for classic controls without a complete Windows dark visual style.
enum DarkPart { Group, Tabs, Combo };
LRESULT CALLBACK paintDark(HWND w,UINT msg,WPARAM wp,LPARAM lp,UINT_PTR id,DWORD_PTR part) {
    if(msg==WM_NCDESTROY) RemoveWindowSubclass(w,paintDark,id);
    if((msg!=WM_PAINT && msg!=WM_PRINTCLIENT) || !GetPropW(GetParent(w),L"QuotaBar.Dark"))
        return DefSubclassProc(w,msg,wp,lp);
    PAINTSTRUCT ps{}; HDC dc=msg==WM_PAINT ? BeginPaint(w,&ps) : reinterpret_cast<HDC>(wp);
    int saved=SaveDC(dc); RECT r{}; GetClientRect(w,&r);
    SelectObject(dc,reinterpret_cast<HFONT>(SendMessageW(w,WM_GETFONT,0,0)));
    SetTextColor(dc,IsWindowEnabled(w)?darkText:RGB(165,165,165)); SetBkMode(dc,TRANSPARENT);
    auto fill=[&](RECT rect,COLORREF color){SetDCBrushColor(dc,color);FillRect(dc,&rect,(HBRUSH)GetStockObject(DC_BRUSH));};
    auto frame=[&](RECT rect){SetDCBrushColor(dc,RGB(108,108,108));FrameRect(dc,&rect,(HBRUSH)GetStockObject(DC_BRUSH));};
    auto px=[&](int n){return MulDiv(n,GetDpiForWindow(w),96);};
    wchar_t text[512]{};
    if(part==Group) {
        GetWindowTextW(w,text,512); SIZE size{}; GetTextExtentPoint32W(dc,text,lstrlenW(text),&size);
        fill(RECT{0,0,r.right,size.cy},darkBg);
        r.top=size.cy/2; frame(r); RECT title{px(6),0,px(12)+size.cx,size.cy}; fill(title,darkBg);
        title.left+=px(3); DrawTextW(dc,text,-1,&title,DT_SINGLELINE|DT_NOPREFIX);
    } else if(part==Tabs) {
        fill(r,darkBg);
        for(int i=0;i<TabCtrl_GetItemCount(w);++i){RECT item{}; TabCtrl_GetItemRect(w,i,&item);
            TCITEMW t{};t.mask=TCIF_TEXT;t.pszText=text;t.cchTextMax=512;SendMessageW(w,TCM_GETITEMW,i,(LPARAM)&t);
            bool selected=i==TabCtrl_GetCurSel(w);fill(item,selected?RGB(65,65,65):darkControl);
            DrawTextW(dc,text,-1,&item,DT_CENTER|DT_VCENTER|DT_SINGLELINE|DT_NOPREFIX);
            if(selected){RECT line=item;line.top=line.bottom-px(2);fill(line,RGB(96,205,255));}
            if(GetFocus()==w && TabCtrl_GetCurFocus(w)==i) DrawFocusRect(dc,&item);
        }
    } else {
        fill(r,darkControl); frame(r); RECT label=r; label.left+=px(4);label.right-=px(17);
        GetWindowTextW(w,text,512); DrawTextW(dc,text,-1,&label,DT_SINGLELINE|DT_VCENTER|DT_END_ELLIPSIS|DT_NOPREFIX);
        int x=r.right-px(10),y=r.bottom/2; SelectObject(dc,GetStockObject(DC_PEN));SetDCPenColor(dc,darkText);
        MoveToEx(dc,x-px(3),y-px(1),nullptr);LineTo(dc,x,y+px(2));LineTo(dc,x+px(4),y-px(2));
        if(GetFocus()==w){InflateRect(&r,-2,-2);DrawFocusRect(dc,&r);}
    }
    RestoreDC(dc,saved); if(msg==WM_PAINT) EndPaint(w,&ps); return 0;
}
bool darkTheme(int mode) {
    HIGHCONTRASTW hc{sizeof hc};
    if(SystemParametersInfoW(SPI_GETHIGHCONTRAST,sizeof hc,&hc,0) && (hc.dwFlags&HCF_HIGHCONTRASTON)) return false;
    if(mode!=0) return mode==1;
    DWORD light=1, size=sizeof light;
    RegGetValueW(HKEY_CURRENT_USER,L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",L"AppsUseLightTheme",RRF_RT_REG_DWORD,nullptr,&light,&size);
    return light==0;
}
void applyTheme(HWND w,int mode) {
    BOOL dark=darkTheme(mode);
    if(!!GetPropW(w,L"QuotaBar.Dark")==!!dark) return;
    if(dark) SetPropW(w,L"QuotaBar.Dark",reinterpret_cast<HANDLE>(1)); else RemovePropW(w,L"QuotaBar.Dark");
    DwmSetWindowAttribute(w,20,&dark,sizeof dark);
    EnumChildWindows(w,[](HWND child,LPARAM value)->BOOL {
        SetWindowTheme(child,value ? L"DarkMode_Explorer" : nullptr,nullptr);
        wchar_t cls[64]{}; GetClassNameW(child,cls,64);
        int part=-1;
        if(!lstrcmpiW(cls,WC_TABCONTROLW)) part=Tabs;
        else if(!lstrcmpiW(cls,L"ComboBox")) part=Combo;
        else if(!lstrcmpiW(cls,L"Button") && (GetWindowLongPtrW(child,GWL_STYLE)&BS_TYPEMASK)==BS_GROUPBOX) part=Group;
        if(part>=0){if(value) SetWindowSubclass(child,paintDark,1,part);else RemoveWindowSubclass(child,paintDark,1);}
        return TRUE;
    },dark);
    RedrawWindow(w,nullptr,nullptr,RDW_INVALIDATE|RDW_ERASE|RDW_ALLCHILDREN);
}
void selectPage(HWND window, int page) {
    static constexpr std::pair<int,int> items[]{
#include "settings_visibility.inc"
    };
    for (auto [tab,id]:items) ShowWindow(GetDlgItem(window,id), tab==page ? SW_SHOWNA : SW_HIDE);
    RedrawWindow(window,nullptr,nullptr,RDW_INVALIDATE|RDW_ERASE|RDW_ALLCHILDREN);
}
std::wstring wideText(const char* utf8) {
    int n = MultiByteToWideChar(CP_UTF8, 0, utf8, -1, nullptr, 0);
    std::wstring result(n, 0);
    MultiByteToWideChar(CP_UTF8, 0, utf8, -1, result.data(), n);
    result.pop_back();
    return result;
}
void text(HWND w, const std::wstring& value) {
    std::wstring current(GetWindowTextLengthW(w) + 1, 0);
    current.resize(GetWindowTextW(w, current.data(), static_cast<int>(current.size())));
    if (current != value) SetWindowTextW(w, value.c_str());
}
// Preserve keyboard focus and open dropdowns during periodic state updates.
void choices(HWND box, const std::vector<Choice>& values, int selected) {
    if (SendMessageW(box, CB_GETDROPPEDSTATE, 0, 0)) return;
    bool same = SendMessageW(box, CB_GETCOUNT, 0, 0) == static_cast<LRESULT>(values.size());
    for (size_t i = 0; same && i < values.size(); ++i) {
        auto len = SendMessageW(box, CB_GETLBTEXTLEN, i, 0);
        std::wstring label(len + 1, 0);
        SendMessageW(box, CB_GETLBTEXT, i, reinterpret_cast<LPARAM>(label.data()));
        label.resize(len);
        same = label == values[i].second && SendMessageW(box, CB_GETITEMDATA, i, 0) == values[i].first;
    }
    if (!same) {
        SendMessageW(box, CB_RESETCONTENT, 0, 0);
        for (const auto& [id, label] : values) {
            auto index = SendMessageW(box, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(label.c_str()));
            SendMessageW(box, CB_SETITEMDATA, index, id);
        }
    }
    for (size_t i = 0; i < values.size(); ++i) if (values[i].first == selected) {
        if (SendMessageW(box, CB_GETCURSEL, 0, 0) != static_cast<LRESULT>(i)) SendMessageW(box, CB_SETCURSEL, i, 0);
        break;
    }
}
}

bool Preferences::show(HWND owner) {
    INITCOMMONCONTROLSEX controls{sizeof controls, ICC_TAB_CLASSES};
    InitCommonControlsEx(&controls);
    if (!window_) window_ = CreateDialogParamW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(IDD_SETTINGS), owner, procedure,
                                               reinterpret_cast<LPARAM>(this));
    if (!window_) return false;
    ShowWindow(window_, SW_SHOWNORMAL);
    SetForegroundWindow(window_);
    return true;
}

void Preferences::applyMenuTheme() {
    // Ordinal 135 takes a different argument on Windows 10 1809.
    using Version=LONG(WINAPI*)(OSVERSIONINFOW*);
    static auto version=reinterpret_cast<Version>(GetProcAddress(GetModuleHandleW(L"ntdll.dll"),"RtlGetVersion"));
    OSVERSIONINFOW os{sizeof os};
    if(!version || version(&os)!=0 || os.dwBuildNumber<18362) return;
    static HMODULE theme=GetModuleHandleW(L"uxtheme.dll");
    using SetMode=int(WINAPI*)(int); using Flush=void(WINAPI*)();
    static auto set=reinterpret_cast<SetMode>(GetProcAddress(theme,MAKEINTRESOURCEA(135)));
    static auto flush=reinterpret_cast<Flush>(GetProcAddress(theme,MAKEINTRESOURCEA(136)));
    if(!set || !flush) return;
    int mode=darkTheme(settings::read(L"theme",0)) ? 2 : 0;
    static int last=-1;
    if(mode!=last){set(mode);flush();last=mode;}
}

void Preferences::enableRoute(HWND w) {
    // Disable the inputs, not their captions: Win32 embosses disabled static text.
    for(int id : {IDC_ROUTE_ADDRESS,IDC_ROUTE_TEST})
        EnableWindow(GetDlgItem(w,id),server_!=Official && !testing_);
    InvalidateRect(GetDlgItem(w,IDC_ROUTE_ADDRESS_LABEL),nullptr,TRUE);
    EnableWindow(GetDlgItem(w,IDC_SERVER),!testing_);
    EnableWindow(GetDlgItem(w,IDC_ROUTE_SAVE),!busy_ && !testing_);
}

INT_PTR CALLBACK Preferences::procedure(HWND w, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == WM_INITDIALOG) {
        SetWindowLongPtrW(w, DWLP_USER, lp);
        SetWindowSubclass(GetDlgItem(w, IDC_ROUTE_ADDRESS), addressKeys, 1, 0);
        SendDlgItemMessageW(w,IDC_UNINSTALL,BM_SETSTYLE,BS_OWNERDRAW,FALSE);
        applyTheme(w,settings::read(L"theme",0));
        selectPage(w,0);
        const UINT dpi = GetDpiForWindow(w);
        for (int kind : {ICON_SMALL, ICON_BIG}) {
            const int size = GetSystemMetricsForDpi(kind == ICON_SMALL ? SM_CXSMICON : SM_CXICON, dpi);
            auto icon = LoadImageW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(IDI_QUOTABAR), IMAGE_ICON, size, size, LR_SHARED);
            SendMessageW(w, WM_SETICON, kind, reinterpret_cast<LPARAM>(icon));
        }
        return TRUE;
    }
    if (msg == WM_CLOSE || (msg == WM_COMMAND && LOWORD(wp) == IDCANCEL)) { DestroyWindow(w); return TRUE; }
    auto self = reinterpret_cast<Preferences*>(GetWindowLongPtrW(w, DWLP_USER));
    if (msg == WM_NCDESTROY && self) {
        self->window_ = nullptr;
        self->routeLoaded_ = self->testing_ = false;
    }
    if(msg == routeResult && self && self->testing_ && wp == self->testId_) {
        self->testing_=false;
        self->enableRoute(w);
        if(lp<0) invalidAddress(w);
        else MessageBoxW(w,lp ? routeText(w,L"Соединение установлено.",L"Connection succeeded.") : routeText(w,L"Не удалось установить соединение.",L"Connection failed."),L"QuotaBar",lp ? MB_ICONINFORMATION : MB_ICONWARNING);
        return TRUE;
    }
    if (msg == WM_NOTIFY) {
        const auto hdr = reinterpret_cast<NMHDR*>(lp);
        if (hdr->idFrom == IDC_TABS && hdr->code == TCN_SELCHANGE) {
            selectPage(w,TabCtrl_GetCurSel(hdr->hwndFrom)); return TRUE;
        }
    }
    if(GetPropW(w,L"QuotaBar.Dark") && (msg==WM_CTLCOLORDLG || msg==WM_CTLCOLORSTATIC || msg==WM_CTLCOLORBTN || msg==WM_CTLCOLORLISTBOX || msg==WM_CTLCOLOREDIT)) {
        const bool input=msg==WM_CTLCOLORLISTBOX || msg==WM_CTLCOLOREDIT;
        HDC dc=reinterpret_cast<HDC>(wp);
        SetDCBrushColor(dc,input?darkControl:darkBg); SetBkColor(dc,input?darkControl:darkBg); SetTextColor(dc,darkText);
        if(msg==WM_CTLCOLORSTATIC && self && (self->server_==Official || self->testing_)) {
            int id=GetDlgCtrlID(reinterpret_cast<HWND>(lp));
            if(id==IDC_ROUTE_ADDRESS_LABEL) SetTextColor(dc,RGB(176,176,176));
        }
        return reinterpret_cast<INT_PTR>(GetStockObject(DC_BRUSH));
    }
    if (msg==WM_DRAWITEM && wp==IDC_UNINSTALL) {
        auto item=reinterpret_cast<DRAWITEMSTRUCT*>(lp);
        auto dc=item->hDC; RECT r=item->rcItem;
        bool disabled=item->itemState & ODS_DISABLED, pressed=item->itemState & ODS_SELECTED;
        HIGHCONTRASTW hc{sizeof hc};
        bool system=disabled || (SystemParametersInfoW(SPI_GETHIGHCONTRAST,sizeof hc,&hc,0) && (hc.dwFlags&HCF_HIGHCONTRASTON));
        int saved=SaveDC(dc);
        if(system) DrawFrameControl(dc,&r,DFC_BUTTON,DFCS_BUTTONPUSH|(pressed?DFCS_PUSHED:0)|(disabled?DFCS_INACTIVE:0));
        else {
            SetDCBrushColor(dc,pressed?RGB(131,26,34):RGB(173,39,49));
            FillRect(dc,&r,(HBRUSH)GetStockObject(DC_BRUSH));
        }
        SetTextColor(dc,system?GetSysColor(disabled?COLOR_GRAYTEXT:COLOR_BTNTEXT):RGB(255,255,255));
        SetBkMode(dc,TRANSPARENT);
        SelectObject(dc,(HFONT)SendMessageW(item->hwndItem,WM_GETFONT,0,0));
        wchar_t caption[64]{}; GetWindowTextW(item->hwndItem,caption,64);
        DrawTextW(dc,caption,-1,&r,DT_CENTER|DT_VCENTER|DT_SINGLELINE|DT_NOPREFIX);
        if((item->itemState & ODS_FOCUS) && !(item->itemState & ODS_NOFOCUSRECT)){InflateRect(&r,-3,-3);DrawFocusRect(dc,&r);}
        RestoreDC(dc,saved);return TRUE;
    }
    if (msg != WM_COMMAND) return FALSE;
    int cmd = 0;
    if (HIWORD(wp) == CBN_SELCHANGE) {
        HWND box = reinterpret_cast<HWND>(lp);
        auto index = SendMessageW(box, CB_GETCURSEL, 0, 0);
        if(self && LOWORD(wp)==IDC_SERVER) {
            if(index!=CB_ERR) {
                self->server_=static_cast<Server>(SendMessageW(box,CB_GETITEMDATA,index,0));
                self->enableRoute(w);
            }
            return TRUE;
        }
        if(LOWORD(wp)==IDC_THEME && index!=CB_ERR) {
            int mode=static_cast<int>(SendMessageW(box,CB_GETITEMDATA,index,0));
            if (settings::write(L"theme",mode)) applyTheme(w,mode);
            else MessageBoxW(w,routeText(w,
                L"Не удалось сохранить тему. Проверьте права на запись файла .ini рядом с программой и выберите тему снова.",
                L"Could not save the theme. Check write permissions for the .ini file next to the app, then select the theme again."),L"QuotaBar",MB_ICONWARNING);
            return TRUE;
        }
        if (index != CB_ERR) cmd = static_cast<int>(SendMessageW(box, CB_GETITEMDATA, index, 0));
    } else if (HIWORD(wp) == BN_CLICKED) {
        switch (LOWORD(wp)) {
        case IDC_ROUTE_TEST:
        case IDC_ROUTE_SAVE: {
            const bool test=LOWORD(wp)==IDC_ROUTE_TEST;
            if(!self || !self->routeLoaded_ || self->testing_ || (test ? self->server_==Official : self->busy_)) return TRUE;
            if(!test && self->signedIn_) {
                MessageBoxW(w,routeText(w,L"Чтобы изменить сервер, сначала выйдите из аккаунта.",L"Sign out before changing the server."),L"QuotaBar",MB_ICONINFORMATION);
                return TRUE;
            }
            route::Config draft;
            if(self->server_!=Official) {
                draft.mode=self->server_==ApiOpenAI ? "api-openai" : "api";
                HWND edit=GetDlgItem(w,IDC_ROUTE_ADDRESS);
                std::wstring address(GetWindowTextLengthW(edit)+1,0);
                address.resize(GetWindowTextW(edit,address.data(),static_cast<int>(address.size())));
                for(wchar_t c : address) {
                    if(c>127) { invalidAddress(w); return TRUE; }
                    draft.address.push_back(static_cast<char>(c));
                }
                try { route::parse(draft); } catch(const std::exception&) { invalidAddress(w); return TRUE; }
            }
            if(test) {
                const auto id=++self->testId_;
                try {
                    std::thread([w,id,draft] {
                        LPARAM result=-1;
                        try { result=routewin::test(draft); } catch(const std::exception&) {}
                        PostMessageW(w,routeResult,id,result);
                    }).detach();
                    self->testing_=true;
                    self->enableRoute(w);
                } catch(const std::exception&) {
                    MessageBoxW(w,routeText(w,L"Не удалось начать проверку.",L"Could not start connection test."),L"QuotaBar",MB_ICONERROR);
                }
                return TRUE;
            }
            if(self->server_!=Official) {
                std::wstring warning=draft.mode=="api-openai"
                    ? routeText(w,L"Выбранный сервер получит ваш токен доступа OpenAI, но не токен обновления. Доверяйте только знакомому серверу. Нажмите ОК, чтобы продолжить.",
                                  L"The selected server will receive your OpenAI access token, but not your refresh token. Select OK only if you trust this server.")
                    : routeText(w,L"Выбранный сервер получит токены входа, которые он выдал. Нажмите ОК, только если вы доверяете этому серверу.",
                                  L"The selected server will receive the login tokens it issued. Select OK only if you trust this server.");
                warning+=L"\n\n"+wideText(draft.address.c_str());
                if(MessageBoxW(w,warning.c_str(),L"QuotaBar",MB_OKCANCEL|MB_DEFBUTTON2|MB_ICONWARNING)!=IDOK || self->window_!=w || self->busy_ || self->signedIn_) return TRUE;
            }
            try { routewin::save(draft); }
            catch(const std::exception&) { MessageBoxW(w,routeText(w,L"Не удалось сохранить настройки подключения.",L"Could not save connection settings."),L"QuotaBar",MB_ICONERROR); }
            return TRUE;
        }
        case IDC_SHOW_QUOTA_ICON: cmd = menu::ShowIcon; break;
        case IDC_STARTUP: cmd = menu::Startup; break;
        case IDC_RECOVER_WEEK: cmd = menu::RecoverWeek; break;
        case IDC_RECOVER_FIVE: cmd = menu::RecoverFive; break;
        case IDC_LOGIN: cmd = menu::Login; break;
        case IDC_LOGOUT: cmd = menu::Logout; break;
        case IDC_UPDATE: cmd = menu::Updates; break;
        case IDC_GITHUB: cmd = menu::OpenGitHub; break;
        case IDC_UNINSTALL: cmd = menu::Uninstall; break;
        }
    }
    if (cmd <= 0) return FALSE;
    SendMessageW(GetWindow(w, GW_OWNER), commandMessage, cmd, 0);
    return TRUE;
}

void Preferences::sync(const menu::State& s) {
    if (!window_) return;
    auto tr = [&](auto ru, auto en) { return s.russian ? ru : en; };
    auto ctl = [&](int id) { return GetDlgItem(window_, id); };
    auto set = [&](int id, const std::wstring& value) { text(ctl(id), value); };
    text(window_, wideText(s.russian ? schema::titleRu : schema::titleEn));
    HWND tabs = ctl(IDC_TABS);
    bool languageChanged=TabCtrl_GetItemCount(tabs)==0 || (GetPropW(window_,L"QuotaBar.Russian")!=nullptr)!=s.russian;
    if(languageChanged && s.russian) SetPropW(window_,L"QuotaBar.Russian",reinterpret_cast<HANDLE>(1));
    else if(languageChanged) RemovePropW(window_,L"QuotaBar.Russian");
    for (int i=0; languageChanged && i<static_cast<int>(std::size(schema::tabs)); ++i) {
        const auto& tab=schema::tabs[i]; auto title=wideText(s.russian ? tab.ru : tab.en);
        TCITEMW item{}; item.mask=TCIF_TEXT; item.pszText=title.data();
        SendMessageW(tabs,i<TabCtrl_GetItemCount(tabs) ? TCM_SETITEMW : TCM_INSERTITEMW,i,reinterpret_cast<LPARAM>(&item));
    }
    static constexpr std::pair<const char*,int> bindings[]{
#include "settings_bindings.inc"
    };
    static_assert(std::size(bindings) == std::size(schema::fields));
    for (size_t i = 0; i < std::size(bindings); ++i) {
        auto id = bindings[i].second;
        auto label = wideText(s.russian ? schema::fields[i].ru : schema::fields[i].en);
        if (id == IDC_PREVIEW) label += indicator::preview(s.limits, s.style, std::time(nullptr), s.russian);
        if (id == IDC_VERSION && release::current) label = L"QuotaBar · build-" + std::to_wstring(release::current);
        if (id == IDC_UPDATE && s.checkingRelease) label = tr(L"Проверка…", L"Checking…");
        if (id == IDC_ROUTE_ADDRESS) set(IDC_ROUTE_ADDRESS_LABEL,label);
        else if (id != IDC_EMAIL) set(id, label);
    }
    if(!routeLoaded_) {
        routeLoaded_=true;
        route::Config saved;
        try { saved=routewin::load(); } catch(const std::exception&) { invalidAddress(window_); }
        if(!window_) return;
        server_=saved.mode=="api-openai" ? ApiOpenAI : saved.mode=="api" ? Api : Official;
        set(IDC_ROUTE_ADDRESS,server_!=Official ? wideText(saved.address.c_str()) : L"");
    }
    choices(ctl(IDC_SERVER),{{Official,tr(L"Официальный",L"Official")},
                             {Api,tr(L"Свой API: вход через API",L"Custom API: API login")},
                             {ApiOpenAI,tr(L"Свой API: вход через OpenAI",L"Custom API: OpenAI login")}},server_);
    busy_=s.busy;
    signedIn_=s.signedIn && !s.demo;
    if(testing_) set(IDC_ROUTE_TEST,tr(L"Проверка…",L"Testing…"));
    enableRoute(window_);
    const auto& email = s.limits.email;
    int n = MultiByteToWideChar(CP_UTF8, 0, email.data(), static_cast<int>(email.size()), nullptr, 0);
    std::wstring wide(n, 0);
    if (n) MultiByteToWideChar(CP_UTF8, 0, email.data(), static_cast<int>(email.size()), wide.data(), n);
    set(IDC_EMAIL, s.demo ? L"DEMO" : !s.signedIn ? tr(L"Вход не выполнен", L"Not signed in") :
                   s.privacy ? L"example · user@example.com" : wide.empty() ? tr(L"Адрес недоступен", L"Email unavailable") : wide);
    EnableWindow(ctl(IDC_LOGIN), !s.demo && !s.busy && (!s.signedIn || s.needsLogin));
    EnableWindow(ctl(IDC_LOGOUT), !s.demo && !s.busy && s.signedIn);
    EnableWindow(ctl(IDC_UPDATE), !s.checkingRelease);
    EnableWindow(ctl(IDC_UNINSTALL), !s.demo && !s.busy && !s.checkingRelease);
    CheckDlgButton(window_, IDC_SHOW_QUOTA_ICON, s.style.icon ? BST_CHECKED : BST_UNCHECKED);
    CheckDlgButton(window_, IDC_STARTUP, settings::startsAtLogin() ? BST_CHECKED : BST_UNCHECKED);
    CheckDlgButton(window_, IDC_RECOVER_WEEK, s.recoverMask & 1 ? BST_CHECKED : BST_UNCHECKED);
    CheckDlgButton(window_, IDC_RECOVER_FIVE, s.recoverMask & 2 ? BST_CHECKED : BST_UNCHECKED);

    static constexpr std::pair<std::string_view,int> commands[]{
        {"weekly",menu::Weekly},{"five",menu::FiveHour},{"both",menu::Both},{"timer",menu::WithTimer},
        {"percent",menu::OnlyPercent},{"time",menu::OnlyTime},{"date",menu::WithDate},
        {"system",menu::SystemLanguage},{"ru",menu::RussianLanguage},{"en",menu::EnglishLanguage}};
    std::vector<Choice> limits, formats, languages;
    std::vector<Choice> themes;
    for(const auto& opt:schema::options) if(std::string_view(opt.key)=="THEME")
        themes.emplace_back(std::string_view(opt.value)=="dark" ? 1 : std::string_view(opt.value)=="light" ? 2 : 0,wideText(s.russian?opt.ru:opt.en));
    int theme=settings::read(L"theme",0);
    choices(ctl(IDC_THEME),themes,theme); applyTheme(window_,theme);
    for (const auto& opt : schema::options) for (const auto& [value,cmd] : commands) {
        if (value != opt.value) continue;
        std::string_view key = opt.key;
        if(key=="THEME") continue;
        if (key == "LIMIT" && ((cmd == menu::Weekly && !s.limits.weekly) || (cmd == menu::FiveHour && !s.limits.fiveHour) ||
            (cmd == menu::Both && (!s.limits.weekly || !s.limits.fiveHour)))) continue;
        auto& list = key == "LIMIT" ? limits : key == "FORMAT" ? formats : languages;
        list.emplace_back(cmd,wideText(s.russian ? opt.ru : opt.en));
    }
    if (limits.empty()) limits.emplace_back(0, tr(L"Нет данных", L"No data"));
    int limit = s.style.limits == indicator::Limits::Both ? menu::Both : s.style.limits == indicator::Limits::FiveHour ? menu::FiveHour : menu::Weekly;
    choices(ctl(IDC_LIMIT), limits, limits.size() == 1 ? limits.front().first : limit);
    EnableWindow(ctl(IDC_LIMIT), limits.size() > 1);
    choices(ctl(IDC_FORMAT), formats, menu::WithTimer + static_cast<int>(s.style.format));
    std::vector<Choice> displays{{menu::AllDisplays,tr(L"На всех мониторах", L"All monitors")}};
    bool connected = false;
    for (auto p : s.panels) {
        displays.emplace_back(menu::MonitorBase + p.number, tr(L"Монитор ", L"Monitor ") + std::to_wstring(p.number) + (p.primary ? tr(L" (основной)", L" (primary)") : L""));
        connected |= p.number == s.monitor;
    }
    if (s.monitor && !connected) displays.emplace_back(menu::MonitorBase + s.monitor, std::to_wstring(s.monitor) + tr(L" (отключён)", L" (disconnected)"));
    choices(ctl(IDC_DISPLAY), displays, s.monitor ? menu::MonitorBase + s.monitor : menu::AllDisplays);
    std::vector<Choice> intervals, alerts{{menu::Off,tr(L"Выключено", L"Off")}};
    for (int minutes : polling::minutes) intervals.emplace_back(menu::IntervalBase + minutes, std::to_wstring(minutes) + tr(L" мин", L" min"));
    for (int n = 100; n >= 0; n -= 5) alerts.emplace_back(menu::Threshold + n, std::to_wstring(n) + L"%");
    choices(ctl(IDC_INTERVAL), intervals, menu::IntervalBase + s.intervalMinutes);
    choices(ctl(IDC_THRESHOLD), alerts, s.threshold < 0 ? menu::Off : menu::Threshold + s.threshold);
    choices(ctl(IDC_LANGUAGE), languages, menu::SystemLanguage + static_cast<int>(s.languageMode));
    if(languageChanged) RedrawWindow(window_,nullptr,nullptr,RDW_INVALIDATE|RDW_ERASE|RDW_ALLCHILDREN|RDW_UPDATENOW);
}
