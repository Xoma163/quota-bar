#include "app.h"
#include "uninstall.h"
#include "update.h"
#include "preferences_ids.h"
#include "account.h"
#include "menu.h"
#include "settings.h"
#include "signin_dialog.h"
#include "providers/codex/device_page.h"
#include "poll_interval.h"
#include "release.h"
#include "usage_command.h"
#include <shellapi.h>
#include <sensapi.h>

namespace {
constexpr auto controllerClass = L"CodexQuotaBar.Controller";
constexpr UINT_PTR tickTimer = 1, alertTimer = 2;
void openUrl(HWND owner, std::string_view url, bool ru) {
    std::wstring address(url.begin(), url.end());
    if (reinterpret_cast<INT_PTR>(ShellExecuteW(owner,L"open",address.c_str(),nullptr,nullptr,SW_SHOWNORMAL)) <= 32) {
        auto message = (ru ? L"Не удалось открыть браузер. Откройте адрес вручную:\n\n" :
                             L"Could not open the browser. Open this address manually:\n\n") + address;
        MessageBoxW(owner,message.c_str(),L"QuotaBar",MB_ICONWARNING);
    }
}
bool russianUI(language::Mode mode) {
    return language::russian(mode, PRIMARYLANGID(GetUserDefaultUILanguage()) == LANG_RUSSIAN);
}
}

Application::Application(bool demo,bool privacy)
    : intervalMinutes_(polling::validated(settings::read(L"intervalMinutes", 10))), monitor_(settings::read(L"monitor", 0)),
      languageMode_(language::mode(settings::read(L"language", 0))), demo_(demo), russian_(russianUI(languageMode_)),
      signedIn_(false), threshold_(settings::read(L"threshold", -1)), alertMask_(0), privacy_(privacy),
      recoverMask_(settings::read(L"recoverMask",0)), depleted_(0) {
    int limits = settings::read(L"displayLimits", settings::read(L"fiveHour", 0) ? 1 : 0);
    int format = settings::read(L"displayFormat", 0);
    style_.limits = static_cast<indicator::Limits>(limits >= 0 && limits <= 2 ? limits : 0);
    style_.format = static_cast<indicator::Format>(format >= 0 && format <= 3 ? format : 0);
    style_.icon = settings::read(L"showIcon", 1) != 0;
}

const wchar_t* Application::tr(const wchar_t* ru, const wchar_t* en) const { return russian_ ? ru : en; }

int Application::run(HINSTANCE instance,bool preview) {
    WNDCLASSW wc{};
    wc.hInstance = instance;
    wc.lpfnWndProc = dispatch;
    wc.lpszClassName = controllerClass;
    if (!RegisterClassW(&wc)) return 1;
    if (!CreateWindowExW(WS_EX_TOOLWINDOW, controllerClass, L"QuotaBar", WS_POPUP, 0, 0, 0, 0,
                         nullptr, nullptr, instance, this)) return 1;
    refresh();
    if(preview) {
        if(!preferences_.show(window_)) return 1;
        preferences_.sync(uiState());
        MSG msg{};
        while(preferences_.handle() && GetMessageW(&msg,nullptr,0,0)>0) {
            if(msg.message==Preferences::commandMessage) continue;
            if(!IsDialogMessageW(preferences_.handle(),&msg)){TranslateMessage(&msg);DispatchMessageW(&msg);}
        }
        return 0;
    }
    tick();
    SetTimer(window_, tickTimer, 1000, nullptr);
    MSG msg{};
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        if (preferences_.handle() && IsDialogMessageW(preferences_.handle(), &msg)) continue;
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    return 0;
}

LRESULT CALLBACK Application::dispatch(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == WM_NCCREATE) {
        auto self = static_cast<Application*>(reinterpret_cast<CREATESTRUCTW*>(lp)->lpCreateParams);
        self->window_ = hwnd;
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
    }
    auto self = reinterpret_cast<Application*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    return self ? self->handle(msg, wp, lp) : DefWindowProcW(hwnd, msg, wp, lp);
}

LRESULT Application::handle(UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case Preferences::commandMessage:
        if (!quitting_) { command(static_cast<int>(wp)); preferences_.sync(uiState()); }
        return 0;
    case WM_TIMER:
        if (wp == tickTimer) tick();
        if (wp == alertTimer) removeAlert();
        return 0;
    case TaskbarWidget::menuMessage: if (!menuOpen_ && !quitting_) openMenu(); return 0;
    case WM_POWERBROADCAST: if (wp == PBT_APMRESUMEAUTOMATIC) refresh(); return TRUE;
    case WM_CLOSE:
        quitting_ = true;
        widget_.close();
        removeAlert();
        if (!busy()) DestroyWindow(window_);
        return 0;
    case WM_DESTROY: PostQuitMessage(0); return 0;
    default: return DefWindowProcW(window_, msg, wp, lp);
    }
}

