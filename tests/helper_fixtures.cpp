// Link-time substitutes for the account helper. Never contact a real vault or server.
#include "desktop.h"
#include "http.h"
#include "vault.h"
#include <cstdlib>
#include <stdexcept>

namespace vault {
std::string load() {
    auto mode=std::string_view(std::getenv("QB_FIXTURE_VAULT"));
    if(mode=="locked") throw std::runtime_error("Secret Service unavailable");
    return mode=="absent" ? "" : "fixture-token";
}
void save(const std::string&) { std::abort(); }
void clear() { std::abort(); }
}
namespace http {
Response send(const wchar_t*,const wchar_t*,const std::wstring&,const std::string&) {
    return {400,R"({"error":"invalid_grant"})"};
}
}
namespace desktop {
bool russian() { return false; }
bool online() { return true; }
bool presentCode(const std::string&,bool,const account::Ready&) { std::abort(); }
void notify(const std::string&) { std::abort(); }
}
int linuxPreferences() { std::abort(); }
