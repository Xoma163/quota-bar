// Link-time substitutes for the account helper. Never contact a real vault or server.
#include "desktop.h"
#include "http.h"
#include "vault.h"
#include <chrono>
#include <cstdlib>
#include <fstream>
#include <stdexcept>
#include <thread>
#include <unistd.h>

#ifndef __APPLE__
bool http::downloadUpdateAsset(const std::string&,const std::string&){std::abort();}
#endif
namespace proxysettings {void save(const std::string& raw){if(!raw.empty()) std::abort();}}
namespace vault {
std::string load() {
    auto mode=std::string_view(std::getenv("QB_FIXTURE_VAULT"));
    if(mode=="locked") throw std::runtime_error("Secret Service unavailable");
    return mode=="absent" ? "" : "fixture-token";
}
void save(const std::string&) { if(std::string_view(std::getenv("QB_FIXTURE_VAULT"))!="login403") std::abort(); }
void clear() {
    if (std::string_view(std::getenv("QB_FIXTURE_VAULT")) != "uninstall") std::abort();
    std::ofstream marker(std::string(std::getenv("HOME")) + "/vault-cleared");
    marker.exceptions(std::ios::badbit | std::ios::failbit);
    marker << getpid() << std::endl;
}
}
namespace http {
Response send(const wchar_t*,const wchar_t* path,const std::wstring&,const std::string&) {
    if(std::string_view(std::getenv("QB_FIXTURE_VAULT"))=="login403") {
        std::wstring_view p=path;
        if(p==L"/api/accounts/deviceauth/usercode") return {200,R"({"user_code":"fixture-code","device_auth_id":"fixture-id"})"};
        if(p==L"/api/accounts/deviceauth/token") return {200,R"({"authorization_code":"fixture","code_verifier":"fixture"})"};
        if(p==L"/oauth/token") return {200,R"({"access_token":"fixture-access","refresh_token":"fixture-refresh"})"};
        if(p==L"/backend-api/wham/usage") return {403,"private-fixture-response"};
        std::abort();
    }
    if (std::wstring_view(path) == L"/oauth/revoke" && std::string_view(std::getenv("QB_FIXTURE_VAULT")) == "uninstall")
        std::this_thread::sleep_for(std::chrono::seconds(20));
    return {400,R"({"error":"invalid_grant"})"};
}
}
namespace desktop {
bool russian() { return false; }
bool online() { return true; }
bool presentCode(const std::string&,const std::string&,bool,const account::Ready&) {
    if(std::string_view(std::getenv("QB_FIXTURE_VAULT"))!="login403") std::abort();
    return true;
}
bool notify(const std::string&) { std::abort(); }
}
int linuxPreferences() { std::abort(); }
