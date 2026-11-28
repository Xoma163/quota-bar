#pragma once

#include <windows.h>
#include <string>
#include "quota.h"
#include "language.h"
#include "displays.h"

namespace menu {
enum Command { Refresh = 1, Login, Logout, Usage, Weekly, FiveHour, Startup, Quit, Off,
               Account, Label, Status, ResetList, ResetDate, WindowList, AlertList,
               LanguageList, SystemLanguage, RussianLanguage, EnglishLanguage, IntervalList, MonitorList, Build, Updates, OpenGitHub,
               Both, StyleList, WithTimer, OnlyPercent, OnlyTime, WithDate, ShowIcon,
               Settings, AppearanceGroup, BehaviorGroup, RecoverWeek, RecoverFive, Uninstall, Threshold = 100, IntervalBase = 300, AllDisplays = 500, MonitorBase = 501 };
struct State {
    const quota::Snapshot& limits;
    bool russian, demo, busy, signedIn;
    indicator::Style style;
    int threshold;
    language::Mode languageMode;
    std::wstring trayLabel;
    std::wstring status;
    int intervalMinutes, monitor;
    std::vector<PanelDisplay> panels;
    bool checkingRelease;
    bool privacy;
    int recoverMask;
    bool needsLogin;
    bool commandMode=false;
};
int show(HWND owner, const State& state);
}
