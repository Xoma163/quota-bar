#pragma once
#include <windows.h>

namespace uninstall {
// Only called after the user explicitly confirms removal in Settings.
bool remove(HWND owner, bool russian);
int logoutWorker();
}
