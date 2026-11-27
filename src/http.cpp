#include "http.h"
#include "route_win.h"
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

Response perform(const wchar_t* host, const wchar_t* path, const std::wstring& headers,
                 const std::string& body, std::size_t limit, bool release, const route::Config* draft = nullptr) {
    std::wstring destination = host, target = path, proxy;
    INTERNET_PORT port = INTERNET_DEFAULT_HTTPS_PORT;
    DWORD access = WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY;
    if (destination == L"auth.openai.com" || destination == L"chatgpt.com") {
        const auto config = draft ? *draft : routewin::load();
        const auto endpoint = route::parse(config);
        if (config.mode == "api") {
            destination.assign(endpoint.host.begin(), endpoint.host.end());
            port = endpoint.port;
            target.insert(0, std::wstring(endpoint.prefix.begin(), endpoint.prefix.end()));
        } else if (config.mode == "proxy") {
            access = WINHTTP_ACCESS_TYPE_NAMED_PROXY;
            proxy.assign(endpoint.host.begin(), endpoint.host.end());
            proxy += L":" + std::to_wstring(endpoint.port);
        }
    }
    auto session = checked(WinHttpOpen(L"QuotaBar/0.1", access, proxy.empty() ? nullptr : proxy.c_str(), nullptr, 0));
    if (!WinHttpSetTimeouts(session.get(), 8000, 8000, 10000, 15000) && release)
        throw std::runtime_error("Network error");
    auto connection = checked(WinHttpConnect(session.get(), destination.c_str(), port, 0));
    auto request = checked(WinHttpOpenRequest(connection.get(), body.empty() ? L"GET" : L"POST", target.c_str(),
                                              nullptr, nullptr, nullptr, WINHTTP_FLAG_SECURE));
    DWORD redirect = release ? WINHTTP_OPTION_REDIRECT_POLICY_DISALLOW_HTTPS_TO_HTTP : WINHTTP_OPTION_REDIRECT_POLICY_NEVER;
    DWORD disabled = WINHTTP_DISABLE_COOKIES | WINHTTP_DISABLE_AUTHENTICATION;
    if ((release || draft) && !WinHttpSetOption(request.get(), WINHTTP_OPTION_DISABLE_FEATURE, &disabled, sizeof disabled))
        throw std::runtime_error("Network error");
    DWORD autologon = WINHTTP_AUTOLOGON_SECURITY_LEVEL_HIGH;
    if (draft && !WinHttpSetOption(request.get(), WINHTTP_OPTION_AUTOLOGON_POLICY, &autologon, sizeof autologon))
        throw std::runtime_error("Network error");
    if (!WinHttpSetOption(request.get(), WINHTTP_OPTION_REDIRECT_POLICY, &redirect, sizeof redirect) ||
        !WinHttpSendRequest(request.get(), headers.c_str(), static_cast<DWORD>(headers.size()),
                            body.empty() ? nullptr : const_cast<char*>(body.data()), static_cast<DWORD>(body.size()),
                            static_cast<DWORD>(body.size()), 0) || !WinHttpReceiveResponse(request.get(), nullptr))
        throw std::runtime_error("Network error");
    DWORD status = 0, size = sizeof status;
    if (!WinHttpQueryHeaders(request.get(), WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                             nullptr, &status, &size, nullptr)) throw std::runtime_error("Invalid HTTP status");
    if (release && status != 200) throw std::runtime_error("Release download failed");
    Response response{static_cast<unsigned>(status), {}};
    if (draft) return response;
    char chunk[8192];
    DWORD bytes;
    for (;;) {
        if (!WinHttpReadData(request.get(), chunk, sizeof chunk, &bytes)) throw std::runtime_error("Network error");
        if (!bytes) return response;
        if (bytes > limit - response.body.size()) throw std::runtime_error("Response too large");
        response.body.append(chunk, bytes);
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

bool routewin::test(const route::Config& draft) {
    try {
        const auto status = http::perform(L"chatgpt.com", L"/backend-api/wham/usage", {}, {}, 0, false, &draft).status;
        return status == 200 || status == 401;
    } catch (const std::exception&) {
        return false;
    }
}
