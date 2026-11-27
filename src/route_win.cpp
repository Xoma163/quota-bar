#include "route_win.h"
#include <windows.h>
#include <optional>
#include <mutex>

namespace routewin {
namespace {
std::mutex guard;
std::optional<route::Config> active;
bool demo=false;
std::wstring ini() {
    wchar_t file[32768];DWORD n=GetModuleFileNameW(nullptr,file,32768);
    if(!n || n==32768) throw std::runtime_error("Cannot locate settings");
    return std::wstring(file,n)+L".ini";
}
}
void demoMode() {std::lock_guard lock(guard);demo=true;active=route::Config{};}
route::Config load() {
    std::lock_guard lock(guard);
    if(active) return *active;
    wchar_t buf[1200];DWORD n=GetPrivateProfileStringW(L"codex",L"route",L"official",buf,1200,ini().c_str());
    if(n==1199) throw std::runtime_error("Invalid connection address");
    std::string value;
    for(unsigned i=0;i<n;++i){if(buf[i]>127) throw std::runtime_error("Invalid address");value+=char(buf[i]);}
    auto split=value.find(' ');
    route::Config c{value.substr(0,split),split==value.npos?"":value.substr(split+1)};
    if(c.mode=="proxy") c.address.clear(); // Legacy config: block requests until the user chooses a server.
    else route::parse(c);
    active=c;return c;
}
void save(const route::Config& c) {
    route::parse(c);
    std::lock_guard lock(guard);
    auto value=c.mode+(c.address.empty()?"":" "+c.address);
    if(!demo && !WritePrivateProfileStringW(L"codex",L"route",std::wstring(value.begin(),value.end()).c_str(),ini().c_str())) throw std::runtime_error("Cannot save connection");
    active=c;
}
}
