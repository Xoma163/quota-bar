#include "usage_command.h"

#include <chrono>
#include <stdexcept>
#include <string>

#ifdef _WIN32
#include <windows.h>
#include <sddl.h>
#include <atomic>
#include <climits>
#include <memory>
#include <type_traits>
#include <vector>
#else
#include <cerrno>
#include <csignal>
#include <fcntl.h>
#include <poll.h>
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace usagecmd {
namespace {
using Clock = std::chrono::steady_clock;
constexpr std::size_t outputLimit = 256 * 1024;

[[noreturn]] void fail() { throw std::runtime_error("Usage command failed"); }

void append(std::string& result, const char* bytes, std::size_t size) {
    if (size > outputLimit - result.size()) fail();
    result.append(bytes, size);
}

#ifdef _WIN32
struct Close {
    void operator()(HANDLE handle) const {
        if (handle != INVALID_HANDLE_VALUE) CloseHandle(handle);
    }
};
using Handle = std::unique_ptr<void, Close>;

std::wstring wideCommand(const std::string& command) {
    if (command.size() > INT_MAX) fail();
    auto length = static_cast<int>(command.size());
    auto size = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, command.data(), length, nullptr, 0);
    if (!size) fail();
    std::wstring wide(size, L'\0');
    if (!MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, command.data(), length, wide.data(), size)) fail();
    return wide;
}

struct BatchFile {
    std::wstring path;
    Handle reader;
    ~BatchFile() {
        reader.reset();
        if (!path.empty()) DeleteFileW(path.c_str());
    }

