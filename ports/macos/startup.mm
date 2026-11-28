#include "startup.h"

#import <Foundation/Foundation.h>
#import <ServiceManagement/ServiceManagement.h>

#include <cerrno>
#include <fcntl.h>
#include <limits.h>
#include <stdio.h>
#include <sys/stat.h>
#include <unistd.h>

namespace {
using macstartup::State;

NSString* const bundleId = @"org.codexquotabar.widget";
NSString* const agentLabel = @"org.codexquotabar.widget.startup";
constexpr char agentFile[] = "org.codexquotabar.widget.startup.plist";

struct Fd {
    int value;
    ~Fd() { if (value >= 0) close(value); }
};

NSString* installedExecutable() {
    if (getuid() == 0 || geteuid() != getuid()) return nil;
    NSBundle* bundle = NSBundle.mainBundle;
    NSString* path = bundle.bundlePath;
    if (![path isEqualToString:@"/Applications/QuotaBar.app"] &&
        ![path isEqualToString:[NSHomeDirectory() stringByAppendingPathComponent:@"Applications/QuotaBar.app"]]) return nil;
    if (![bundle.bundleIdentifier isEqualToString:bundleId] ||
        ![path isEqualToString:bundle.bundleURL.URLByResolvingSymlinksInPath.path]) return nil;
    NSString* executable = [path stringByAppendingPathComponent:@"Contents/MacOS/QuotaBar"];
    NSURL* url = bundle.executableURL;
    if (![url.path isEqualToString:executable] ||
        ![url.URLByResolvingSymlinksInPath.path isEqualToString:executable]) return nil;
    struct stat info;
    const char* file = executable.fileSystemRepresentation;
    if (!file || lstat(file, &info) != 0 || !S_ISREG(info.st_mode) || access(file, X_OK) != 0) return nil;
    return executable;
}

bool owned(struct stat const& info) {
    return info.st_uid == getuid() && !(info.st_mode & (S_IWGRP | S_IWOTH));
}

bool ownedDirectory(int fd) {
    struct stat info;
    return fd >= 0 && fstat(fd, &info) == 0 && S_ISDIR(info.st_mode) && owned(info);
}

NSDictionary* agentSpec(NSString* executable) {
    return @{@"Label": agentLabel, @"ProgramArguments": @[executable], @"RunAtLoad": @YES,
             @"LimitLoadToSessionType": @"Aqua"};
}

enum class LegacyAction { Inspect, Add, Remove };

State legacy(NSString* executable, LegacyAction action) {
    constexpr int dirFlags = O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC;
    char homePath[PATH_MAX];
    if (![NSHomeDirectory() getFileSystemRepresentation:homePath maxLength:sizeof(homePath)]) return State::Unavailable;
    Fd home{open(homePath, dirFlags)};
    if (!ownedDirectory(home.value)) return State::Unavailable;
    Fd library{openat(home.value, "Library", dirFlags)};
    if (library.value < 0 && errno == ENOENT && action != LegacyAction::Add) return State::Off;
    if (!ownedDirectory(library.value)) return State::Unavailable;
    Fd dir{openat(library.value, "LaunchAgents", dirFlags)};
    if (dir.value < 0 && errno == ENOENT) {
        if (action != LegacyAction::Add) return State::Off;
        if (mkdirat(library.value, "LaunchAgents", 0700) != 0 && errno != EEXIST) return State::Unavailable;
        dir.value = openat(library.value, "LaunchAgents", dirFlags);
    }
    if (!ownedDirectory(dir.value)) return State::Unavailable;

    struct stat entry;
    if (fstatat(dir.value, agentFile, &entry, AT_SYMLINK_NOFOLLOW) == 0) {
        if (!S_ISREG(entry.st_mode) || !owned(entry) || entry.st_nlink != 1) return State::Unavailable;
        Fd fd{openat(dir.value, agentFile, O_RDONLY | O_NOFOLLOW | O_NONBLOCK | O_CLOEXEC)};
        struct stat info;
        char bytes[4096];
        if (fd.value < 0 || fstat(fd.value, &info) != 0 || !S_ISREG(info.st_mode) || !owned(info) ||
            info.st_dev != entry.st_dev || info.st_ino != entry.st_ino || info.st_nlink != 1 ||
            info.st_size <= 0 || info.st_size > static_cast<off_t>(sizeof(bytes))) return State::Unavailable;
        size_t length = static_cast<size_t>(info.st_size);
        for (size_t used = 0; used < length;) {
            ssize_t count = read(fd.value, bytes + used, length - used);
            if (count < 0 && errno == EINTR) continue;
            if (count <= 0) return State::Unavailable;
            used += static_cast<size_t>(count);
        }
        NSData* data = [NSData dataWithBytes:bytes length:length];
        id plist = [NSPropertyListSerialization propertyListWithData:data options:NSPropertyListImmutable
                                                             format:nullptr error:nullptr];
        if (![agentSpec(executable) isEqual:plist]) return State::Unavailable;
        if (action != LegacyAction::Remove) return State::On;
        if (fstatat(dir.value, agentFile, &entry, AT_SYMLINK_NOFOLLOW) != 0 ||
            entry.st_dev != info.st_dev || entry.st_ino != info.st_ino || !owned(entry) || entry.st_nlink != 1)
            return State::Unavailable;
        return unlinkat(dir.value, agentFile, 0) == 0 ? State::Off : State::Unavailable;
    }
    if (errno != ENOENT) return State::Unavailable;
    if (action != LegacyAction::Add) return State::Off;

    NSData* data = [NSPropertyListSerialization dataWithPropertyList:agentSpec(executable)
                             format:NSPropertyListXMLFormat_v1_0 options:0 error:nullptr];
    if (!data.length) return State::Unavailable;
    NSString* temporary = [@".quotabar-startup-" stringByAppendingString:NSUUID.UUID.UUIDString];
    char name[128];
    if (![temporary getFileSystemRepresentation:name maxLength:sizeof(name)]) return State::Unavailable;
    Fd fd{openat(dir.value, name, O_WRONLY | O_CREAT | O_EXCL | O_NOFOLLOW | O_CLOEXEC, 0600)};
    if (fd.value < 0) return State::Unavailable;
    const auto* bytes = static_cast<const char*>(data.bytes);
    size_t used = 0;
    while (used < data.length) {
        ssize_t count = write(fd.value, bytes + used, data.length - used);
        if (count < 0 && errno == EINTR) continue;
        if (count <= 0) break;
        used += static_cast<size_t>(count);
    }
    if (used == data.length && fsync(fd.value) == 0 &&
        renameatx_np(dir.value, name, dir.value, agentFile, RENAME_EXCL) == 0) return State::On;
    unlinkat(dir.value, name, 0);
    return State::Unavailable;
}
}

