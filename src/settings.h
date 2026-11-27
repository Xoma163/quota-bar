#pragma once

namespace settings {
int read(const wchar_t* name, int fallback);
bool write(const wchar_t* name, int value);
bool startsAtLogin();
bool setStartAtLogin(bool enabled, bool privacy = false);
bool lightTaskbar();
void traceAlert(const char* event, bool fiveHour, int percent, int threshold, int mask);
}
