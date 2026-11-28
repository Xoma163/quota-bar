#include "global_proxy.h"
#include <windows.h>
namespace proxysettings {
static std::wstring ini(){
    wchar_t path[32768];DWORD n=GetModuleFileNameW(nullptr,path,32768);
    if(!n || n==32768) throw std::runtime_error("Cannot locate settings");
    return std::wstring(path,n)+L".ini";
}
std::string load(){
    wchar_t buf[1026];auto n=GetPrivateProfileStringW(L"network",L"proxy",L"",buf,1026,ini().c_str());
    if(n>1024) throw std::runtime_error("Invalid proxy URL");
    std::string raw;for(unsigned i=0;i<n;++i){if(buf[i]>127) throw std::runtime_error("Invalid proxy URL");raw+=char(buf[i]);}
    curlUrl(raw);return raw;
}
void save(const std::string& raw){
    curlUrl(raw);std::wstring value(raw.begin(),raw.end());
    if(!WritePrivateProfileStringW(L"network",L"proxy",raw.empty()?nullptr:value.c_str(),ini().c_str())) throw std::runtime_error("Cannot save proxy");
}
}
