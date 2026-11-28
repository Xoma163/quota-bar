#include "global_proxy.h"
#include <windows.h>
#include <wincred.h>
#include <memory>
namespace proxysettings {
static constexpr wchar_t key[]=L"codex-quota-bar/network-proxy";
std::string load(){
    PCREDENTIALW p=nullptr;
    if(!CredReadW(key,CRED_TYPE_GENERIC,0,&p)) {
        if(GetLastError()==ERROR_NOT_FOUND) return {};
        throw std::runtime_error("Credential Manager unavailable");
    }
    std::unique_ptr<void,decltype(&CredFree)> guard(p,CredFree);
    std::string value(reinterpret_cast<char*>(p->CredentialBlob),p->CredentialBlobSize);
    curlUrl(value);return value;
}
void save(const std::string& value){
    curlUrl(value);
    if(value.empty()) {
        if(!CredDeleteW(key,CRED_TYPE_GENERIC,0) && GetLastError()!=ERROR_NOT_FOUND) throw std::runtime_error("Cannot clear proxy");
    } else {
        CREDENTIALW c{};c.Type=CRED_TYPE_GENERIC;c.TargetName=const_cast<wchar_t*>(key);c.Persist=CRED_PERSIST_LOCAL_MACHINE;
        c.CredentialBlob=(BYTE*)value.data();c.CredentialBlobSize=value.size();
        if(!CredWriteW(&c,0)) throw std::runtime_error("Cannot save proxy");
    }
}
}
