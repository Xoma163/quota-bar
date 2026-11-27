#include "vault.h"
#include "route_win.h"
#include <windows.h>
#include <wincred.h>
#include <memory>
#include <stdexcept>

namespace vault {
std::wstring target() {
    auto config=routewin::load();
    if(config.mode!="api") return L"codex-quota-bar/openai";
    return L"codex-quota-bar/server/"+std::wstring(config.address.begin(),config.address.end());
}

std::string load() {
    PCREDENTIALW raw = nullptr;
    if (!CredReadW(target().c_str(), CRED_TYPE_GENERIC, 0, &raw)) {
        if (GetLastError()==ERROR_NOT_FOUND) return {};
        throw std::runtime_error("Credential Manager unavailable");
    }
    std::unique_ptr<void, decltype(&CredFree)> guard(raw, CredFree);
    return {reinterpret_cast<const char*>(raw->CredentialBlob), raw->CredentialBlobSize};
}

void save(const std::string& token) {
    CREDENTIALW entry{};
    entry.Type = CRED_TYPE_GENERIC;
    auto name=target();entry.TargetName = name.data();
    entry.Persist = CRED_PERSIST_LOCAL_MACHINE;
    entry.CredentialBlob = reinterpret_cast<BYTE*>(const_cast<char*>(token.data()));
    entry.CredentialBlobSize = static_cast<DWORD>(token.size());
    if (!CredWriteW(&entry, 0)) throw std::runtime_error("Credential Manager unavailable");
}

void clear() {
    if (!CredDeleteW(target().c_str(), CRED_TYPE_GENERIC, 0) && GetLastError() != ERROR_NOT_FOUND)
        throw std::runtime_error("Credential Manager could not remove the token");
}
}
