#include "global_proxy.h"
#include <filesystem>
#include <cstdlib>
#include <fcntl.h>
#include <unistd.h>
namespace proxysettings {
std::string readSecret();
void writeSecret(const std::string&);
namespace fs=std::filesystem;
static fs::path marker(){
    auto home=std::getenv("HOME");if(!home || !*home) throw std::runtime_error("HOME not set");
#ifdef __APPLE__
    return fs::path(home)/"Library/Application Support/CodexQuotaBar/proxy.enabled";
#else
    auto state=std::getenv("XDG_STATE_HOME");return (state && *state?fs::path(state):fs::path(home)/".local/state")/"codex-quota-bar/proxy.enabled";
#endif
}
std::string load(){
    if(!fs::exists(marker())) return {};
    auto raw=readSecret(); if(raw.empty()) throw std::runtime_error("Proxy credentials unavailable");
    curlUrl(raw);return raw;
}
void save(const std::string& raw){
    curlUrl(raw);auto path=marker();
    if(raw.empty()) { if(fs::exists(path)){writeSecret({});fs::remove(path);}return; }
    fs::create_directories(path.parent_path());
    int fd=open(path.c_str(),O_CREAT|O_WRONLY|O_CLOEXEC|O_NOFOLLOW,0600);
    if(fd<0) throw std::runtime_error("Cannot enable proxy");
    close(fd);writeSecret(raw);
}
}
