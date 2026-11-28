#include "usage_command.h"
#include <stdexcept>

int main() {
    auto empty=usagecmd::parse(R"({"account":null,"observed_at":null,"windows":null,"resets":null,"reset_details_failed":null})");
    if(empty.weekly || empty.fiveHour || empty.observedAt || empty.resetCredits || empty.resetExpiries ||
       !empty.email.empty() || empty.resetDetailsFailed) return 1;
    auto partial=usagecmd::parse(R"({"account":{"email":null,"nickname":null},"windows":[null,{"windowDurationMins":10080,"usedPercent":100,"resetsAt":null},{"windowDurationMins":300,"usedPercent":null},{"windowDurationMins":60,"usedPercent":40}],"resets":{"availableCount":null,"expiresAt":[null]}})");
    if(!partial.weekly || partial.weekly->remaining!=0 || partial.weekly->reset!=0 ||
       partial.fiveHour || partial.resetCredits || !partial.email.empty() || !partial.resetExpiries ||
       partial.resetExpiries->size()!=1 || partial.resetExpiries->front()) return 2;
    try {
        usagecmd::parse(R"({"windows":[{"windowDurationMins":10080,"usedPercent":101}]})");
        return 3;
    } catch(const std::runtime_error&) {}
#ifdef _WIN32
    auto output=usagecmd::run("echo {\"observed_at\":1795838400,\"windows\":[{\"windowDurationMins\":10080,\"usedPercent\":85,\"resetsAt\":1796028388}],\"resets\":{\"availableCount\":2,\"expiresAt\":[1797115414,1798265721]}}");
#else
    auto output=usagecmd::run("printf '%s\\n' '{\"observed_at\":1795838400,\"windows\":[{\"windowDurationMins\":10080,\"usedPercent\":85,\"resetsAt\":1796028388}],\"resets\":{\"availableCount\":2,\"expiresAt\":[1797115414,1798265721]}}'");
#endif
    auto snapshot=usagecmd::parse(output);
    if(!snapshot.weekly || snapshot.weekly->remaining!=15 || snapshot.weekly->reset!=1796028388 || snapshot.fiveHour ||
       snapshot.observedAt!=1795838400 || snapshot.resetCredits!=2 || !snapshot.resetExpiries ||
       snapshot.resetExpiries->size()!=2 || snapshot.resetExpiries->back()!=1798265721) return 4;
    auto both=usagecmd::parse(R"({"windows":[{"windowDurationMins":10080,"usedPercent":20},{"windowDurationMins":300,"usedPercent":30}]})");
    auto account=usagecmd::parse(R"({"account":{"email":"sample@example.net","login":null}})");
    return !both.weekly || both.weekly->remaining!=80 || !both.fiveHour || both.fiveHour->remaining!=70 || account.email!="sample@example.net";
}