void Application::refresh(bool login, bool manual) {
    if (quitting_) return;
    if (busy()) {
        if (manual) refreshQueued_ = true;
        return;
    }
    refreshQueued_ = false;
    const bool firstRead = !nextRead_;
    nextRead_ = GetTickCount64() + intervalMinutes_ * 60000ULL;
    if (demo_) {
        if (!updated_) {
            const auto now = std::time(nullptr);
            data_ = {{quota::Window{68, now + 62 * 3600}}, {quota::Window{85, now + 4 * 3600}}, 2};
            data_.resetExpiries = std::vector<std::optional<std::time_t>>{now + 86400, now + 7 * 86400};
        }
        updated_ = std::time(nullptr);
        return;
    }
    bool useCommand = true;
    try { useCommand = usagecmd::load().enabled; }
    catch (const std::exception&) {}
    if (firstRead || commandMode_ != useCommand) {
        commandMode_ = useCommand;
        data_ = {}; updated_ = resetChecked_ = 0;
        error_.clear(); failure_ = health::None;
        offlineSeen_ = retryNetwork_ = signedIn_ = vaultUnavailable_ = false;
        removeAlert();
        alertMask_ = settings::read(commandMode_ ? L"usageCommandAlertMask" : L"alertMask", 0);
        depleted_ = settings::read(commandMode_ ? L"usageCommandDepleted" : L"depleted", 0);
        if (!commandMode_) try { signedIn_ = account::signedIn(); }
        catch (const std::exception&) { vaultUnavailable_ = true; failure_ = health::Vault; }
    }
    if (commandMode_) {
        if (login) return;
        interactiveRead_ = manual;
        loginRead_ = false;
        pending_ = std::async(std::launch::async, [] { return usagecmd::read(); });
        return;
    }
    if (!login && !signedIn_ && !vaultUnavailable_) return;
    interactiveRead_ = login || manual;
    loginRead_ = login;
    loginCompleted_ = false;
    pending_ = std::async(std::launch::async, [this, login, ru = russian_] {
        if (login) account::signIn([this, ru](const std::string& code,const std::string& supplied,const std::string& complete, const account::Ready& ready) {
            auto page=account::codex::codexDevicePage(supplied,complete);
            openUrl(nullptr, page, ru);
            return showSignInCode(window_, std::wstring(code.begin(), code.end()),page, ru, ready);
        }, [this] { return quitting_.load(); });
        loginCompleted_ = login;
        return account::readUsage();
    });
}

std::optional<quota::Window> Application::selected() const {
    if (style_.limits == indicator::Limits::Both && data_.weekly && data_.fiveHour)
        return data_.weekly->reset < data_.fiveHour->reset ? data_.weekly : data_.fiveHour;
    return (style_.limits == indicator::Limits::FiveHour && data_.fiveHour) || !data_.weekly ? data_.fiveHour : data_.weekly;
}

