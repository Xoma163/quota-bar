#include "quota.h"
#include "route.h"
#include "providers/codex/usage.h"
#include "usage_health.h"
#include "indicator.h"
#include "poll_interval.h"
#include "release.h"
#include "providers/codex/identity.h"
#include <iostream>
#include <stdexcept>

namespace {
void check(bool condition, const char* message) {
    if (!condition) throw std::runtime_error(message);
}
}

int main() {
    auto api=route::parse({"api","https://gateway.example:8443/codex/"});
    check(api.host=="gateway.example" && api.port==8443 && api.prefix=="/codex", "gateway path mapping");
    route::Config gw{"api","https://gateway.example:8443/team/"};
    check(route::devicePage(gw,"")=="https://gateway.example:8443/team/codex/device","gateway device page");
    check(route::devicePage(gw,"https://auth.openai.com/codex/device")=="https://auth.openai.com/codex/device","official verification issuer");
    bool blocked=false;try{route::devicePage(gw,"https://unrelated.example/device");}catch(const std::exception&){blocked=true;}
    check(blocked,"untrusted device verification host");
    std::string prefilled="https://gateway.example:8443/device?user_code=TEST-ONLY";
    check(route::devicePage(gw,"",prefilled)==prefilled,"trusted prefilled link");
    check(route::devicePage(gw,"","https://other.example/device?user_code=TEST")==route::devicePage(gw,""),"reject cross-origin prefill");
    route::Config split{"api-openai",gw.address};
    check(route::useGateway(gw,false) && route::useGateway(gw,true),"gateway handles both API and auth");
    check(!route::useGateway(split,false) && route::useGateway(split,true),"keep OpenAI OAuth off the usage gateway");
    check(route::devicePage(split,"")=="https://auth.openai.com/codex/device","split mode device login issuer");
    blocked=false;try{route::devicePage(split,"https://gateway.example:8443/device");}catch(const std::exception&){blocked=true;}
    check(blocked,"gateway cannot impersonate OpenAI login issuer");
    check(route::credentialAccount(gw)!=route::credentialAccount(split) && route::credentialAccount(split)!=route::credentialAccount({}),"keep all credential namespaces distinct");
    bool obsolete=false; try{route::parse({"proxy","https://localhost"});}catch(const std::exception&){obsolete=true;}
    check(obsolete,"obsolete proxy must not become an API route");
    for(auto url:{"http://gw","https://user:secret@gw","https://gw?token=x","https://gw:0","https://gw/a/../b","https://gw\r\n"}) {
        bool rejected=false; try{route::parse({"api",url});}catch(const std::exception&){rejected=true;}
        check(rejected,"unsafe route accepted");
    }
    using namespace quota;
    using account::codex::addResetDetails;
    using account::codex::parseUsage;
    indicator::Style previewStyle; previewStyle.format=indicator::Format::Percent;
    check(indicator::preview({},previewStyle,1000,false)==L"63% (sample)","signed-out preview respects format");
    check(indicator::label({},previewStyle,1000,false).full.find(L'%')==std::wstring::npos,"live indicator never shows sample usage");
    Snapshot exhausted{{Window{0,1900000000}}, {Window{0,1900000000}}, {}};
    int zero=health::observe(exhausted,0,3).depleted;
    check(zero==3 && health::observe(exhausted,zero,3).restored==0,"zero alone does not mean recovery");
    check(health::observe({},zero,3).depleted==3,"unknown readings do not reset recovery history");
    exhausted.weekly->remaining=1; exhausted.fiveHour->remaining=22;
    auto regained=health::observe(exhausted,zero,2);
    check(regained.restored==2 && regained.depleted==0 && !health::observe(exhausted,0,3).restored,"separate recovery toggles, no repeats");
    check(health::classify("Network error",false)==health::Offline && health::classify("HTTP 401",true)==health::Auth &&
          health::classify("HTTP 503",true)==health::Service,"safe classified reasons");
    check(health::tooltip(exhausted,false,L"Updated at 10:20").find(L"5 hours: 22%")!=std::wstring::npos,"tooltip includes unselected window");
    Snapshot preview{{Window{62, 2 * 86400 + 14 * 3600}}, {Window{18, 47 * 60}}, 2};
    indicator::Style style;
    check(indicator::label(preview, style, 0, true).full == L"62% | 2д 14ч", "default style");
    style.limits = indicator::Limits::Both;
    auto pair = indicator::label(preview, style, 0, true);
    check(pair.full == L"5ч: 18% (47м) · Нед: 62% (2д 14ч)" && pair.compact == L"5ч: 18% · Нед: 62%", "both limits with compact fallback");
    style.format = indicator::Format::Percent;
    check(indicator::label(preview, style, 0, false).full == L"5h: 18% · Wk: 62%", "English percent style");
    preview.fiveHour.reset();
    check(indicator::label(preview, style, 0, false).full == L"62%", "missing five-hour window");
    for (int minutes : polling::minutes) check(polling::validated(minutes) == minutes, "supported polling interval");
    check(polling::validated(0) == 10 && polling::validated(119) == 10, "invalid interval fallback");
    check(release::number("build-42") == 42 && release::number("build-4x") < 0 && release::number("v42") < 0, "strict CI build tags");
    check(identity::tokenEmail("x.eyJlbWFpbCI6ImFAZXhhbXBsZS5jb20ifQ.y") == "a@example.com", "identity display claim");
    check(identity::tokenEmail("opaque").empty(), "opaque token is not an identity");
    Snapshot credits;
    addResetDetails(credits, R"({"available_count":3,"credits":[
        {"status":"available","expires_at":null},
        {"status":"available","expires_at":"2026-11-30T23:30:00Z"},
        {"status":"redeemed","expires_at":"2026-11-01T00:00:00Z"},
        {"status":"available","expires_at":"2026-12-01T00:30:00.123+02:00"}]})");
    const auto& dates = credits.resetExpiries.value();
    check(credits.resetCredits == 3 && dates.size() == 3, "available credits only");
    check(dates[0] && dates[1] && *dates[1] - *dates[0] == 3600 && !dates[2], "UTC ordering; unspecified last");
    const auto both = parseUsage(R"({"rate_limit":{
        "secondary_window":{"used_percent":32,"reset_at":1900000000,"limit_window_seconds":604800},
        "primary_window":{"used_percent":80,"reset_at":1899990000,"limit_window_seconds":18000}},
        "rate_limit_reset_credits":{"available_count":0}})");
    check(both.weekly && both.weekly->remaining == 68, "weekly remaining");
    check(both.fiveHour && both.fiveHour->remaining == 20, "five hour remaining");
    check(both.resetCredits == 0, "zero credits differs from unknown");
    const auto single = parseUsage(R"({"rate_limit":{"primary_window":{
        "used_percent":100,"reset_at":1900000000,"limit_window_seconds":604800}}})");
    check(single.weekly && !single.fiveHour && !single.resetCredits, "weekly-only plan");
    for (const auto* invalid : {"{}", "not json", R"({"rate_limit":{"primary_window":null}})"}) {
        bool rejected = false;
        try { parseUsage(invalid); } catch (const std::runtime_error&) { rejected = true; }
        check(rejected, "unknown payload must not look like a real quota");
    }
    check(countdown(62 * 3600, true) == L"2д 14ч", "Russian countdown");
    check(countdown(62 * 3600, false) == L"2d 14h", "English countdown");
    check(countdown(1, false) == L"1m" && countdown(0, false) == L"…", "reset boundary");
    check(!belowThreshold(0, -1) && belowThreshold(0, 0), "off and depleted");
    check(!belowThreshold(10, 10) && belowThreshold(9, 10), "strict threshold");
    bool latched = false;
    int notifications = 0;
    for (int percent : {12, 10, 9, 8, 7, 10, 9, 11, 10, 9, 8}) {
        auto action = alertAction(percent, 10, latched);
        if (action == AlertAction::Notify) { latched = true; ++notifications; }
        if (action == AlertAction::Rearm) latched = false;
    }
    check(notifications == 2 && latched, "one alert per low stretch; equality does not rearm");
    check(alertAction(64, 65, false) == AlertAction::Notify &&
          alertAction(63, 65, true) == AlertAction::None &&
          alertAction(65, 65, true) == AlertAction::None &&
          alertAction(66, 65, true) == AlertAction::Rearm, "reported 64%, 63% duplicate at threshold 65%");
    check(alertAction(0, 0, false) == AlertAction::Notify && alertAction(0, 0, true) == AlertAction::None &&
          alertAction(1, 0, true) == AlertAction::Rearm, "depleted threshold");
    check(alertAction(100, 100, true) == AlertAction::Rearm && alertAction(0, -1, false) == AlertAction::None, "full refill and off");
    std::cout << "Quota tests passed\n";
}
