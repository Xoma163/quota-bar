#include "settings_model.h"
#include "settings_schema.h"
#include "poll_interval.h"
#include "release.h"
#include <algorithm>
#include <ctime>

namespace form {
using V = picojson::value;
static V str(std::string s) { return V(std::move(s)); }
static int num(const Object& o,const char* key,int fallback=0) {
    auto it=o.find(key); return it!=o.end() && it->second.is<double>() ? static_cast<int>(it->second.get<double>()) : fallback;
}
static bool flag(const Object& o,const char* key) { return o.at(key).get<bool>(); }
bool apply(Object& state,const std::string& command) {
    for(auto key:{"RECOVER_WEEK","RECOVER_FIVE"}) {
        if(command==std::string(key)+"=1" || command==std::string(key)+"=0") { state[key]=V(double(command.back()-'0')); return true; }
    }
    for (const auto& option : schema::options) {
        if (command != std::string(option.key)+"="+option.value) continue;
        std::string key=option.key;
        if (key=="LANGUAGE") state["language"]=V(double(std::string_view(option.value)=="ru" ? 1 : std::string_view(option.value)=="en" ? 2 : 0));
        else state[key]=str(option.value);
        return true;
    }
    if (command=="SHOW_QUOTA_ICON=0" || command=="SHOW_QUOTA_ICON=1") {
        state["showIcon"]=V(double(command.back()-'0')); return true;
    }
    for (int n:polling::minutes) if (command=="INTERVAL="+std::to_string(n)) {
        state["interval"]=V(double(n)); state["next"]=V(double(std::time(nullptr)+n*60)); return true;
    }
    return false;
}

void attach(Object& view) {
    bool ru=flag(view,"russian"), signedIn=flag(view,"signedIn"), busy=flag(view,"busy");
    const bool commandMode=view.count("commandMode") && flag(view,"commandMode");
    const bool accountAvailable=!commandMode && !view.count("sourceUnavailable");
    view["title"]=str(ru?schema::titleRu:schema::titleEn);
    if(view.count("latestBuild")) {
        int n=num(view,"latestBuild"); std::string notice;
        if(n<0) notice=ru?"Не удалось проверить обновления.":"Update check failed.";
        else if(n==0) notice=ru?"Релизов пока нет.":"No published releases yet.";
        else if(n<=release::current) notice=ru?"У вас актуальная сборка.":"Your build is up to date.";
        else notice=(ru?"На GitHub доступна сборка build-":"GitHub release available: build-")+std::to_string(n);
        view["notice"]=str(notice);
    } else if(view.count("revocationConfirmed") && !flag(view,"revocationConfirmed")) view["notice"]=view.at("status");
    else if(flag(view,"busy")) view["notice"]=str(ru?"Операция уже выполняется. Повторите через несколько секунд.":"Another operation is in progress. Try again shortly.");
    picojson::array fields;
    picojson::array tabs;
    for (const auto& t:schema::tabs) tabs.emplace_back(Object{{"id",str(t.id)},{"label",str(ru?t.ru:t.en)}});
    view["tabs"]=V(tabs);
    for (const auto& f:schema::fields) {
        if (f.windowsOnly) continue;
        std::string key=f.key, label=ru?f.ru:f.en, value, command;
        bool enabled=!busy;
        picojson::array opts;
        auto add=[&](std::string cmd,std::string name){ opts.emplace_back(Object{{"command",str(cmd)},{"text",str(name)}}); };
        for (const auto& o:schema::options) {
            if (key!=o.key) continue;
            if (key=="LIMIT" && ((std::string_view(o.value)=="both"&&!flag(view,"both")) ||
                (std::string_view(o.value)=="five"&&!flag(view,"hasFive")) || (std::string_view(o.value)=="weekly"&&!flag(view,"hasWeek")))) continue;
            auto cmd=key+"="+o.value; add(cmd,ru?o.ru:o.en);
            if (key=="LANGUAGE" ? std::string_view(o.value)==(num(view,"language")==1?"ru":num(view,"language")==2?"en":"system") : view.at(key).get<std::string>()==o.value) value=cmd;
        }
        if (key=="LIMIT" && opts.size()<2) {
            enabled=false; if (opts.empty()) add("",ru?"Нет данных":"No data");
            value=opts.front().get("command").get<std::string>();
        } else if (key=="INTERVAL") {
            for (auto n:polling::minutes) add("INTERVAL="+std::to_string(n),std::to_string(n)+(ru?" мин":" min"));
            value="INTERVAL="+std::to_string(num(view,"interval",10));
        } else if (key=="THRESHOLD") {
            add("threshold=-1",ru?"Выключено":"Off");
            for(int n=100;n>=0;n-=5) add("threshold="+std::to_string(n),std::to_string(n)+"%");
            value="threshold="+std::to_string(num(view,"threshold",-1));
        } else if (key=="SHOW_QUOTA_ICON") { value=flag(view,"icon")?"1":"0"; command=key+"="+(value=="1"?"0":"1"); }
        else if(key=="RECOVER_WEEK" || key=="RECOVER_FIVE") { value=flag(view,key.c_str())?"1":"0"; command=key+"="+(value=="1"?"0":"1"); }
        else if (key=="PREVIEW") label+=view.at("preview").get<std::string>();
        else if (key=="COMMAND_MODE") value=commandMode?"1":"0";
        else if (key=="STARTUP") { value=num(view,"startup",1)?"1":"0"; command=key+"="+(value=="1"?"0":"1"); }
        else if(key=="EMAIL" && (signedIn || commandMode) && flag(view,"private")) label="user@example.com";
        else if (key=="EMAIL") label=(signedIn || commandMode)?(view.at("email").get<std::string>().empty()?(ru?"Адрес недоступен":"Email unavailable"):view.at("email").get<std::string>()):(ru?"Вход не выполнен":"Not signed in");
        else if (key=="VERSION" && release::current) label="QuotaBar · build-"+std::to_string(release::current);
        else if (key=="LOGIN") { command="login"; enabled &= accountAvailable && (!signedIn || flag(view,"needsLogin")); }
        else if (key=="LOGOUT") { command="logout"; enabled &= accountAvailable && signedIn; }
        else if (key=="GITHUB") command="github";
        else if (key=="UPDATE") command="updates";
        else if (key=="UNINSTALL") command="uninstall";
        fields.emplace_back(Object{{"id",str(key)},{"tab",str(schema::tabs[schema::fieldTabs[&f-schema::fields]].id)},{"kind",str(f.kind)},{"row",V(double(f.row))},{"label",str(label)},
            {"value",str(value)},{"command",str(command)},{"options",V(opts)},{"enabled",V(enabled)}});
    }
    view["fields"]=V(fields);
}
}