void Application::tick() {
    if(installing_.valid() && installing_.wait_for(std::chrono::seconds(0))==std::future_status::ready) {
        try {
            if(installing_.get()) {SendMessageW(window_,WM_CLOSE,0,0);return;}
            if(!quitting_) MessageBoxW(window_,tr(L"Обновление не установлено. Проверьте соединение и права на запись, затем повторите.",L"Update not installed. Check the connection and write permissions, then retry."),L"QuotaBar",MB_ICONWARNING);
        } catch (const update::RollbackError& e) {
            auto message = tr(L"Не удалось восстановить прежнюю версию. Запишите путь ниже и закройте QuotaBar. Сохраните резервную копию и скопируйте её рядом под исходным именем .exe без суффикса .previous-…:\n\n",
                              L"Could not restore the previous version. Note the path below and exit QuotaBar. Keep the backup and copy it alongside itself using the original .exe name, without the .previous-… suffix:\n\n") + e.backup;
            MessageBoxW(window_,message.c_str(),L"QuotaBar",MB_ICONERROR);
        }
    }
    if (checkingRelease_.valid() && checkingRelease_.wait_for(std::chrono::seconds(0)) == std::future_status::ready) {
        int latest = checkingRelease_.get();
        if (!quitting_) showReleaseResult(latest);
    }
    if (signingOut_.valid() && signingOut_.wait_for(std::chrono::seconds(0)) == std::future_status::ready) {
        const auto result = signingOut_.get();
        data_ = {}; updated_ = resetChecked_ = 0;
        if (result.localCredentialsCleared) {
            setAlertMask(0); depleted_=0;
            if (!settings::write(L"depleted",0)) OutputDebugStringW(L"QuotaBar: could not save depletion state.\n");
        }
        failure_=health::None; retryNetwork_=false;
        signedIn_ = !result.localCredentialsCleared;
        error_.clear();
        if (!result.localCredentialsCleared)
            error_ = tr(L"Не удалось удалить локальный токен. Повторите выход.", L"Could not delete the local token. Try signing out again.");
        else if (!result.revocationConfirmed)
            error_ = tr(L"Токен удалён с устройства. Отзыв на стороне OpenAI не подтверждён.",
                        L"Token removed from this device. Revocation by OpenAI was not confirmed.");
        if (!quitting_ && !error_.empty()) MessageBoxW(window_, error_.c_str(), L"QuotaBar", MB_ICONWARNING);
    }
    const bool readReady = pending_.valid() && pending_.wait_for(std::chrono::seconds(0)) == std::future_status::ready;
    if (readReady && refreshQueued_) {
        pending_ = {};
        nextRead_ = 0;
    } else if (readReady) {
        std::wstring notice;
        try {
            data_ = pending_.get();
            if(privacy_) data_.email.clear();
            updated_ = data_.observedAt.value_or(std::time(nullptr));
            error_.clear();
            failure_=health::None; retryNetwork_=false;
            auto recovery=health::observe(data_,depleted_,recoverMask_);
            if(recovery.depleted!=depleted_) {
                depleted_=recovery.depleted;
                if (!settings::write(commandMode_ ? L"usageCommandDepleted" : L"depleted",depleted_)) OutputDebugStringW(L"QuotaBar: could not save depletion state.\n");
            }
            if (!quitting_) updateAlert(recovery.restored);
        } catch (const std::exception& e) {
            if (commandMode_) {
                failure_ = health::Other;
                if (interactiveRead_ && !quitting_)
                    notice = tr(L"Не удалось получить лимиты из команды. Проверьте настройки источника данных.",
                                L"Could not read quota from the command. Check the usage source settings.");
            } else {
                std::string_view reason = e.what();
                DWORD network=0;
                failure_=health::classify(reason,IsNetworkAlive(&network)!=FALSE);
                retryNetwork_=failure_==health::Connection || failure_==health::Offline;
                offlineSeen_=failure_==health::Offline;
                error_.clear();
                if(auto start=dynamic_cast<const account::DeviceStartError*>(&e);start && !quitting_) {
                    auto text=account::deviceStartMessage(start->status,russian_);
                    auto n=MultiByteToWideChar(CP_UTF8,0,text.c_str(),-1,nullptr,0);
                    notice.resize(n); MultiByteToWideChar(CP_UTF8,0,text.c_str(),-1,notice.data(),n);
                } else if (interactiveRead_ && !quitting_ && reason != "Cancelled") {
                    notice = health::failureNotice(failure_, russian_, loginCompleted_, loginRead_);
                }
            }
        }
        if (!commandMode_) try { signedIn_ = account::signedIn(); vaultUnavailable_=false; }
        catch(const std::exception&) { vaultUnavailable_=true; failure_=health::Vault; }
        nextRead_ = GetTickCount64() + (retryNetwork_ ? 60000ULL : intervalMinutes_ * 60000ULL);
        if (!notice.empty()) MessageBoxW(preferences_.handle() ? preferences_.handle() : window_,notice.c_str(),L"QuotaBar",MB_ICONWARNING);
    }
    if (quitting_) { if (!busy()) DestroyWindow(window_); return; }
    if (refreshQueued_ && !busy()) refresh(false, true);
    if(retryNetwork_ && signedIn_ && !busy()) {
        DWORD network=0;
        if(!IsNetworkAlive(&network)) { offlineSeen_=true; nextRead_=GetTickCount64()+60000; }
        else if(offlineSeen_) { offlineSeen_=false; refresh(); }
    }
    const auto value = selected();
    const auto now = std::time(nullptr);
    if (value && value->reset <= now && resetChecked_ != value->reset && !pending_.valid()) {
        resetChecked_ = value->reset;
        refresh();
    } else if (GetTickCount64() >= nextRead_) refresh();
    auto label = indicator::label(data_, style_, now, russian_);
    label.tooltip=health::tooltip(data_,russian_,status());
    trayLabel_ = label.full;
    widget_.update(window_, label, failure_!=health::None || !error_.empty() || !value, monitor_);
    if (preferences_.handle()) preferences_.sync(uiState());
}

