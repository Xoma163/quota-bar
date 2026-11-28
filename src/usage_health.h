#pragma once
#include "indicator.h"
#include <string_view>

namespace health {
enum Failure { None, Offline, Connection, Auth, Service, Limited, Other, Vault, Forbidden, Missing, Format };
inline Failure classify(std::string_view error, bool online) {
    if (error == "Network error") return online ? Connection : Offline;
    if (error == "Sign in required" || error == "Invalid refresh token" || error == "HTTP 401") return Auth;
    if (error == "HTTP 429") return Limited;
    if (error == "Credential Manager unavailable" || error == "Secret Service unavailable" || error == "Keychain unavailable") return Vault;
    if (error == "HTTP 403") return Forbidden;
    if (error == "HTTP 404") return Missing;
    if (error == "No supported limit window" || error == "Invalid JSON response" || error == "Missing response field") return Format;
    if (error.substr(0,6) == "HTTP 5") return Service;
    return Other;
}
inline const wchar_t* reason(Failure f, bool ru) {
    switch(f) {
    case Forbidden: return ru ? L"Сервер отказал в доступе (403)" : L"Access denied (403)";
    case Missing: return ru ? L"Адрес запроса не найден (404)" : L"Request address not found (404)";
    case Format: return ru ? L"Сервер вернул данные в неожиданном формате" : L"Unexpected response format";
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
inline std::wstring failureNotice(Failure f,bool ru,bool loginCompleted,bool duringLogin) {
    std::wstring text=loginCompleted ? (ru?L"Вход выполнен, но получить лимиты не удалось. ":L"Signed in, but the quota could not be retrieved. ") :
        duringLogin ? (ru?L"Не удалось завершить вход. ":L"Could not finish signing in. ") :
        (ru?L"Не удалось обновить лимиты. ":L"Could not refresh quota. ");
    switch(f) {
    case Auth: return text+(ru?L"Сервер не принял данные входа. Проверьте выбранный сервер и войдите снова.":L"The server rejected the credentials. Check the selected server and sign in again.");
    case Forbidden: return text+(ru?L"Сервер отказал в доступе (403). Проверьте права аккаунта.":L"The server denied access (403). Check your account permissions.");
    case Missing: return text+(ru?L"Адрес запроса не найден (404). Проверьте адрес API в настройках OpenAI Codex.":L"The request address was not found (404). Check the API address in OpenAI Codex settings.");
    case Format: return text+(duringLogin && !loginCompleted ? (ru?L"Ответ сервера не подходит для входа по коду Codex.":L"The server response does not support Codex device sign-in.") : (ru?L"В ответе нет данных о недельном или пятичасовом лимите в формате Codex. Проверьте, поддерживает ли сервер запрос лимитов.":L"The response contains no readable weekly or five-hour Codex quota. Check that the server supports quota requests."));
    case Limited: return text+(ru?L"Слишком много запросов (429). Подождите и попробуйте позже.":L"Too many requests (429). Wait before trying again.");
    case Vault: return text+(ru?L"Разблокируйте системное хранилище учётных данных и попробуйте снова.":L"Unlock your system credential store and try again.");
    case Offline: case Connection: return text+(ru?L"Нет связи с сервером. Проверьте сеть и адрес сервера.":L"Cannot reach the server. Check your network and the server address.");
    case Service: return text+(ru?L"На стороне сервера произошла ошибка. Попробуйте позже.":L"The server reported an error. Try again later.");
    default: return text+(ru?L"Проверьте настройки OpenAI Codex и повторите попытку.":L"Check your OpenAI Codex settings and try again.");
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
