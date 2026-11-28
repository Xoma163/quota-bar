#include "update.h"
#include "http.h"
#include <windows.h>
#include <wincrypt.h>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <stdexcept>

namespace update {
namespace fs=std::filesystem;
namespace {
std::wstring module() {
    wchar_t p[32768]; auto n=GetModuleFileNameW(nullptr,p,32768);
    if(!n || n==32768) throw std::runtime_error("Executable path unavailable");
    return {p,n};
}
std::string digest(const std::string& data) {
    BYTE hash[32]; DWORD size=sizeof hash;
    if(!CryptHashCertificate2(L"SHA256",0,nullptr,reinterpret_cast<const BYTE*>(data.data()),data.size(),hash,&size) || size!=32)
        throw std::runtime_error("SHA-256 unavailable");
    std::string out; const char* hex="0123456789abcdef";
    for(auto b:hash) {out+=hex[b>>4]; out+=hex[b&15];} return out;
}
bool matches(const std::string& sums,const std::string& tag,const std::string& file,const std::string& hash) {
    std::istringstream in(sums); std::string line;
    if(!std::getline(in,line) || line!="# "+tag) return false;
    int matches=0;
    while(std::getline(in,line)) {
        std::istringstream fields(line); std::string value,name,extra;
        if(fields>>value>>name && name==file) {
            if(value!=hash || fields>>extra) return false;
            ++matches;
        }
    }
    return matches==1;
}
}
void waitForPreviousInstance() {
    wchar_t value[32]{};
    if(!GetEnvironmentVariableW(L"QUOTABAR_UPDATE_PARENT",value,32)) return;
    SetEnvironmentVariableW(L"QUOTABAR_UPDATE_PARENT",nullptr);
    HANDLE parent=OpenProcess(SYNCHRONIZE,FALSE,wcstoul(value,nullptr,10));
    if(parent) {WaitForSingleObject(parent,60000);CloseHandle(parent);}
}
bool install(int build) {
    try {
#if defined(__aarch64__) || defined(_M_ARM64)
        const std::string file="QuotaBar-windows-arm64.exe";
#else
        const std::string file="QuotaBar-windows-x64.exe";
#endif
        const auto tag="build-"+std::to_string(build);
        auto get=[&](std::string name,size_t limit) {
            auto path="/Xoma163/quota-bar/releases/download/"+tag+"/"+name;
            return http::releaseAsset(std::wstring(path.begin(),path.end()),limit);
        };
        auto sums=get("SHA256SUMS.txt",16384), bytes=get(file,64*1024*1024);
        if(!matches(sums,tag,file,digest(bytes))) return false;
        auto target=module();
        // Unique sibling, same volume. Never overwrite an existing user file.
        wchar_t temp[MAX_PATH];
        if(!GetTempFileNameW(fs::path(target).parent_path().c_str(),L"qbu",0,temp)) return false;
        struct Cleanup { const wchar_t* p; ~Cleanup(){DeleteFileW(p);} } cleanup{temp};
        { std::ofstream out(fs::path(temp),std::ios::binary);out.write(bytes.data(),bytes.size());out.close();if(!out) return false; }
        // Verify staged bytes, then keep writers out until the child has launched.
        HANDLE pin=CreateFileW(temp,GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_DELETE,nullptr,OPEN_EXISTING,0,nullptr);
        if(pin==INVALID_HANDLE_VALUE) return false;
        struct Close {HANDLE h;~Close(){CloseHandle(h);}} close{pin};
        DWORD n; std::string staged(bytes.size(),'\0'); LARGE_INTEGER size;
        if(!GetFileSizeEx(pin,&size) || size.QuadPart!=bytes.size() || !ReadFile(pin,staged.data(),staged.size(),&n,nullptr) || n!=bytes.size() || staged!=bytes) return false;
        auto pid=std::to_wstring(GetCurrentProcessId()); auto backup=target+L".previous-"+pid;
        auto args=std::wstring(GetCommandLineW());
        if(!SetEnvironmentVariableW(L"QUOTABAR_UPDATE_PARENT",pid.c_str())) return false;
        struct Reset {~Reset(){SetEnvironmentVariableW(L"QUOTABAR_UPDATE_PARENT",nullptr);}} reset;
        if(!MoveFileW(target.c_str(),backup.c_str())) return false;
        if(!MoveFileW(temp,target.c_str())) {
            if(!MoveFileW(backup.c_str(),target.c_str())) throw RollbackError(backup);
            return false;
        }
        STARTUPINFOW si{sizeof(si)}; PROCESS_INFORMATION pi{};
        if(!CreateProcessW(target.c_str(),args.data(),nullptr,nullptr,FALSE,0,nullptr,nullptr,&si,&pi)) {
            if(!MoveFileW(target.c_str(),temp) || !MoveFileW(backup.c_str(),target.c_str())) throw RollbackError(backup);
            return false;
        }
        CloseHandle(pi.hThread);CloseHandle(pi.hProcess);
        // The old image may still be mapped. Preserve it for manual rollback.
        return true;
    } catch(const RollbackError&) {throw;} catch(...) {return false;}
}
}