void Application::showReleaseResult(int latest) {
    if (latest > release::current) {
        std::wstring message = tr(L"На GitHub опубликована сборка build-", L"GitHub release: build-") + std::to_wstring(latest);
        message += tr(L". Скачать и перезапустить?", L". Download and restart?");
        if (MessageBoxW(window_, message.c_str(), L"QuotaBar", MB_YESNO | MB_ICONINFORMATION) == IDYES) {
            if(!installing_.valid()) installing_=std::async(std::launch::async,update::install,latest);
        }
    } else {
        auto message = latest < 0 ? tr(L"Не удалось проверить обновления.", L"Could not check for updates.") :
                       latest == 0 ? tr(L"Опубликованных релизов пока нет.", L"No releases published yet.") :
                                     tr(L"У вас актуальная сборка.", L"Your build is up to date.");
        MessageBoxW(window_, message, L"QuotaBar", MB_OK | MB_ICONINFORMATION);
    }
}

std::wstring Application::status() const {
    std::wstring result = tr(L"Данные на —", L"Updated at —");
    std::tm local{};
    if (updated_ && localtime_s(&local, &updated_) == 0) {
        wchar_t time[24]{};
        const auto format = !data_.observedAt ? L"%H:%M" : russian_ ? L"%d.%m.%Y %H:%M" : L"%Y-%m-%d %H:%M";
        std::wcsftime(time, 24, format, &local);
        result = tr(L"Данные на ", L"Updated at ") + std::wstring(time);
        if (data_.observedAt && std::difftime(std::time(nullptr), updated_) > intervalMinutes_ * 60)
            result += tr(L" · Данные устарели", L" · Usage data is stale");
    }
    if (signingOut_.valid()) result += tr(L" · Выход из аккаунта…", L" · Signing out…");
    else if (pending_.valid()) result += tr(L" · Обновление…", L" · Updating…");
    else if (!error_.empty()) result += L" · " + error_;
    if(failure_!=health::None) result += std::wstring(L" · ")+(commandMode_ ?
        tr(L"Не удалось получить данные из команды", L"Could not read usage from the command") : health::reason(failure_,russian_));
    if(data_.resetDetailsFailed) result+=tr(L" · Подробности сбросов недоступны.",L" · Reset details unavailable.");
    return result;
}

menu::State Application::uiState() const {
    return {data_, russian_, demo_, busy(), signedIn_, style_, threshold_, languageMode_, widget_.labelAtCursor(trayLabel_), status(),
            intervalMinutes_, monitor_, Displays::enumerate(), checkingRelease_.valid(),privacy_,recoverMask_,failure_==health::Auth,commandMode_};
}

void Application::openMenu() {
    Preferences::applyMenuTheme();
    menuOpen_ = true;
    int cmd = menu::show(window_, uiState());
    menuOpen_ = false;
    command(cmd);
}

