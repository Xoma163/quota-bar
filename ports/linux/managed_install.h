#pragma once
#include <filesystem>
#include <cstdlib>
#include <sys/file.h>
#include <fcntl.h>
#include <unistd.h>
#include <cerrno>
#include <stdexcept>

namespace managed {
namespace fs=std::filesystem;
inline void unlinkOwnedLink(const fs::path& link,const fs::path& target) {
    if(!fs::is_symlink(link)) return;
    if((link.parent_path()/fs::read_symlink(link)).lexically_normal()==target && unlink(link.c_str()))
        throw std::runtime_error("Cannot unlink panel integration");
}
inline void removeInstallation() {
    fs::path home=std::getenv("HOME");
    auto xdg=std::getenv("XDG_DATA_HOME");
    auto data=xdg && *xdg ? fs::path(xdg) : home/".local/share";
    auto root=data/"quotabar", current=root/"current";
    if(!data.is_absolute() || fs::is_symlink(root) || !fs::is_symlink(current)) return;
    auto dir=fs::canonical(current);
    if(dir.parent_path()!=fs::canonical(root) || fs::canonical("/proc/self/exe")!=dir/"bin/codex-quota-bar") return;
    // Serialize with update-user.sh and never follow a substituted lock file.
    int lock=open((root/"update.lock").c_str(),O_CREAT|O_NOFOLLOW|O_RDWR|O_CLOEXEC,0600);
    if(lock<0 || flock(lock,LOCK_EX|LOCK_NB)) throw std::runtime_error("Update in progress");
    unlinkOwnedLink(home/".local/bin/codex-quota-bar",current/"bin/codex-quota-bar");
    unlinkOwnedLink(data/"gnome-shell/extensions/quota-bar@codexquotabar.local",current/"share/gnome");
    unlinkOwnedLink(data/"plasma/plasmoids/org.codexquotabar.panel",current/"share/plasma");
    for(auto name:{"share/gnome/extension.js","share/gnome/metadata.json","share/gnome/quotabar.svg",
        "share/plasma/metadata.json","share/plasma/contents/ui/main.qml","share/plasma/contents/images/quotabar.svg",
        "share/icons/hicolor/scalable/apps/org.codexquotabar.panel.svg","share/quotabar/update.pub",
        "share/quotabar/update-user.sh","share/quotabar/LICENSE","share/quotabar/picojson-NOTICE.txt",
        "INSTALL.md","INSTALL.ru.md","bin/codex-quota-bar"}) {
        auto path=dir/name;
        if(fs::weakly_canonical(path.parent_path())!=path.parent_path()) continue;
        if(unlink(path.c_str()) && errno!=ENOENT && errno!=EISDIR) throw std::runtime_error("Cannot remove package file");
    }
    for(auto name:{"share/plasma/contents/ui","share/plasma/contents/images","share/plasma/contents","share/plasma",
        "share/gnome","share/icons/hicolor/scalable/apps","share/icons/hicolor/scalable","share/icons/hicolor",
        "share/icons","share/quotabar","share","bin"}) {
        auto path=dir/name;
        if(fs::weakly_canonical(path)==path) rmdir(path.c_str()); // Keep nonempty directories.
    }
    fs::remove(current); rmdir(dir.c_str()); fs::remove(root/"update.lock"); rmdir(root.c_str()); close(lock);
}
}
