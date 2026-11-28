#include "account.h"
#include "desktop.h"
#include "json.h"
#include "language.h"
#include "indicator.h"
#include "usage_health.h"
#include "account_label.h"
#include "poll_interval.h"
#include "release.h"
#include "settings_model.h"
#include "vault.h"
#include "providers/codex/device_page.h"
#include "http.h"
#include "usage_command.h"
#include <algorithm>
#include <chrono>
#include <csignal>
#include <sys/wait.h>
#include <spawn.h>
#include <cerrno>
#ifndef __APPLE__
#include "../linux/managed_install.h"
#endif
#include <sys/file.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <unistd.h>
#include <codecvt>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <locale>

namespace fs = std::filesystem;
extern char** environ;
using Object = picojson::object;
using Value = json::Value;

namespace {
const char* executable;
// The separate process can be stopped even if DNS or the remote endpoint hangs.
bool boundedSignOut() {
    pid_t child;
    char worker[]="--uninstall-logout-worker";
    char* args[]={const_cast<char*>(executable),worker,nullptr};
    auto deadline=std::chrono::steady_clock::now()+std::chrono::seconds(5);
    if(posix_spawnp(&child,executable,nullptr,nullptr,args,environ)!=0) return false;
    while(std::chrono::steady_clock::now()<deadline) {
        int status; auto result=waitpid(child,&status,WNOHANG);
        if(result==child) return WIFEXITED(status) && WEXITSTATUS(status)==0;
        if(result<0 && errno!=EINTR) return false;
        usleep(10000);
    }
    kill(child,SIGKILL);
    while(waitpid(child,nullptr,0)<0 && errno==EINTR) {}
    return false;
}
bool privateDisplay() { auto v=std::getenv("QUOTABAR_PRIVACY"); return v && std::string_view(v)=="1"; }
std::string utf8(const std::wstring& s) { return std::wstring_convert<std::codecvt_utf8<wchar_t>>{}.to_bytes(s); }
long number(const Object& state, const char* key, long fallback = 0) {
    auto it = state.find(key);
    return it != state.end() && it->second.is<double>() ? static_cast<long>(it->second.get<double>()) : fallback;
}
void put(Object& state, const char* key, long n) { state[key] = Value(static_cast<double>(n)); }

fs::path stateDir() {
    const char* home = std::getenv("HOME");
    if (!home || !*home) throw std::runtime_error("HOME not set");
#ifdef __APPLE__
    return fs::path(home) / "Library/Application Support/CodexQuotaBar";
#else
    auto xdg = std::getenv("XDG_STATE_HOME");
    return (xdg && *xdg ? fs::path(xdg) : fs::path(home) / ".local/state") / "codex-quota-bar";
#endif
}

Object readState(const fs::path& file) {
    if (!fs::exists(file)) return {};
    std::ifstream in(file);
    std::string text{std::istreambuf_iterator<char>(in), {}};
    return json::parse(text).get<Object>();
}
void writeState(const fs::path& path, const Object& state) {
    auto temp = path.string() + ".new";
    std::ofstream out(temp);
    out << Value(state).serialize();
    out.close();
    if (!out) throw std::runtime_error("Cannot save quota state");
    fs::rename(temp, path);
}

void record(Object& state, const quota::Snapshot& snapshot, std::time_t now) {
    auto set = [&](const char* percent, const char* reset, std::optional<quota::Window> w) {
        put(state, percent, w ? w->remaining : -1);
        put(state, reset, w ? w->reset : 0);
    };
    set("week", "weekReset", snapshot.weekly);
    set("five", "fiveReset", snapshot.fiveHour);
    put(state, "credits", snapshot.resetCredits.value_or(-1));
    state["resetExpiries"]=Value();
    if(snapshot.resetExpiries) {
        picojson::array dates;
        for(const auto& expiry:*snapshot.resetExpiries)
            dates.push_back(expiry ? Value(static_cast<double>(*expiry)) : Value());
        state["resetExpiries"]=Value(std::move(dates));
    }
    state["email"]=Value(privateDisplay()?std::string{}:snapshot.email);
    state.erase("nickname");
    put(state, "updated", now);
    put(state, "failed", 0);
}

Object view(const Object& state, std::time_t now, bool busy, bool commandMode=false) {
    auto mode = language::mode(number(state, "language"));
    bool ru = language::russian(mode, desktop::russian());
    bool five = number(state, "week", -1) < 0 || (number(state, "short") && number(state, "five", -1) >= 0);
    auto stringValue=[&](const char* key, std::string fallback) { auto it=state.find(key); return it!=state.end() && it->second.is<std::string>() ? it->second.get<std::string>() : fallback; };
    const auto limit=stringValue("LIMIT",five?"five":"weekly"), format=stringValue("FORMAT","timer");
    quota::Snapshot snapshot;
    if(number(state,"five",-1)>=0) snapshot.fiveHour=quota::Window{int(number(state,"five")),number(state,"fiveReset")};
    if(number(state,"week",-1)>=0) snapshot.weekly=quota::Window{int(number(state,"week")),number(state,"weekReset")};
    indicator::Style style;
    style.limits=limit=="both"?indicator::Limits::Both:limit=="five"?indicator::Limits::FiveHour:indicator::Limits::Weekly;
    style.format=format=="percent"?indicator::Format::Percent:format=="time"?indicator::Format::Time:format=="date"?indicator::Format::Date:indicator::Format::Countdown;
    auto label=std::wstring_convert<std::codecvt_utf8<wchar_t>>{}.to_bytes(indicator::label(snapshot,style,now,ru).full);
    const int interval=polling::validated(number(state,"interval",10));
    auto updated = static_cast<std::time_t>(number(state, "updated"));
    std::string info;
    if (state.count("updated")) {
        char time[32]{};
        std::strftime(time, sizeof time, "%H:%M", std::localtime(&updated));
        info = std::string(ru ? "Данные на " : "Updated at ") + time;
    } else if (commandMode) info = ru ? "Нет данных от команды" : "No usage data from command";
    else info = ru ? "Войдите для просмотра лимитов" : "Sign in to see usage";
    if (number(state, "failed")) info += " · "+(commandMode ?
        std::string(ru?"Не удалось получить лимиты из команды":"Could not read usage from command") :
        utf8(health::reason(static_cast<health::Failure>(number(state,"failure",health::Other)),ru)));
    if (busy) info += " …";
    if(number(state,"notificationFailed")) info+=ru?" · Не удалось показать уведомление. Проверьте службу уведомлений.":" · Notification failed. Check your desktop notification service.";
    if(number(state,"resetDetailsFailed")) info+=ru?" · Подробности сбросов недоступны.":" · Reset details unavailable.";
    Object out{{"label", Value(label)}, {"status", Value(info)},
               {"stale", Value(!state.count("updated") || number(state, "failed") != 0 || now - updated > interval*60+60)},
               {"both", Value(number(state, "week", -1) >= 0 && number(state, "five", -1) >= 0)},
               {"short", Value(five)}, {"busy", Value(busy)}};
    put(out, "threshold", number(state, "threshold", -1));
    put(out, "language", static_cast<int>(mode));
    out["russian"] = Value(ru);
    out["THEME"]=Value(stringValue("THEME","system"));
    out["preview"]=Value(utf8(indicator::preview(snapshot,style,now,ru)));
    const auto& provider = account::activeProvider();
    out["providerId"] = Value(std::string(provider.id));
    out["providerHeading"] = Value(std::string(provider.menuHeading));
    out["usageUrl"] = Value(std::string(provider.usageUrl));
    const bool signedIn = !commandMode && number(state, "signedIn") != 0;
    out["signedIn"] = Value(signedIn);
    out["commandMode"] = Value(commandMode);
    out["usageAvailable"] = Value(commandMode ? bool(snapshot.fiveHour || snapshot.weekly) : signedIn);
    out["needsLogin"] = Value(!commandMode && number(state,"failed") && number(state,"failure")==health::Auth);
    auto email=stringValue("email","");
    out["accountLabel"]=Value(commandMode ? (privateDisplay()?"user@example.com":email.empty()?(ru?"Источник: команда":"Source: command"):email) :
        identity::menuAccount(provider.name,signedIn,privateDisplay(),ru,email));
    const auto credits=number(state,"credits",-1);
    put(out,"credits",credits);
    picojson::array creditDetails;
    const auto dates=state.find("resetExpiries");
    if(credits>0) {
        if(dates!=state.end() && dates->second.is<picojson::array>()) {
            for(const auto& expiry:dates->second.get<picojson::array>()) {
                if(creditDetails.size()>=static_cast<size_t>(credits)) break;
                char text[32]{};
                if(expiry.is<double>()) {
                    const auto seconds=expiry.get<double>();
                    if(seconds>=0 && seconds<=253402300799.0) {
                        auto timestamp=static_cast<std::time_t>(seconds);
                        std::tm local{};
                        if(localtime_r(&timestamp,&local))
                            std::strftime(text,sizeof text,ru?"%d.%m.%Y %H:%M":"%Y-%m-%d %H:%M",&local);
                    }
                }
                creditDetails.emplace_back(*text ? std::string(ru?"До ":"Expires ")+text :
                    std::string(ru?"Срок не указан":"No expiry specified"));
            }
        }
        if(creditDetails.size()<static_cast<size_t>(credits))
            creditDetails.emplace_back(std::string(ru?"Не все сроки доступны":"Expiry details unavailable for some resets"));
    }
    out["creditDetails"]=Value(std::move(creditDetails));
    put(out,"interval",interval); out["FORMAT"]=Value(format); out["LIMIT"]=Value(limit);
    put(out,"startup",number(state,"startup",1));
    out["hasFive"]=Value(bool(snapshot.fiveHour)); out["hasWeek"]=Value(bool(snapshot.weekly));
    out["icon"]=Value(number(state,"showIcon",1)!=0); out["email"]=Value(privateDisplay()?std::string{}:stringValue("email",""));
    out["private"]=Value(privateDisplay());
    out["tooltip"]=Value(utf8(health::tooltip(snapshot,ru,L""))+info);
    for(auto key:{"RECOVER_WEEK","RECOVER_FIVE"}) out[key]=Value(number(state,key)!=0);
    return out;
}

void clearAccount(Object& state) {
    Object preferences;
    for(auto key:{"language","interval","threshold","FORMAT","LIMIT","THEME","showIcon","RECOVER_WEEK","RECOVER_FIVE","startup"})
        if(state.count(key)) preferences[key]=state.at(key);
    state=std::move(preferences);
}
Object run(std::string command) {
    auto now = std::time(nullptr);
    Object state;
    if (command == "demo") {
        record(state, {{quota::Window{68, now + 62 * 3600}}, {quota::Window{85, now + 14400}}, 2}, now);
        return view(state, now, false);
    }
    const auto dir = stateDir();
    if(command=="uninstall-confirmed" && fs::is_symlink(dir)) throw std::runtime_error("Unsafe state directory");
    fs::create_directories(dir);
    const auto path = dir / "state.json";
    // Lock spans token refresh and cache replacement. Competing panel readers never block login.
    const int lock = open((dir / "lock").c_str(), O_CREAT | O_RDWR | O_CLOEXEC | O_NOFOLLOW, 0600);
    if (lock < 0) throw std::runtime_error("Cannot open quota lock");
    bool locked=flock(lock, LOCK_EX | LOCK_NB)==0;
    if (!locked || command!="uninstall-confirmed") {
        try {state=readState(path);} catch(const std::exception&) {
            auto out=view({},now,false); bool ru=out.at("russian").get<bool>();
            auto msg=Value(std::string(ru?"Не удалось прочитать state.json. Проверьте права или переместите файл и повторите попытку.":"Cannot read state.json. Check permissions or move the file and retry."));
            out["status"]=out["tooltip"]=msg;
            if(command!="status") out["notice"]=msg;
            return out;
        }
    }
    usagecmd::Config source{};
    bool sourceLoaded=true;
    try { source=usagecmd::load(); } catch(const std::exception&) { sourceLoaded=false; }
    if(locked && command=="uninstall-confirmed") {
        // Command mode leaves any previously saved OAuth token in the vault.
        const bool revoked=boundedSignOut();
        bool cleared=true;
        try { vault::clear(); } catch(...) { cleared=false; }
        for(auto name:{"state.json","state.json.new"})
            if(unlink((dir/name).c_str()) && errno!=ENOENT) throw std::runtime_error("Cannot remove local data");
        if(!cleared) throw std::runtime_error("Cannot clear credentials");
        usagecmd::clear();
        for(auto name:{"connection.json","connection.json.new"})
            if(unlink((dir/name).c_str()) && errno!=ENOENT) throw std::runtime_error("Cannot remove connection settings");
#ifndef __APPLE__
        managed::removeInstallation();
#endif
        if(unlink((dir/"lock").c_str())) throw std::runtime_error("Cannot remove lock");
        if(rmdir(dir.c_str()) && errno!=ENOTEMPTY && errno!=EEXIST) throw std::runtime_error("Cannot remove state directory");
        Object result{{"uninstalled",Value(true)},{"revocationConfirmed",Value(revoked)}};
        if(!revoked) {
            const bool ru=language::russian(language::mode(number(state,"language")),desktop::russian());
            result["notice"]=Value(std::string(ru ?
                "Локальные данные QuotaBar удалены. OpenAI не подтвердил отзыв токена." :
                "QuotaBar local data was removed. OpenAI did not confirm token revocation."));
        }
        return result;
    }
    if(!sourceLoaded) {
        auto out=view(state,now,!locked,number(state,"commandMode")!=0);
        const bool ru=out.at("russian").get<bool>();
        auto msg=Value(std::string(ru?"Не удалось прочитать настройки источника данных.":"Could not read usage source settings."));
        out["status"]=out["tooltip"]=msg;
        out["stale"]=Value(true);
        out["sourceUnavailable"]=Value(true);
        if(command!="status") out["notice"]=msg;
        return out;
    }
    const bool commandMode=source.enabled;
    if(commandMode != (number(state,"commandMode")!=0)) clearAccount(state);
    put(state,"commandMode",commandMode);
    if(!locked) return view(state,now,true,commandMode);
#ifndef __APPLE__
    if(command=="STARTUP=0" || command=="STARTUP=1") {
        const bool enabled=command.back()=='1';
        auto before=state;
        put(state,"startup",enabled);
        bool saved=true;
        try { writeState(path,state); }
        catch(const std::exception&) { saved=false; state=std::move(before); }
        auto result=view(state,now,false,commandMode);
        const bool ru=result.at("russian").get<bool>();
        result["notice"]=Value(std::string(!saved ?
            (ru?"Не удалось изменить автозапуск QuotaBar.":"Could not change QuotaBar startup.") : enabled ?
            (ru?"Автоматическое обновление лимитов включено.":"Automatic quota refresh is enabled.") :
            (ru?"Автоматическое обновление лимитов выключено.":"Automatic quota refresh is disabled.")));
        return result;
    }
    if(command=="panel-status") {
        if(!number(state,"startup",1)) return view(state,now,false,commandMode);
        command="status";
    }
#endif
    if(command.rfind("page-general=",0)==0 || command.rfind("page-codex=",0)==0) {
        const bool general=command.rfind("page-general=",0)==0;
        auto out=view(state,now,false,commandMode);bool ru=out.at("russian").get<bool>();
        try {
            Object draft=state;
            for(auto pos=command.find('=')+1;pos<command.size();) {
                auto end=command.find(';',pos);auto part=command.substr(pos,end-pos);
                auto eq=part.find('=');auto key=part.substr(0,eq);
                if(eq==part.npos) throw std::runtime_error("Invalid setting");
                if(!general && key=="threshold") {
                    auto value=part.substr(eq+1); int n=std::stoi(value);
                    if(value!=std::to_string(n) || (n!=-1 && (n<0 || n>100 || n%5))) throw std::runtime_error("Invalid threshold");
                    if(n!=number(draft,"threshold",-1)){put(draft,"fiveLatched",0);put(draft,"weekLatched",0);} put(draft,"threshold",n);
                } else {
                    bool allowed=general?(key=="THEME" || key=="LANGUAGE" || key=="FORMAT" || key=="SHOW_QUOTA_ICON"):
                        (key=="LIMIT" || key=="INTERVAL" || key=="RECOVER_WEEK" || key=="RECOVER_FIVE");
                    if(!allowed || !form::apply(draft,part)) throw std::runtime_error("Invalid setting");
                }
                if(end==command.npos) break;pos=end+1;
            }
            writeState(path,draft);
            out=view(draft,now,false,commandMode);out["applied"]=Value(true);
        } catch(const std::exception&) {out["notice"]=Value(std::string(ru?"Не удалось применить настройки. Проверьте значения и доступ к файлам.":"Could not apply settings. Check the values and file permissions."));}
        return out;
    }
    if(command=="peek") return view(state,now,false,commandMode);
    if(form::apply(state,command)) { writeState(path,state); return view(state,now,false,commandMode); }
    if(command=="updates") { auto result=view(state,now,false,commandMode); put(result,"latestBuild",release::latest()); put(result,"currentBuild",release::current); return result; }
    if (command == "language=system" || command == "language=ru" || command == "language=en") {
        put(state, "language", command == "language=ru" ? 1 : command == "language=en" ? 2 : 0);
        writeState(path, state);
        return view(state,now,false,commandMode);
    }
    const auto mode = language::mode(number(state, "language"));
    const bool ru = language::russian(mode, desktop::russian());
    if (commandMode && (command=="login" || command=="logout")) {
        auto out=view(state,now,false,commandMode);
        out["notice"]=Value(std::string(ru?"Вход и выход недоступны при использовании команды.":"Sign-in and sign-out are unavailable in command mode."));
        return out;
    }
    bool refresh = command == "login" || command == "refresh";
    if (command == "logout") {
        const auto result = account::signOut();
        if (!result.localCredentialsCleared) throw std::runtime_error("Could not delete the local token");
        clearAccount(state);
        put(state, "language", static_cast<int>(mode));
        put(state, "next", now + 600);
        writeState(path, state);
        auto out = view(state,now,false,commandMode);
        out["revocationConfirmed"] = Value(result.revocationConfirmed);
        if (!result.revocationConfirmed) out["status"] = Value(std::string(ru ?
            "Токен удалён с устройства. Отзыв на стороне OpenAI не подтверждён." :
            "Token removed from this device. Revocation by OpenAI was not confirmed."));
        return out;
    }
    else if (command == "switch") put(state, "short", !number(state, "short"));
    else if (command.rfind("threshold=", 0) == 0) {
        auto n = std::stoi(command.substr(10));
        if (n != -1 && (n < 0 || n > 100 || n % 5)) throw std::runtime_error("Invalid threshold");
        if (n != number(state, "threshold", -1)) { put(state, "fiveLatched", 0); put(state, "weekLatched", 0); }
        put(state, "threshold", n);
    } else if (!refresh && command != "status") throw std::runtime_error("Unknown command");

    auto next = number(state, "next");
    std::string loginNotice;
    bool loginCompleted=false;
    auto seconds=polling::validated(number(state,"interval",10))*60;
    if(!commandMode && command=="status" && number(state,"failed") && number(state,"failure")==health::Offline && desktop::online()) refresh=true;
    // Older caches stored the count but discarded the expiry dates.
    if(command=="status" && number(state,"credits",-1)>0 && !state.count("resetExpiries")) {
        state["resetExpiries"]=Value();
        refresh=true;
    }
    if (refresh || now >= next || next > now + seconds) {
        try {
            if (command == "login") account::signIn([ru](const std::string& code,const std::string& supplied,const std::string& complete, const account::Ready& ready) {
                return desktop::presentCode(code,account::codex::codexDevicePage(supplied,complete),ru,ready);
            }, [] { return false; });
            loginCompleted=command=="login";
            bool signedIn = !commandMode && account::signedIn();
            if(loginCompleted && !signedIn) throw std::runtime_error("Sign in required");
            put(state, "signedIn", signedIn);
            if (commandMode || signedIn) {
                auto snapshot=commandMode?usagecmd::read():account::readUsage();
                now=std::time(nullptr);
                auto observed=std::min(snapshot.observedAt.value_or(now),now);
                auto previous=number(state,"updated");
                auto notify=[&](const std::string& msg){put(state,"notificationFailed",!desktop::notify(msg));};
                put(state,"resetDetailsFailed",snapshot.resetDetailsFailed);
                record(state,snapshot,observed);
                if(!commandMode || (now-observed<=seconds+60 && (!snapshot.observedAt || observed>previous))) {
                    auto recovery=health::observe(snapshot,number(state,"depleted"),
                        (number(state,"RECOVER_WEEK")?1:0)|(number(state,"RECOVER_FIVE")?2:0));
                    put(state,"depleted",recovery.depleted);
                    if(recovery.restored) notify(utf8(health::recoveryText(recovery.restored,ru)));
                    const auto selected=view(state,now,false,commandMode).at("LIMIT").get<std::string>();
                    const bool useFive = number(state,"week",-1)<0 || (selected=="five" && number(state,"five",-1)>=0);
                    for (bool five : {false, true}) {
                        if (number(state, five ? "fiveReset" : "weekReset") <= now) continue;
                        const auto pct = number(state, five ? "five" : "week");
                        const auto tag = five ? "fiveLatched" : "weekLatched";
                        const auto action = quota::alertAction(pct, number(state, "threshold", -1), number(state, tag) != 0);
                        if (action == quota::AlertAction::Rearm) put(state, tag, 0);
                        if (action == quota::AlertAction::Notify && (selected=="both" || five == useFive)) {
                            notify((ru ? "Осталось " : "Remaining: ") + std::to_string(pct) + "%");
                            put(state, tag, 1);
                        }
                    }
                }
            } else { clearAccount(state); }
        } catch (const std::exception& e) {
            if(auto start=dynamic_cast<const account::DeviceStartError*>(&e)) loginNotice=account::deviceStartMessage(start->status,ru);
            put(state,"failed",1);
            auto failure=commandMode?health::Other:health::classify(e.what(),desktop::online()); put(state,"failure",failure);
            if(commandMode && command=="refresh") loginNotice=ru?
                "Не удалось получить лимиты. Проверьте команду и её вывод JSON.":
                "Could not read usage. Check the command and its JSON output.";
            if(loginNotice.empty() && (command=="login" || command=="refresh") && std::string_view(e.what())!="Cancelled")
                loginNotice=utf8(health::failureNotice(failure,ru,loginCompleted,command=="login"));
            if(failure==health::Connection) seconds=std::min(seconds,60);
        }
        next = std::time(nullptr) + seconds;
        for (auto field : {"fiveReset", "weekReset"}) {
            auto reset = number(state, field);
            if (reset > now && reset < next) next = reset;
        }
        put(state, "next", next);
    } else if (command == "status") return view(state,now,false,commandMode);
    writeState(path, state);
    auto result=view(state,std::time(nullptr),false,commandMode);
    if(!loginNotice.empty()) result["notice"]=Value(loginNotice);
    return result;
}
}