void Application::command(int cmd) {
    auto save = [&](const wchar_t* name, int value) {
        if (!settings::write(name,value))
            MessageBoxW(preferences_.handle() ? preferences_.handle() : window_,tr(
                L"Настройка изменена только до перезапуска. Проверьте права на запись файла .ini рядом с программой и повторите изменение.",
                L"This change applies only until restart. Check write permissions for the .ini file next to the app, then change the setting again."),L"QuotaBar",MB_ICONWARNING);
    };
    if (cmd == menu::AllDisplays || cmd >= menu::MonitorBase) {
        monitor_ = cmd == menu::AllDisplays ? 0 : cmd - menu::MonitorBase;
        save(L"monitor", monitor_);
        tick();
        return;
    }
    for (int minutes : polling::minutes) if (cmd == menu::IntervalBase + minutes) {
        intervalMinutes_ = minutes;
        save(L"intervalMinutes", minutes);
        nextRead_ = GetTickCount64() + minutes * 60000ULL;
        return;
    }
    switch (cmd) {
    case menu::Settings:
        if (preferences_.show(window_)) preferences_.sync(uiState());
        else MessageBoxW(window_, tr(L"Не удалось открыть настройки.", L"Could not open settings."), L"QuotaBar", MB_ICONERROR);
        break;
    case menu::SystemLanguage: case menu::RussianLanguage: case menu::EnglishLanguage:
        languageMode_ = language::mode(cmd - menu::SystemLanguage);
        russian_ = russianUI(languageMode_);
        save(L"language", static_cast<int>(languageMode_));
        tick();
        break;
    case menu::Refresh: refresh(false, true); break;
    case menu::OpenGitHub:
        openUrl(preferences_.handle() ? preferences_.handle() : window_, "https://github.com/Xoma163/quota-bar", russian_);
        break;
    case menu::Updates:
        if (!installing_.valid() && !checkingRelease_.valid()) checkingRelease_ = std::async(std::launch::async, release::latest);
        break;
    case menu::Login: if (!commandMode_ && (!signedIn_ || failure_==health::Auth)) refresh(true); break;
    case menu::Logout:
        if (!commandMode_ && signedIn_ && !busy() && !quitting_) signingOut_ = std::async(std::launch::async, account::signOut);
        break;
    case menu::Usage: if (!commandMode_) openUrl(window_, account::activeProvider().usageUrl, russian_); break;
    case menu::Startup: {
        const bool enabled = !settings::startsAtLogin();
        const bool saved = settings::setStartAtLogin(enabled, privacy_) && settings::startsAtLogin() == enabled;
        if (preferences_.handle()) preferences_.sync(uiState());
        const auto message = saved ? (enabled ? tr(L"Автозапуск QuotaBar включён.", L"QuotaBar will start at login.") :
            tr(L"Автозапуск QuotaBar выключен.", L"QuotaBar will not start at login.")) :
            tr(L"Не удалось изменить автозапуск QuotaBar.", L"Could not change QuotaBar startup.");
        MessageBoxW(preferences_.handle() ? preferences_.handle() : window_, message, L"QuotaBar",
                    MB_OK | (saved ? MB_ICONINFORMATION : MB_ICONWARNING));
        break;
    }
    case menu::Weekly: case menu::FiveHour: case menu::Both:
        style_.limits = cmd == menu::Both ? indicator::Limits::Both : cmd == menu::FiveHour ? indicator::Limits::FiveHour : indicator::Limits::Weekly;
        save(L"displayLimits", static_cast<int>(style_.limits)); tick(); break;
    case menu::WithTimer: case menu::OnlyPercent: case menu::OnlyTime: case menu::WithDate:
        style_.format = static_cast<indicator::Format>(cmd - menu::WithTimer);
        save(L"displayFormat", cmd - menu::WithTimer); tick(); break;
    case menu::ShowIcon:
        style_.icon = !style_.icon; save(L"showIcon", style_.icon); tick(); break;
    case menu::RecoverWeek: case menu::RecoverFive:
        recoverMask_^=cmd==menu::RecoverWeek ? 1 : 2;
        save(L"recoverMask",recoverMask_); break;
    case menu::Quit: PostMessageW(window_, WM_CLOSE, 0, 0); break;
    case menu::Uninstall: {
        if(demo_ || quitting_ || busy() || checkingRelease_.valid()) break;
        HWND owner=preferences_.handle();
        // Modal dialogs pump timer messages. Prevent a refresh from rotating a token during removal.
        KillTimer(window_,tickTimer);
        auto answer=MessageBoxW(owner,tr(
            L"Удалить QuotaBar с этого устройства?\n\nБудут удалены:\n"
            L"— программа QuotaBar;\n— настройки и журнал уведомлений;\n"
            L"— запись автозапуска и ярлыки этой копии программы\n   рядом с ней, на рабочем столе и в папке автозагрузки;\n"
            L"— сохранённый токен входа.\n\n"
            L"На отзыв доступа у провайдера отводится 5 секунд.\nЛокальные данные удаляются даже без сети. Это действие нельзя отменить.",
            L"Remove QuotaBar from this device?\n\nThis will remove:\n"
            L"— the QuotaBar app;\n— its settings and notification log;\n"
            L"— its startup entry and shortcuts to this copy of the app\n   in its folder, on the desktop and in the Startup folder;\n"
            L"— the saved sign-in token.\n\n"
            L"Server sign-out has a five-second timeout.\nLocal data is removed even offline. This cannot be undone."),L"QuotaBar",MB_YESNO|MB_DEFBUTTON2|MB_ICONWARNING);
        if(answer==IDYES && !busy()) {
            quitting_=true;
            if(uninstall::remove(owner,russian_)){PostMessageW(window_,WM_CLOSE,0,0);break;}
            quitting_=false;
            MessageBoxW(owner,tr(L"Не удалось завершить удаление. Проверьте права и повторите попытку.",L"Removal could not finish. Check permissions and retry."),L"QuotaBar",MB_OK|MB_ICONERROR);
        }
        SetTimer(window_,tickTimer,1000,nullptr); break;
    }
    default:
        if (cmd == menu::Off || (cmd >= menu::Threshold && cmd <= menu::Threshold + 100)) {
            const int next = cmd == menu::Off ? -1 : cmd - menu::Threshold;
            if (next < 0) setAlertMask(0);
            threshold_ = next;
            save(L"threshold", threshold_);
            if (error_.empty() && failure_==health::None) updateAlert();
        }
    }
}

