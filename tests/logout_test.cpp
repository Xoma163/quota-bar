#include "account.h"
#include "http.h"
#include "json.h"
#include "vault.h"
#include <iostream>
#include <stdexcept>

namespace {
int status = 200, attempts = 0;
bool localFailure = false;
bool readFailure = false;
bool signingIn=false;
std::string savedToken;
void check(bool ok) { if (!ok) throw std::logic_error("Logout test failed"); }
}

namespace vault {
std::string load() { if(readFailure) throw std::runtime_error("Credential Manager unavailable"); return savedToken; }
void save(const std::string& value) { savedToken = value; }
void clear() {
    if (localFailure) throw std::runtime_error("Store unavailable");
    savedToken.clear();
}
}

namespace http {
Response send(const wchar_t* host, const wchar_t* path, const std::wstring& headers, const std::string& body) {
    ++attempts;
    if(signingIn && std::wstring(host)==L"auth.openai.com") {
        if(std::wstring(path)==L"/api/accounts/deviceauth/usercode") return {200,R"({"device_auth_id":"fixture-id","user_code":"fixture-code","verification_uri":"https://gateway.example/device"})"};
        if(std::wstring(path)==L"/api/accounts/deviceauth/token") return {200,R"({"authorization_code":"test","code_verifier":"test"})"};
        if(std::wstring(path)==L"/oauth/token") return {200,R"({"access_token":"test","refresh_token":"fixture-refresh"})"};
        std::abort();
    }
    if (std::wstring(host) != L"auth.openai.com" || std::wstring(path) != L"/oauth/revoke" ||
        headers != L"Content-Type: application/json\r\n") std::abort();
    auto payload = json::parse(body);
    if (json::required(payload, "token") != savedToken || savedToken.empty() ||
        json::required(payload, "token_type_hint") != "refresh_token" || !payload.contains("client_id")) std::abort();
    if (!status) throw std::runtime_error("Network unavailable");
    return {static_cast<unsigned>(status), {}};
}
}

int main() {
    check(account::findProvider("openai-codex") == &account::activeProvider());
    check(account::findProvider("unknown") == nullptr);
    for (int response : {200, 204, 403, 503, 0}) {
        status = response;
        savedToken = "test-only";
        int before = attempts;
        auto result = account::signOut();
        check(attempts == before + 1 && result.revocationConfirmed == (status >= 200 && status < 300));
        check(result.localCredentialsCleared && savedToken.empty());
    }
    int before = attempts;
    auto empty = account::signOut();
    check(before == attempts && !empty.revocationConfirmed && empty.localCredentialsCleared);
    localFailure = true; savedToken = "test-only"; status = 200;
    auto partial = account::signOut();
    check(partial.revocationConfirmed && !partial.localCredentialsCleared);
    readFailure=true; localFailure=false; before=attempts;
    bool unavailable=false;
    try { account::signedIn(); } catch(const std::runtime_error&) { unavailable=true; }
    check(unavailable);
    auto unreadable=account::signOut();
    check(!unreadable.revocationConfirmed && unreadable.localCredentialsCleared && savedToken.empty() && before==attempts);
    signingIn=true; readFailure=false;bool prompted=false;
    account::signIn([&](const std::string& code,const std::string& uri,const std::string&,const account::Ready&) {
        prompted=code=="fixture-code" && uri=="https://gateway.example/device";return true;
    },[]{return false;});
    check(prompted && savedToken=="fixture-refresh");
    std::cout << "Logout tests passed\n";
}