macstartup::State macstartup::state() {
    NSString* executable = installedExecutable();
    if (!executable) return State::Unavailable;
    if (@available(macOS 13.0, *)) {
        switch (SMAppService.mainAppService.status) {
            case SMAppServiceStatusEnabled: return State::On;
            case SMAppServiceStatusRequiresApproval: return State::RequiresApproval;
            case SMAppServiceStatusNotRegistered:
                return legacy(executable, LegacyAction::Inspect) == State::On ? State::On : State::Off;
            case SMAppServiceStatusNotFound:
                return legacy(executable, LegacyAction::Inspect) == State::On ? State::On : State::Unavailable;
        }
        return State::Unavailable;
    }
    return legacy(executable, LegacyAction::Inspect);
}

bool macstartup::set(bool enabled) {
    NSString* executable = installedExecutable();
    if (!executable) return false;
    if (@available(macOS 13.0, *)) {
        SMAppService* service = SMAppService.mainAppService;
        if (!enabled) {
            bool legacyRemoved = legacy(executable, LegacyAction::Remove) == State::Off;
            SMAppServiceStatus status = service.status;
            bool serviceRemoved = status == SMAppServiceStatusNotRegistered || status == SMAppServiceStatusNotFound ||
                                  [service unregisterAndReturnError:nullptr];
            return serviceRemoved && legacyRemoved;
        }
        SMAppServiceStatus status = service.status;
        if (status != SMAppServiceStatusEnabled && status != SMAppServiceStatusRequiresApproval) {
            [service registerAndReturnError:nullptr];
            status = service.status;
        }
        if (status == SMAppServiceStatusEnabled) {
            legacy(executable, LegacyAction::Remove);
            return true;
        }
        return status == SMAppServiceStatusRequiresApproval;
    }
    return legacy(executable, enabled ? LegacyAction::Add : LegacyAction::Remove) ==
           (enabled ? State::On : State::Off);
}
