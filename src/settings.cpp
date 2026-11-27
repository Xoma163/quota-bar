#include "settings.h"
#include <windows.h>
#include <string>
#include <cstdio>

namespace settings {
namespace {
std::wstring executable() {
    wchar_t path[32768];
    return {path, GetModuleFileNameW(nullptr, path, 32768)};
}
const std::wstring ini = executable() + L".ini";
constexpr auto runKey = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
}

void traceAlert(const char* event, bool fiveHour, int percent, int threshold, int mask) {
    // Small local diagnostic log. Never include account identifiers, tokens or API responses.
    static const std::wstring path = executable() + L".alerts.log";
    WIN32_FILE_ATTRIBUTE_DATA info{};
    const bool rotate = GetFileAttributesExW(path.c_str(), GetFileExInfoStandard, &info) &&
                        (info.nFileSizeHigh || info.nFileSizeLow >= 32768);
    FILE* file = _wfopen(path.c_str(), rotate ? L"wb" : L"ab");
    if (!file) return;
    SYSTEMTIME t{};
    GetLocalTime(&t);
    std::fprintf(file, "%04d-%02d-%02d %02d:%02d:%02d pid=%lu window=%s remaining=%d threshold=%d mask=%d %s\n",
                 t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond, GetCurrentProcessId(),
                 fiveHour ? "5h" : "week", percent, threshold, mask, event);
    std::fclose(file);
}

int read(const wchar_t* name, int fallback) { return GetPrivateProfileIntW(L"widget", name, fallback, ini.c_str()); }
bool write(const wchar_t* name, int value) {
    return WritePrivateProfileStringW(L"widget", name, std::to_wstring(value).c_str(), ini.c_str());
}
bool startsAtLogin() {
    wchar_t data[32768];
    DWORD size = sizeof data;
    const auto path = L"\"" + executable() + L"\"";
    return RegGetValueW(HKEY_CURRENT_USER, runKey, L"CodexQuotaBar", RRF_RT_REG_SZ, nullptr, data, &size) == ERROR_SUCCESS &&
           (data == path || data == path + L" --privacy");
}
bool setStartAtLogin(bool enabled, bool privacy) {
    if (!enabled) return RegDeleteKeyValueW(HKEY_CURRENT_USER, runKey, L"CodexQuotaBar") == ERROR_SUCCESS;
    const auto value = L"\"" + executable() + L"\"" + (privacy ? L" --privacy" : L"");
    return RegSetKeyValueW(HKEY_CURRENT_USER, runKey, L"CodexQuotaBar", REG_SZ, value.c_str(),
                           static_cast<DWORD>((value.size() + 1) * sizeof(wchar_t))) == ERROR_SUCCESS;
}
bool lightTaskbar() {
    DWORD value = 0, size = sizeof value;
    RegGetValueW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
                 L"SystemUsesLightTheme", RRF_RT_REG_DWORD, nullptr, &value, &size);
    return value != 0;
}
}