    void write(const std::wstring& script) {
        std::wstring lines = L"@echo off\r\n";
        for (std::size_t i = 0; i < script.size(); ++i) {
            if (script[i] == L'\r' || script[i] == L'\n') {
                lines += L"\r\n";
                if (script[i] == L'\r' && i + 1 < script.size() && script[i + 1] == L'\n') ++i;
            } else {
                lines += script[i];
            }
        }
        lines += L"\r\n";
        if (lines.size() > INT_MAX) fail();
        auto codePage = GetOEMCP();
        BOOL substituted = FALSE;
        auto flags = codePage == CP_UTF8 ? WC_ERR_INVALID_CHARS : WC_NO_BEST_FIT_CHARS;
        auto usedDefault = codePage == CP_UTF8 ? nullptr : &substituted;
        auto length = static_cast<int>(lines.size());
        auto size = WideCharToMultiByte(codePage, flags, lines.data(), length, nullptr, 0, nullptr, usedDefault);
        if (!size || substituted) fail();
        std::string bytes(size, '\0');
        if (!WideCharToMultiByte(codePage, flags, lines.data(), length, bytes.data(), size, nullptr, usedDefault) || substituted) fail();

        wchar_t temp[MAX_PATH];
        auto count = GetTempPathW(MAX_PATH, temp);
        if (!count || count >= MAX_PATH) fail();
        std::wstring directory(temp, count);
        if (directory.find_first_of(L"%\"\r\n") != directory.npos) fail();
        PSECURITY_DESCRIPTOR descriptor;
        if (!ConvertStringSecurityDescriptorToSecurityDescriptorW(L"D:P(A;;GA;;;OW)(A;;GA;;;SY)", SDDL_REVISION_1,
                &descriptor, nullptr)) fail();
        std::unique_ptr<void, decltype(&LocalFree)> descriptorCleanup(descriptor, LocalFree);
        SECURITY_ATTRIBUTES security{sizeof security, descriptor, FALSE};
        static std::atomic<unsigned> next{0};
        for (unsigned attempt = 0; attempt < 16; ++attempt) {
            auto name = directory + L"quotabar-usage-" + std::to_wstring(GetCurrentProcessId()) + L"-" +
                        std::to_wstring(next.fetch_add(1, std::memory_order_relaxed)) + L".cmd";
            Handle file(CreateFileW(name.c_str(), GENERIC_WRITE, FILE_SHARE_READ, &security, CREATE_NEW, FILE_ATTRIBUTE_TEMPORARY, nullptr));
            if (file.get() == INVALID_HANDLE_VALUE) {
                if (GetLastError() == ERROR_FILE_EXISTS) continue;
                fail();
            }
            path.swap(name);
            DWORD written;
            if (!WriteFile(file.get(), bytes.data(), static_cast<DWORD>(bytes.size()), &written, nullptr) || written != bytes.size()) fail();
            reader.reset(ReOpenFile(file.get(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, 0));
            if (reader.get() == INVALID_HANDLE_VALUE) fail();
            return;
        }
        fail();
    }
};

std::string runShell(const std::string& command, Clock::time_point deadline) {
    wchar_t system[MAX_PATH];
    auto size = GetSystemDirectoryW(system, MAX_PATH);
    if (!size || size >= MAX_PATH) fail();
    auto executable = std::wstring(system, size) + L"\\cmd.exe";
    auto script = wideCommand(command);
    BatchFile batch;
    if (script.find_first_of(L"\r\n") != script.npos) {
        batch.write(script);
        script = L"\"" + batch.path + L"\"";
    }
    auto args = L"cmd.exe /D /Q /V:OFF /S /C \"" + script + L"\"";

    SECURITY_ATTRIBUTES security{sizeof security, nullptr, TRUE};
    Handle input(CreateFileW(L"NUL", GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, &security, OPEN_EXISTING, 0, nullptr));
    Handle errors(CreateFileW(L"NUL", GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, &security, OPEN_EXISTING, 0, nullptr));
    if (input.get() == INVALID_HANDLE_VALUE || errors.get() == INVALID_HANDLE_VALUE) fail();
    HANDLE r, w;
    if (!CreatePipe(&r, &w, &security, 0)) fail();
    Handle reader(r), writer(w);
    if (!SetHandleInformation(r, HANDLE_FLAG_INHERIT, 0)) fail();

    Handle job(CreateJobObjectW(nullptr, nullptr));
    JOBOBJECT_EXTENDED_LIMIT_INFORMATION limits{};
    limits.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
    if (!job || !SetInformationJobObject(job.get(), JobObjectExtendedLimitInformation, &limits, sizeof limits)) fail();

    HANDLE inherited[]{input.get(), w, errors.get()};
    SIZE_T attributeSize = 0;
    InitializeProcThreadAttributeList(nullptr, 1, 0, &attributeSize);
    if (!attributeSize) fail();
    std::vector<unsigned char> storage(attributeSize);
    auto attributes = reinterpret_cast<LPPROC_THREAD_ATTRIBUTE_LIST>(storage.data());
    if (!InitializeProcThreadAttributeList(attributes, 1, 0, &attributeSize)) fail();
    std::unique_ptr<std::remove_pointer_t<LPPROC_THREAD_ATTRIBUTE_LIST>, decltype(&DeleteProcThreadAttributeList)>
        attributeCleanup(attributes, DeleteProcThreadAttributeList);
    if (!UpdateProcThreadAttribute(attributes, 0, PROC_THREAD_ATTRIBUTE_HANDLE_LIST, inherited, sizeof inherited, nullptr, nullptr)) fail();

    STARTUPINFOEXW startup{};
    startup.StartupInfo.cb = sizeof startup;
    startup.StartupInfo.dwFlags = STARTF_USESTDHANDLES;
    startup.StartupInfo.hStdInput = input.get();
    startup.StartupInfo.hStdOutput = w;
    startup.StartupInfo.hStdError = errors.get();
    startup.lpAttributeList = attributes;
    PROCESS_INFORMATION child{};
    if (Clock::now() >= deadline || !CreateProcessW(executable.c_str(), args.data(), nullptr, nullptr, TRUE,
            CREATE_NO_WINDOW | CREATE_SUSPENDED | EXTENDED_STARTUPINFO_PRESENT, nullptr, nullptr, &startup.StartupInfo, &child)) fail();
    Handle process(child.hProcess), thread(child.hThread);
    if (!AssignProcessToJobObject(job.get(), process.get())) {
        TerminateProcess(process.get(), 1);
        fail();
    }
    if (Clock::now() >= deadline || ResumeThread(thread.get()) == static_cast<DWORD>(-1)) fail();
    writer.reset();

    std::string result;
    bool eof = false;
    char buffer[8192];
    while (true) {
        if (Clock::now() >= deadline) fail();
        if (job) {
            auto state = WaitForSingleObject(process.get(), 0);
            if (state == WAIT_OBJECT_0) {
                DWORD exitCode;
                if (!GetExitCodeProcess(process.get(), &exitCode) || exitCode) fail();
                job.reset();
            } else if (state != WAIT_TIMEOUT) {
                fail();
            }
        }
        if (!eof) {
            DWORD available;
            if (!PeekNamedPipe(reader.get(), nullptr, 0, nullptr, &available, nullptr)) {
                if (GetLastError() != ERROR_BROKEN_PIPE) fail();
                eof = true;
            } else if (available) {
                DWORD received;
                auto count = available < sizeof buffer ? available : static_cast<DWORD>(sizeof buffer);
                if (!ReadFile(reader.get(), buffer, count, &received, nullptr) || !received) fail();
                append(result, buffer, received);
                continue;
            }
        }
        if (!job && eof) return result;
        Sleep(5);
    }
}
#else
struct Fd {
    int value = -1;
    ~Fd() { reset(); }
    void reset() { if (value >= 0) close(value); value = -1; }

