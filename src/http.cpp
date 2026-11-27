#include "http.h"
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
}

Response send(const wchar_t* host, const wchar_t* path, const std::wstring& headers, const std::string& body) {
    auto session = checked(WinHttpOpen(L"QuotaBar/0.1", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, nullptr, nullptr, 0));
    WinHttpSetTimeouts(session.get(), 8000, 8000, 10000, 15000);
    auto connection = checked(WinHttpConnect(session.get(), host, INTERNET_DEFAULT_HTTPS_PORT, 0));
    auto request = checked(WinHttpOpenRequest(connection.get(), body.empty() ? L"GET" : L"POST", path,
                                              nullptr, nullptr, nullptr, WINHTTP_FLAG_SECURE));
    DWORD redirect = WINHTTP_OPTION_REDIRECT_POLICY_NEVER;
    if (!WinHttpSetOption(request.get(), WINHTTP_OPTION_REDIRECT_POLICY, &redirect, sizeof redirect) ||
        !WinHttpSendRequest(request.get(), headers.c_str(), static_cast<DWORD>(headers.size()),
                            body.empty() ? nullptr : const_cast<char*>(body.data()), static_cast<DWORD>(body.size()),
                            static_cast<DWORD>(body.size()), 0) || !WinHttpReceiveResponse(request.get(), nullptr))
        throw std::runtime_error("Network error");
    DWORD status = 0, size = sizeof status;
    if (!WinHttpQueryHeaders(request.get(), WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                             nullptr, &status, &size, nullptr)) throw std::runtime_error("Invalid HTTP status");
    Response response{static_cast<unsigned>(status), {}};
    char chunk[8192];
    DWORD bytes;
    for (;;) {
        if (!WinHttpReadData(request.get(), chunk, sizeof chunk, &bytes)) throw std::runtime_error("Network error");
        if (!bytes) return response;
        response.body.append(chunk, bytes);
        if (response.body.size() > 1024 * 1024) throw std::runtime_error("Response too large");
    }
}

}
