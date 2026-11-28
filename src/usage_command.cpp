#include "usage_command.h"
#include "json.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <limits>
#ifdef _WIN32
#include <windows.h>
#else
#include <unistd.h>
#endif

namespace usagecmd {
namespace {
namespace fs=std::filesystem;
constexpr size_t maxScript=8192;
[[noreturn]] void invalid(){throw std::runtime_error("Invalid usage command data");}
fs::path path(){
#ifdef _WIN32
    wchar_t name[32768];auto n=GetModuleFileNameW(nullptr,name,32768);
    if(!n || n==32768) invalid();
    return std::wstring(name,n)+L".usage-command.json";
#else
    auto home=std::getenv("HOME");if(!home || !*home) invalid();
#ifdef __APPLE__
    return fs::path(home)/"Library/Application Support/CodexQuotaBar/usage-command.json";
#else
    auto state=std::getenv("XDG_STATE_HOME");
    return (state && *state?fs::path(state):fs::path(home)/".local/state")/"codex-quota-bar/usage-command.json";
#endif
#endif
}
void validate(const Config& c){
    if(c.text.size()>maxScript || c.text.find('\0')!=c.text.npos ||
       (c.enabled && c.text.find_first_not_of(" \t\r\n")==c.text.npos)) invalid();
}
bool present(const json::Value& v){return !v.is<picojson::null>();}
int number(const json::Value& v,int upper){
    if(!v.is<double>()) invalid();auto n=v.get<double>();
    if(!std::isfinite(n) || n<0 || n>upper || std::floor(n)!=n) invalid();return static_cast<int>(n);
}
std::time_t date(const json::Value& v){
    if(v.is<double>()){
        auto n=v.get<double>();if(!std::isfinite(n) || n<0 || n>253402300799.0 || n>static_cast<double>(std::numeric_limits<std::time_t>::max()) || std::floor(n)!=n) invalid();
        return static_cast<std::time_t>(n);
    }
    if(!v.is<std::string>()) invalid();const auto& s=v.get<std::string>();
    if(s.size()!=20 || s[4]!='-' || s[7]!='-' || s[10]!='T' || s[13]!=':' || s[16]!=':' || s[19]!='Z') invalid();
    auto part=[&](size_t pos,size_t n){int out=0;while(n--){char c=s[pos++];if(c<'0'||c>'9') invalid();out=out*10+c-'0';}return out;};
    std::tm t{};t.tm_year=part(0,4)-1900;t.tm_mon=part(5,2)-1;t.tm_mday=part(8,2);
    t.tm_hour=part(11,2);t.tm_min=part(14,2);t.tm_sec=part(17,2);auto before=t;
#ifdef _WIN32
    auto value=_mkgmtime(&t);
#else
    auto value=timegm(&t);
#endif
    if(value<0 || t.tm_year!=before.tm_year || t.tm_mon!=before.tm_mon || t.tm_mday!=before.tm_mday ||
       t.tm_hour!=before.tm_hour || t.tm_min!=before.tm_min || t.tm_sec!=before.tm_sec) invalid();
    return value;
}
std::optional<quota::Window> window(const json::Value& v){
    if(!present(v)) return {};if(!v.is<picojson::object>()) invalid();
    const auto& used=v.get("usedPercent");
    const auto& reset=v.get("resetsAt");
    if(!present(used)) return {};
    return quota::Window{100-number(used,100),present(reset)?date(reset):0};
}
std::string label(const json::Value& v){
    if(!present(v)) return {};if(!v.is<std::string>()) invalid();const auto& s=v.get<std::string>();
    if(s.size()>512) invalid();for(unsigned char c:s) if(c<32 || c==127) invalid();return s;
}
}
Config load(){
    auto file=path();if(!fs::exists(file)) return {};
    std::ifstream in(file,std::ios::binary);std::string buf(6*maxScript+128,'\0');
    in.read(buf.data(),buf.size());if(!in.eof() || in.bad()) invalid();buf.resize(static_cast<size_t>(in.gcount()));
    auto root=json::parse(buf);const auto& enabled=root.get("enabled");const auto& text=root.get("text");
    if(!enabled.is<bool>() || !text.is<std::string>()) invalid();
    Config c{enabled.get<bool>(),text.get<std::string>()};validate(c);return c;
}
void save(const Config& c){
    validate(c);auto file=path();fs::create_directories(file.parent_path());
    auto text=json::Value(picojson::object{{"enabled",json::Value(c.enabled)},{"text",json::Value(c.text)}}).serialize();
#ifdef _WIN32
    auto tmp=file;tmp+=L"."+std::to_wstring(GetCurrentProcessId())+L".tmp";
    try {
        std::ofstream out(tmp,std::ios::binary|std::ios::trunc);out.write(text.data(),text.size());out.close();
        if(!out || !MoveFileExW(tmp.c_str(),file.c_str(),MOVEFILE_REPLACE_EXISTING)) invalid();
    } catch(...) {std::error_code ec;fs::remove(tmp,ec);throw;}
#else
    auto tmp=file.string()+".XXXXXX";int fd=mkstemp(tmp.data());if(fd<0) invalid();
    bool ok=write(fd,text.data(),text.size())==static_cast<ssize_t>(text.size());
    if(close(fd)!=0 || !ok || rename(tmp.c_str(),file.c_str())!=0){unlink(tmp.c_str());invalid();}
#endif
}
void clear(){fs::remove(path());}
quota::Snapshot parse(const std::string& output){
    auto root=json::parse(output);quota::Snapshot out;
    const auto& windows=root.get("windows");
    if(present(windows)) {
        if(!windows.is<picojson::array>()) invalid();
        for(const auto& item:windows.get<picojson::array>()) {
            if(!present(item)) continue;
            if(!item.is<picojson::object>()) invalid();
            const auto& duration=item.get("windowDurationMins");
            if(!present(duration)) continue;
            const auto mins=number(duration,std::numeric_limits<int>::max());
            auto* target=mins==10080?&out.weekly:mins==300?&out.fiveHour:nullptr;
            if(!target) continue;
            auto value=window(item);
            if(!value) continue;
            if(*target) invalid();
            *target=value;
        }
    }
    const auto& observed=root.get("observed_at");if(present(observed)) out.observedAt=date(observed);
    const auto& account=root.get("account");
    if(present(account)){
        if(!account.is<picojson::object>()) invalid();
        out.email=label(account.get("email"));
    }
    const auto& resets=root.get("resets");
    if(present(resets)) {
        if(!resets.is<picojson::object>()) invalid();
        const auto& credits=resets.get("availableCount");
        if(present(credits)) out.resetCredits=number(credits,std::numeric_limits<int>::max());
        const auto& expiry=resets.get("expiresAt");
        if(present(expiry)) {
            if(!expiry.is<picojson::array>()) invalid();
            out.resetExpiries.emplace();
            for(const auto& item:expiry.get<picojson::array>()) out.resetExpiries->push_back(present(item)?std::optional<std::time_t>(date(item)):std::nullopt);
        }
    }
    const auto& failed=root.get("reset_details_failed");
    if(present(failed)){if(!failed.is<bool>()) invalid();out.resetDetailsFailed=failed.get<bool>();}
    return out;
}
quota::Snapshot read(){auto c=load();if(!c.enabled) invalid();return parse(run(c.text));}
}