    void normalize() {
        if (value < 0) fail();
        if (value < 3) {
            auto copy = fcntl(value, F_DUPFD_CLOEXEC, 3);
            if (copy < 0) fail();
            reset();
            value = copy;
        }
    }
};

struct Child {
    pid_t pid;
    bool killed = false;

    void stop() {
        if (!killed) {
            kill(pid, SIGKILL);
            kill(-pid, SIGKILL);
            killed = true;
        }
    }

    ~Child() {
        stop();
        while (waitpid(pid, nullptr, 0) == -1 && errno == EINTR) {}
    }
};

std::string runShell(const std::string& command, Clock::time_point deadline) {
    int fds[2];
#ifdef __linux__
    if (pipe2(fds, O_CLOEXEC) != 0) fail();
#else
    if (pipe(fds) != 0) fail();
#endif
    Fd reader{fds[0]}, writer{fds[1]}, null{open("/dev/null", O_RDWR | O_CLOEXEC)};
#ifndef __linux__
    if (fcntl(reader.value, F_SETFD, FD_CLOEXEC) < 0 || fcntl(writer.value, F_SETFD, FD_CLOEXEC) < 0) fail();
#endif
    reader.normalize();
    writer.normalize();
    null.normalize();
    if (fcntl(reader.value, F_SETFL, O_NONBLOCK) < 0 || Clock::now() >= deadline) fail();

    const char* script = command.c_str();
    auto pid = fork();
    if (pid < 0) fail();
    if (pid == 0) {
        if (setsid() < 0 || dup2(null.value, STDIN_FILENO) < 0 || dup2(writer.value, STDOUT_FILENO) < 0 ||
            dup2(null.value, STDERR_FILENO) < 0) _exit(127);
        execl("/bin/sh", "sh", "-c", script, static_cast<char*>(nullptr));
        _exit(127);
    }
    Child child{pid};
    writer.reset();
    null.reset();

    std::string result;
    bool exited = false, eof = false;
    char buffer[8192];
    while (true) {
        if (Clock::now() >= deadline) fail();
        if (!exited) {
            siginfo_t status{};
            if (waitid(P_PID, pid, &status, WEXITED | WNOHANG | WNOWAIT) < 0) {
                if (errno == EINTR) continue;
                fail();
            }
            exited = status.si_pid != 0;
            if (exited) {
                if (status.si_code != CLD_EXITED || status.si_status != 0) fail();
                child.stop();
            }
        }
        if (!eof) {
            auto count = ::read(reader.value, buffer, sizeof buffer);
            if (count > 0) {
                append(result, buffer, static_cast<std::size_t>(count));
                continue;
            }
            if (!count) eof = true;
            else if (errno == EINTR) continue;
            else if (errno != EAGAIN && errno != EWOULDBLOCK) fail();
        }
        if (exited && eof) return result;
        pollfd ready{reader.value, POLLIN, 0};
        if (poll(eof ? nullptr : &ready, eof ? 0 : 1, 5) < 0 && errno != EINTR) fail();
    }
}
#endif
}

std::string run(const std::string& command) {
    if (command.empty() || command.find('\0') != command.npos) fail();
    return runShell(command, Clock::now() + std::chrono::seconds(5));
}
}
