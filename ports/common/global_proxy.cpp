#include "global_proxy.h"
#include <filesystem>
#include <cstdlib>
#include <fcntl.h>
#include <unistd.h>
#include <fstream>
#include <vector>
#include <cerrno>
namespace proxysettings {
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
    auto file=marker().parent_path()/"proxy.conf";
    if(!fs::exists(file)) {
        if(fs::exists(marker())) throw std::runtime_error("Re-enter the proxy in Settings");
        return {};
    }
    std::ifstream in(file,std::ios::binary);char buf[1025];in.read(buf,sizeof buf);
    if(!in.eof() || in.bad() || in.gcount()>1024) throw std::runtime_error("Cannot read proxy settings");
    std::string raw(buf,static_cast<size_t>(in.gcount()));
    curlUrl(raw);return raw;
}
void save(const std::string& raw){
    curlUrl(raw);auto path=marker().parent_path()/"proxy.conf";
    if(raw.empty()) {fs::remove(marker());fs::remove(path);return;}
    fs::create_directories(path.parent_path());
    std::string tmp=path.string()+".XXXXXX";int fd=mkstemp(tmp.data());
    if(fd<0) throw std::runtime_error("Cannot save proxy settings");
    bool ok=write(fd,raw.data(),raw.size())==static_cast<ssize_t>(raw.size());
    if(close(fd)!=0 || !ok || rename(tmp.c_str(),path.c_str())!=0){unlink(tmp.c_str());throw std::runtime_error("Cannot save proxy settings");}
    fs::remove(marker());
}
}
