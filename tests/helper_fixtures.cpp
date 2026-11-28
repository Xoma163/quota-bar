// Link-time substitutes for the account helper. Never contact a real vault or server.
#include "desktop.h"
#include "http.h"
#include "vault.h"
#include "route_posix.h"
#include <chrono>
#include <cstdlib>
#include <fstream>
#include <stdexcept>
#include <thread>
#include <unistd.h>

bool routeposix::test(const route::Config& draft) {return draft.mode=="api" && draft.address=="https://gateway.example";}
namespace vault {
std::string load() {
    auto mode=std::string_view(std::getenv("QB_FIXTURE_VAULT"));
    if(mode=="locked") throw std::runtime_error("Secret Service unavailable");
    return mode=="absent" ? "" : "fixture-token";
}
void save(const std::string&) { std::abort(); }
void clear() {
    if (std::string_view(std::getenv("QB_FIXTURE_VAULT")) != "uninstall") std::abort();
    std::ofstream marker(std::string(std::getenv("HOME")) + "/vault-cleared");
    marker.exceptions(std::ios::badbit | std::ios::failbit);
    marker << getpid() << std::endl;
}
}
namespace http {
Response send(const wchar_t*,const wchar_t* path,const std::wstring&,const std::string&) {
    if (std::wstring_view(path) == L"/oauth/revoke" && std::string_view(std::getenv("QB_FIXTURE_VAULT")) == "uninstall")
        std::this_thread::sleep_for(std::chrono::seconds(20));
    return {400,R"({"error":"invalid_grant"})"};
}
}
namespace desktop {
bool russian() { return false; }
bool online() { return true; }
bool presentCode(const std::string&,const std::string&,bool,const account::Ready&) { std::abort(); }
void notify(const std::string&) { std::abort(); }
}
int linuxPreferences() { std::abort(); }
