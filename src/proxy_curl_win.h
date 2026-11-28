#pragma once

#include "http.h"
#include <windows.h>
#include <memory>
#include <stdexcept>
#include <thread>
#include <type_traits>
#include <vector>

namespace proxycurl {
[[noreturn]] inline void fail() { throw std::runtime_error("Network error"); }

inline std::string ascii(const std::wstring& value) {
    for (auto c : value) if (c > 127) fail();
    return {value.begin(), value.end()};
}

inline void option(std::string& config, const char* key, const std::string& value) {
    config += key;
    config += " = \"";
    for (unsigned char c : value) {
        if (c < 32 || c == 127) fail();
        if (c == '\\' || c == '"') config += '\\';
        config += static_cast<char>(c);
    }
    config += "\"\n";
}

using Handle = std::unique_ptr<void, decltype(&CloseHandle)>;

inline void pipe(Handle& reader, Handle& writer, SECURITY_ATTRIBUTES& security, bool childReads) {
    HANDLE r, w;
    if (!CreatePipe(&r, &w, &security, 0)) fail();
    reader.reset(r);
    writer.reset(w);
    if (!SetHandleInformation(childReads ? w : r, HANDLE_FLAG_INHERIT, 0)) fail();
}

inline http::Response send(const std::string& proxy, const std::wstring& url, const std::wstring& headers,
                           const std::string& body, std::size_t limit, bool release, ULONGLONG deadline) {
    if (proxy.size() > 16384 || url.size() > 16384 || headers.size() > 65536 || body.size() > 1048576 ||
        (proxy.rfind("http://", 0) != 0 && proxy.rfind("socks5h://", 0) != 0)) fail();
    std::string config = "silent\ngloboff\nproto = \"=https\"\nnoproxy = \"\"\nconnect-timeout = 5\nmax-time = 5\n"
                         "user-agent = \"QuotaBar/0.1\"\nwrite-out = \"%{http_code}\"\n";
    if (release) config += "location\nproto-redir = \"=https\"\nmax-redirs = 8\n";
    option(config, "proxy", proxy);
    option(config, "url", ascii(url));
    auto lines = ascii(headers);
    for (std::size_t pos = 0; pos < lines.size();) {
        auto end = lines.find("\r\n", pos);
        auto line = lines.substr(pos, end - pos);
        auto colon = line.find(':');
        if (!colon || colon == line.npos || line.find_first_not_of("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-") != colon) fail();
        option(config, "header", line);
        if (end == lines.npos) break;
        pos = end + 2;
    }
    if (!body.empty()) option(config, "data-raw", body);

    wchar_t system[MAX_PATH], windows[MAX_PATH];
    auto n = GetSystemDirectoryW(system, MAX_PATH), m = GetSystemWindowsDirectoryW(windows, MAX_PATH);
    if (!n || n >= MAX_PATH || !m || m >= MAX_PATH) fail();
    auto exe = std::wstring(system) + L"\\curl.exe";
    auto env = L"SystemRoot=" + std::wstring(windows);
    env.push_back(L'\0');
    wchar_t command[] = L"curl.exe --disable --config -";
    SECURITY_ATTRIBUTES security{sizeof security, nullptr, TRUE};
    Handle input(nullptr, CloseHandle), writer(nullptr, CloseHandle), reader(nullptr, CloseHandle), output(nullptr, CloseHandle);
    pipe(input, writer, security, true);
    pipe(reader, output, security, false);
    Handle errors(CreateFileW(L"NUL", GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, &security, OPEN_EXISTING, 0, nullptr), CloseHandle);
    if (errors.get() == INVALID_HANDLE_VALUE) fail();
    HANDLE inherited[]{input.get(), output.get(), errors.get()};
    SIZE_T size = 0;
    InitializeProcThreadAttributeList(nullptr, 1, 0, &size);
    if (!size) fail();
    std::vector<unsigned char> storage(size);
    auto attributes = reinterpret_cast<LPPROC_THREAD_ATTRIBUTE_LIST>(storage.data());
    if (!InitializeProcThreadAttributeList(attributes, 1, 0, &size)) fail();
    std::unique_ptr<std::remove_pointer_t<LPPROC_THREAD_ATTRIBUTE_LIST>, decltype(&DeleteProcThreadAttributeList)>
        cleanup(attributes, DeleteProcThreadAttributeList);
    if (!UpdateProcThreadAttribute(attributes, 0, PROC_THREAD_ATTRIBUTE_HANDLE_LIST, inherited, sizeof inherited, nullptr, nullptr)) fail();
    STARTUPINFOEXW startup{};
    startup.StartupInfo.cb = sizeof startup;
    startup.StartupInfo.dwFlags = STARTF_USESTDHANDLES;
    startup.StartupInfo.hStdInput = input.get();
    startup.StartupInfo.hStdOutput = output.get();
    startup.StartupInfo.hStdError = errors.get();
    startup.lpAttributeList = attributes;
    PROCESS_INFORMATION child{};
    if (!CreateProcessW(exe.c_str(), command, nullptr, nullptr, TRUE,
                        CREATE_NO_WINDOW | EXTENDED_STARTUPINFO_PRESENT | CREATE_UNICODE_ENVIRONMENT,
                        env.data(), system, &startup.StartupInfo, &child)) fail();
    Handle process(child.hProcess, CloseHandle);
    CloseHandle(child.hThread);
    input.reset();
    output.reset();
    std::thread watchdog;
    std::string result;
    try {
        watchdog = std::thread([&] {
            const auto now = GetTickCount64();
            if (now >= deadline || WaitForSingleObject(process.get(), static_cast<DWORD>(deadline - now)) != WAIT_OBJECT_0)
                TerminateProcess(process.get(), 1);
        });
        DWORD count;
        if (!WriteFile(writer.get(), config.data(), static_cast<DWORD>(config.size()), &count, nullptr) || count != config.size()) fail();
        writer.reset();
        char chunk[16384];
        while (ReadFile(reader.get(), chunk, sizeof chunk, &count, nullptr)) {
            result.append(chunk, count);
            if (result.size() > 3 && result.size() - 3 > limit) throw std::runtime_error("Response too large");
        }
        if (GetLastError() != ERROR_BROKEN_PIPE) fail();
        watchdog.join();
    } catch (...) {
        TerminateProcess(process.get(), 1);
        if (watchdog.joinable()) watchdog.join();
        throw;
    }
    DWORD exitCode;
    if (GetTickCount64() >= deadline || !GetExitCodeProcess(process.get(), &exitCode) || exitCode || result.size() < 3) fail();
    auto digits = result.substr(result.size() - 3);
    if (digits.find_first_not_of("0123456789") != digits.npos || digits[0] < '1' || digits[0] > '5') fail();
    unsigned status = static_cast<unsigned>(std::stoi(digits));
    if (release && status != 200) throw std::runtime_error("Release download failed");
    result.resize(result.size() - 3);
    return {status, std::move(result)};
}
}
