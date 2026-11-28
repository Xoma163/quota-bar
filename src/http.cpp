#include "http.h"
#include "global_proxy.h"
#include "proxy_curl_win.h"
#include <windows.h>
#include <winhttp.h>
#include <memory>
#include <stdexcept>

namespace http {
namespace {
using Handle = std::unique_ptr<void, decltype(&WinHttpCloseHandle)>;
Handle checked(HINTERNET handle) {
    if (!handle) throw std::runtime_error("Network error");
    return Handle(handle, WinHttpCloseHandle);
}

struct Transfer {
    proxycurl::Handle ready{CreateEventW(nullptr, FALSE, FALSE, nullptr), CloseHandle};
    std::string body;
    char chunk[8192];
    DWORD status = 0, bytes = 0;
};

void CALLBACK completed(HINTERNET, DWORD_PTR context, DWORD status, void*, DWORD bytes) {
    auto transfer = reinterpret_cast<Transfer*>(context);
    if (!transfer) return;
    if (status == WINHTTP_CALLBACK_STATUS_HANDLE_CLOSING) {
        delete transfer;
    } else {
        transfer->status = status;
        transfer->bytes = bytes;
        SetEvent(transfer->ready.get());
    }
}

Response perform(const wchar_t* host, const wchar_t* path, const std::wstring& headers,
                 const std::string& body, std::size_t limit, bool release,const std::string* draft=nullptr) {
    const auto deadline = GetTickCount64() + 5000;
    std::wstring destination = host, target = path;
    INTERNET_PORT port = INTERNET_DEFAULT_HTTPS_PORT;
    DWORD access = WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY;
    const auto proxy = draft?*draft:proxysettings::load();
    if (!proxy.empty()) {
        auto url = L"https://" + destination + L":" + std::to_wstring(port) + target;
        return proxycurl::send(proxysettings::curlUrl(proxy), url, headers, body, limit, release, deadline);
    }
    auto session = checked(WinHttpOpen(L"QuotaBar/0.1", access, nullptr, nullptr, WINHTTP_FLAG_ASYNC));
    if (!WinHttpSetTimeouts(session.get(), 5000, 5000, 5000, 5000))
        throw std::runtime_error("Network error");
    auto connection = checked(WinHttpConnect(session.get(), destination.c_str(), port, 0));
    auto request = checked(WinHttpOpenRequest(connection.get(), body.empty() ? L"GET" : L"POST", target.c_str(),
                                              nullptr, nullptr, nullptr, WINHTTP_FLAG_SECURE));
    DWORD redirect = release ? WINHTTP_OPTION_REDIRECT_POLICY_DISALLOW_HTTPS_TO_HTTP : WINHTTP_OPTION_REDIRECT_POLICY_NEVER;
    DWORD disabled = WINHTTP_DISABLE_COOKIES | WINHTTP_DISABLE_AUTHENTICATION;
    if ((release || draft) && !WinHttpSetOption(request.get(), WINHTTP_OPTION_DISABLE_FEATURE, &disabled, sizeof disabled))
        throw std::runtime_error("Network error");
    if (!WinHttpSetOption(request.get(), WINHTTP_OPTION_REDIRECT_POLICY, &redirect, sizeof redirect))
        throw std::runtime_error("Network error");
    auto owner = std::make_unique<Transfer>();
    owner->body = body;
    auto context = reinterpret_cast<DWORD_PTR>(owner.get());
    if (!owner->ready || WinHttpSetStatusCallback(request.get(), completed,
            WINHTTP_CALLBACK_STATUS_SENDREQUEST_COMPLETE | WINHTTP_CALLBACK_STATUS_HEADERS_AVAILABLE |
            WINHTTP_CALLBACK_STATUS_READ_COMPLETE | WINHTTP_CALLBACK_STATUS_REQUEST_ERROR |
            WINHTTP_CALLBACK_STATUS_HANDLE_CLOSING, 0) == WINHTTP_INVALID_STATUS_CALLBACK ||
        !WinHttpSetOption(request.get(), WINHTTP_OPTION_CONTEXT_VALUE, &context, sizeof context))
        throw std::runtime_error("Network error");
    auto transfer = owner.release();
    auto wait = [&](BOOL started, DWORD expected) {
        const auto now = GetTickCount64();
        if (!started || now >= deadline || WaitForSingleObject(transfer->ready.get(),
                static_cast<DWORD>(deadline - now)) != WAIT_OBJECT_0 || transfer->status != expected ||
            GetTickCount64() >= deadline) throw std::runtime_error("Network error");
    };
    if (GetTickCount64() >= deadline) throw std::runtime_error("Network error");
    wait(WinHttpSendRequest(request.get(), headers.c_str(), static_cast<DWORD>(headers.size()),
            body.empty() ? nullptr : transfer->body.data(), static_cast<DWORD>(body.size()),
            static_cast<DWORD>(body.size()), context), WINHTTP_CALLBACK_STATUS_SENDREQUEST_COMPLETE);
    wait(WinHttpReceiveResponse(request.get(), nullptr), WINHTTP_CALLBACK_STATUS_HEADERS_AVAILABLE);
    DWORD status = 0, size = sizeof status;
    if (!WinHttpQueryHeaders(request.get(), WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                             nullptr, &status, &size, nullptr)) throw std::runtime_error("Invalid HTTP status");
    if (release && status != 200) throw std::runtime_error("Release download failed");
    Response response{static_cast<unsigned>(status), {}};
    for (;;) {
        wait(WinHttpReadData(request.get(), transfer->chunk, sizeof transfer->chunk, nullptr), WINHTTP_CALLBACK_STATUS_READ_COMPLETE);
        const auto bytes = transfer->bytes;
        if (!bytes) return response;
        if (bytes > limit - response.body.size()) throw std::runtime_error("Response too large");
        response.body.append(transfer->chunk, bytes);
    }
}
}

Response send(const wchar_t* host, const wchar_t* path, const std::wstring& headers, const std::string& body) {
    return perform(host, path, headers, body, 1024 * 1024, false);
}

std::string releaseAsset(const std::wstring& path, std::size_t limit) {
    constexpr wchar_t prefix[] = L"/Xoma163/quota-bar/releases/download/";
    constexpr std::size_t start = sizeof(prefix) / sizeof(*prefix) - 1;
    if (path.compare(0, start, prefix) != 0 || path.back() == L'/' ||
        path.find_first_not_of(L"abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-._~/+", start) != std::wstring::npos ||
        path.find(L"//", start - 1) != std::wstring::npos || path.find(L"/./", start - 1) != std::wstring::npos ||
        path.find(L"/../", start - 1) != std::wstring::npos || path.compare(path.size() - 2, 2, L"/.") == 0 ||
        path.compare(path.size() - 3, 3, L"/..") == 0)
        throw std::runtime_error("Invalid release asset path");
    return perform(L"github.com", path.c_str(), {}, {}, limit, true).body;
}

}
int proxysettings::probeStatus(const std::string& draft) {
    try {curlUrl(draft);} catch(...){return -1;}
    auto start=GetTickCount64();
    try {
        auto status=http::perform(L"chatgpt.com",L"/backend-api/wham/usage",{}, {},1024*1024,false,&draft).status;
        return static_cast<int>(status);
    } catch(...) {return GetTickCount64()-start>=5000?-2:0;}
}
bool proxysettings::test(const std::string& draft){auto s=probeStatus(draft);return s==200 || s==401;}
