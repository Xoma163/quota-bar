#include "app.h"
#include "uninstall.h"
#include "update.h"
#include "route_win.h"
#include <cwchar>
#include <shellapi.h>

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR args, int) {
    update::waitForPreviousInstance();
    if(!std::wcscmp(args,L"--uninstall-logout-worker")) return uninstall::logoutWorker();
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    int argc=0; auto argv=CommandLineToArgvW(GetCommandLineW(),&argc);
    bool demo=false, privacy=false,preview=false;
    for(int i=1; argv && i<argc; ++i) { demo |= !std::wcscmp(argv[i],L"--demo"); privacy |= !std::wcscmp(argv[i],L"--privacy"); preview |= !std::wcscmp(argv[i],L"--preview-settings"); }
    LocalFree(argv);
    if(preview) demo=privacy=true;
    if(demo) routewin::demoMode();
    HANDLE single = CreateMutexW(nullptr, FALSE, preview?L"Local\\QuotaBar.SettingsPreview":L"Local\\CodexQuotaBar.Instance");
    if (!single || GetLastError() == ERROR_ALREADY_EXISTS) return 0;
    Application app(demo,privacy);
    int result = app.run(instance,preview);
    CloseHandle(single);
    return result;
}