int main(int argc, char** argv) {
    umask(0077);
    try {
        executable=argv[0];
        if(argc==2 && std::string_view(argv[1])=="--uninstall-logout-worker") {
            if(!account::signedIn()) return 0;
            return account::signOut().revocationConfirmed?0:1;
        }
#ifndef __APPLE__
        extern int linuxPreferences();
        for(int i=1;i<argc;++i) if(std::string_view(argv[i])=="--privacy") setenv("QUOTABAR_PRIVACY","1",1);
        if(argc>1 && std::string_view(argv[1])=="settings") return linuxPreferences();
#endif
        std::string command="status"; bool showForm=false;
        for(int i=1;i<argc;++i) {
            std::string_view arg=argv[i];
            if(arg=="--privacy") setenv("QUOTABAR_PRIVACY","1",1);
            else if(arg=="--form") showForm=true;
            else command=argv[i];
        }
        auto result=run(command);
#ifndef __APPLE__
        // Panel actions do not render helper notices; GTK settings already do.
        if(!showForm && (command=="login" || command=="refresh") && result.count("notice"))
            if(!desktop::notify(result.at("notice").get<std::string>())) result["status"]=result.at("notice");
#endif
        if(showForm && !result.count("uninstalled")) form::attach(result);
        std::cout<<Value(result).serialize()<<'\n';
    }
    catch (const std::exception& e) { std::cerr << e.what() << '\n'; return 1; }
}