void Application::setAlertMask(int mask) {
    if (mask == alertMask_) return;
    alertMask_ = mask;
    if (!demo_ && !settings::write(commandMode_ ? L"usageCommandAlertMask" : L"alertMask", mask)) OutputDebugStringW(L"QuotaBar: could not save alert state.\n");
}

void Application::updateAlert(int restored) {
    const auto now = std::time(nullptr);
    auto recover = [&](const std::optional<quota::Window>& window, int bit) {
        if (window && window->reset > now && quota::alertAction(window->remaining, threshold_, alertMask_ & bit) == quota::AlertAction::Rearm) {
            setAlertMask(alertMask_ & ~bit);
            settings::traceAlert("rearmed", bit == 2, window->remaining, threshold_, alertMask_);
        }
    };
    recover(data_.weekly, 1);
    recover(data_.fiveHour, 2);
    const bool both = style_.limits == indicator::Limits::Both;
    const bool five = (style_.limits == indicator::Limits::FiveHour && data_.fiveHour) || !data_.weekly;
    int pending = 0;
    std::wstring message=health::recoveryText(restored,russian_);
    auto consider = [&](const std::optional<quota::Window>& w, int bit) {
        if (!w || w->reset <= now || threshold_ < 0) return;
        if (quota::alertAction(w->remaining, threshold_, alertMask_ & bit) != quota::AlertAction::Notify) {
            settings::traceAlert((alertMask_ & bit) ? "suppressed" : "above-or-at-threshold", bit == 2, w->remaining, threshold_, alertMask_);
            return;
        }
        pending |= bit;
        if (!message.empty()) message += L"\n";
        message += (bit == 2 ? tr(L"5 часов: ", L"5-hour limit: ") : tr(L"Недельный лимит: ", L"Weekly limit: ")) +
                   std::to_wstring(w->remaining) + tr(L"% осталось", L"% remaining");
    };
    if (both || !five) consider(data_.weekly, 1);
    if (both || five) consider(data_.fiveHour, 2);
    if (!pending && !restored) return;
    // Reserve this low-usage episode before calling Explorer: a failed or ambiguous
    // delivery must not trigger another balloon on every subsequent reading.
    setAlertMask(alertMask_ | pending);
    NOTIFYICONDATAW icon{sizeof icon};
    icon.hWnd = window_; icon.uID = 1; icon.uFlags = NIF_ICON | NIF_INFO;
    icon.hIcon = LoadIconW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(IDI_QUOTABAR));
    icon.hBalloonIcon = icon.hIcon;
    icon.dwInfoFlags = NIIF_USER | NIIF_LARGE_ICON | NIIF_RESPECT_QUIET_TIME;
    wcscpy_s(icon.szInfoTitle, L"QuotaBar");
    wcsncpy_s(icon.szInfo, message.c_str(), _TRUNCATE);
    // Modify a live icon; add it only if the timer or Explorer already removed it.
    bool sent = Shell_NotifyIconW(NIM_MODIFY, &icon) || Shell_NotifyIconW(NIM_ADD, &icon);
    if (sent) SetTimer(window_, alertTimer, 20000, nullptr);
    if (pending & 1) settings::traceAlert(sent ? "submitted" : "shell-error", false, data_.weekly->remaining, threshold_, alertMask_);
    if (pending & 2) settings::traceAlert(sent ? "submitted" : "shell-error", true, data_.fiveHour->remaining, threshold_, alertMask_);
}

void Application::removeAlert() {
    KillTimer(window_, alertTimer);
    NOTIFYICONDATAW icon{sizeof icon};
    icon.hWnd = window_; icon.uID = 1;
    Shell_NotifyIconW(NIM_DELETE, &icon);
}
