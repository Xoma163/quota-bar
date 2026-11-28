#include "global_proxy.h"
#include <arpa/inet.h>
#include <csignal>
#include <cstdio>
#include <cstring>
#include <sys/socket.h>
#include <sys/wait.h>
#include <unistd.h>

static bool negotiate(int fd) {
    unsigned char greeting[2], methods[255];
    if (recv(fd, greeting, 2, MSG_WAITALL) != 2 || greeting[0] != 5 || !greeting[1] ||
        recv(fd, methods, greeting[1], MSG_WAITALL) != greeting[1] ||
        !std::memchr(methods, 2, greeting[1])) {
        std::fputs("Missing SOCKS5 username/password method\n", stderr);
        return false;
    }
    auto expect = [fd](const char* bytes, size_t size) {
        char received[64];
        return size <= sizeof received && recv(fd, received, size, MSG_WAITALL) == ssize_t(size) &&
               std::memcmp(received, bytes, size) == 0;
    };
    constexpr char auth[] = "\x01\x04user\x08password";
    if (send(fd, "\x05\x02", 2, 0) != 2 || !expect(auth, sizeof auth - 1)) {
        std::fputs("Incorrect SOCKS5 credentials frame\n", stderr);
        return false;
    }
    constexpr char connect[] = "\x05\x01\x00\x03\x0b" "chatgpt.com" "\x01\xbb";
    if (send(fd, "\x01\x00", 2, 0) != 2 || !expect(connect, sizeof connect - 1)) {
        std::fputs("Expected domain CONNECT for chatgpt.com:443\n", stderr);
        return false;
    }
    return send(fd, "\x05\x02\x00\x01\x00\x00\x00\x00\x00\x00", 10, 0) == 10;
}

int main() {
    alarm(10);
    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    int listener = socket(AF_INET, SOCK_STREAM, 0);
    socklen_t len = sizeof addr;
    if (listener < 0 || bind(listener, reinterpret_cast<sockaddr*>(&addr), len) ||
        listen(listener, 1) || getsockname(listener, reinterpret_cast<sockaddr*>(&addr), &len)) return 1;
    const auto endpoint = "user:password@127.0.0.1:" + std::to_string(ntohs(addr.sin_port));
    const auto draft = "socks5://" + endpoint;
    if (proxysettings::curlUrl(draft) != "socks5h://" + endpoint) return 1;
    pid_t client = fork();
    if (client < 0) return 1;
    if (client == 0) {
        alarm(8);
        close(listener);
        _exit(proxysettings::test(draft) ? 1 : 0);
    }
    int fd = accept(listener, nullptr, nullptr);
    close(listener);
    bool negotiated = fd >= 0 && negotiate(fd);
    if (fd >= 0) close(fd);
    int status = 0;
    return waitpid(client, &status, 0) == client && WIFEXITED(status) &&
           WEXITSTATUS(status) == 0 && negotiated ? 0 : 1;
}
