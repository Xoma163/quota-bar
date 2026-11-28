#pragma once

#include "displays.h"
#include "quota.h"
#include "account.h"
#include "language.h"
#include "preferences.h"
#include "usage_health.h"
#include <future>
#include <atomic>

class Application {
public:
    Application(bool demo,bool privacy);
    int run(HINSTANCE instance,bool preview=false);

private:
    static LRESULT CALLBACK dispatch(HWND window, UINT msg, WPARAM wp, LPARAM lp);
    LRESULT handle(UINT msg, WPARAM wp, LPARAM lp);
    void tick();
    void refresh(bool login = false, bool manual = false);
    bool busy() const { return pending_.valid() || signingOut_.valid() || installing_.valid(); }
    void openMenu();
    menu::State uiState() const;
    void command(int cmd);
    void showReleaseResult(int latest);
    void updateAlert(int restored=0);
    void setAlertMask(int mask);
    void removeAlert();
    std::optional<quota::Window> selected() const;
    const wchar_t* tr(const wchar_t* ru, const wchar_t* en) const;
    std::wstring status() const;

    HWND window_{};
    Displays widget_;
    Preferences preferences_;
    int intervalMinutes_, monitor_;
    std::future<int> checkingRelease_;
    std::future<bool> installing_;
    quota::Snapshot data_;
    bool interactiveRead_ = false, loginRead_ = false, loginCompleted_ = false;
    bool commandMode_ = false, refreshQueued_ = false;
    std::future<quota::Snapshot> pending_;
    std::future<account::SignOutResult> signingOut_;
    std::atomic_bool quitting_{false};
    language::Mode languageMode_;
    bool demo_, russian_, signedIn_, menuOpen_ = false;
    indicator::Style style_;
    int threshold_;
    int alertMask_;
    bool privacy_, offlineSeen_=false, retryNetwork_=false;
    bool vaultUnavailable_=false;
    int recoverMask_, depleted_;
    health::Failure failure_=health::None;
    std::time_t updated_ = 0, resetChecked_ = 0;
    ULONGLONG nextRead_ = 0;
    std::wstring error_;
    std::wstring trayLabel_;
};
