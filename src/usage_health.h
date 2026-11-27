#pragma once
#include "indicator.h"
#include <string_view>

namespace health {
enum Failure { None, Offline, Connection, Auth, Service, Limited, Other, Vault };
inline Failure classify(std::string_view error, bool online) {
    if (error == "Network error") return online ? Connection : Offline;
    if (error == "Sign in required" || error == "Invalid refresh token" || error == "HTTP 401") return Auth;
    if (error == "HTTP 429") return Limited;
    if (error == "Credential Manager unavailable" || error == "Secret Service unavailable") return Vault;
    if (error.substr(0,6) == "HTTP 5") return Service;
    return Other;
}
inline const wchar_t* reason(Failure f, bool ru) {
    switch(f) {
    case Vault: return ru ? L"Хранилище учётных данных недоступно" : L"Credential store unavailable";
    case Offline: return ru ? L"Нет сети" : L"Offline";
    case Connection: return ru ? L"Не удалось связаться с сервисом" : L"Cannot reach the service";
    case Auth: return ru ? L"Нужно войти снова" : L"Sign in again";
    case Service: return ru ? L"Сервис временно недоступен" : L"Service temporarily unavailable";
    case Limited: return ru ? L"Слишком много запросов" : L"Too many requests";
    case Other: return ru ? L"Не удалось обновить данные" : L"Could not update usage";
    default: return L"";
    }
}
// Track actual readings, never predicted resets. Missing windows keep their previous state.
struct Recovery { int depleted, restored; };
inline Recovery observe(const quota::Snapshot& s,int depleted,int enabled) {
    Recovery result{depleted,0};
    auto visit=[&](const std::optional<quota::Window>& w,int bit){
        if(!w) return;
        if(w->remaining==0) result.depleted |= bit;
        else { result.restored |= result.depleted & enabled & bit; result.depleted &= ~bit; }
    };
    visit(s.weekly,1); visit(s.fiveHour,2); return result;
}
inline std::wstring recoveryText(int mask,bool ru) {
    if(mask==3) return ru ? L"Недельный и пятичасовой лимиты восстановлены" : L"Weekly and five-hour quotas restored";
    if(mask==2) return ru ? L"Пятичасовой лимит восстановлен" : L"Five-hour quota restored";
    if(mask==1) return ru ? L"Недельный лимит восстановлен" : L"Weekly quota restored";
    return {};
}
inline std::wstring tooltip(const quota::Snapshot& s,bool ru,const std::wstring& status) {
    std::wstring result;
    auto add=[&](const std::optional<quota::Window>& w,const wchar_t* name){
        if(w) result += std::wstring(name)+std::to_wstring(w->remaining)+(ru?L"% · сброс ":L"% · resets ")+indicator::resetDate(w->reset)+L"\n";
    };
    add(s.weekly,ru?L"Недельный: ":L"Weekly: "); add(s.fiveHour,ru?L"5 часов: ":L"5 hours: ");
    return result+status;
}
}
