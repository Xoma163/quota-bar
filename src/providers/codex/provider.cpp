#include "account.h"
#include "usage.h"
#include "http.h"
#include "json.h"
#include "identity.h"
#include "vault.h"
#include <algorithm>
#include <chrono>
#include <memory>
#include <thread>
#include <atomic>
#include <future>

namespace account::codex {
namespace {
constexpr auto authHost = L"auth.openai.com";
constexpr auto clientId = "app_EMoamEEZ73f0CkXaXp7hrann"; // Public Codex OAuth client identifier.
constexpr auto jsonHeader = L"Content-Type: application/json\r\n";
std::string accessToken;
std::string sessionEmail;
std::string sessionAlias;

void saveTokens(const json::Value& tokens) {
    const auto access = json::required(tokens, "access_token");
    const auto& refresh = tokens.get("refresh_token");
    if (refresh.is<std::string>() && !refresh.get<std::string>().empty()) {
        vault::save(refresh.get<std::string>());
    }
    accessToken = access;
    const auto& id = tokens.get("id_token");
    sessionEmail = id.is<std::string>() ? identity::tokenEmail(id.get<std::string>()) : std::string{};
    if (sessionEmail.empty()) sessionEmail = identity::tokenEmail(access);
    sessionAlias=id.is<std::string>() ? identity::tokenField(id.get<std::string>(),true) : std::string{};
    if(sessionAlias.empty()) sessionAlias=identity::tokenField(access,true);
}

void exchange(const std::string& form) {
    auto response = http::send(authHost, L"/oauth/token", L"Content-Type: application/x-www-form-urlencoded\r\n",
                               form + "&client_id=" + clientId);
    if (response.status == 400 && form.rfind("grant_type=refresh_token",0)==0 && response.body.find("invalid_grant")!=std::string::npos)
        throw std::runtime_error("Invalid refresh token");
    saveTokens(json::parse(response.checked()));
}

http::Response usageRequest(const wchar_t* path = L"/backend-api/wham/usage") {
    if (accessToken.find_first_of("\r\n") != std::string::npos) throw std::runtime_error("Invalid access token");
    return http::send(L"chatgpt.com", path,
                      L"Authorization: Bearer " + std::wstring(accessToken.begin(), accessToken.end()));
}

quota::Snapshot snapshotFrom(const http::Response& reply) {
    auto snapshot = parseUsage(reply.checked());
    if (snapshot.email.empty()) snapshot.email = sessionEmail;
    snapshot.nickname=sessionAlias;
    if (snapshot.resetCredits != 0) {
        try {
            auto details = usageRequest(L"/backend-api/wham/rate-limit-reset-credits");
            addResetDetails(snapshot, details.checked());
        } catch (const std::exception&) {
            // Optional credit metadata must not invalidate a fresh usage reading.
            snapshot.resetDetailsFailed=true;
        }
    }
    return snapshot;
}
}

bool signedIn() { return !vault::load().empty(); }

SignOutResult signOut() {
    bool confirmed = false;
    try {
        const auto refresh = vault::load();
        if (!refresh.empty() || !accessToken.empty()) {
            picojson::object request{{"token", json::Value(refresh.empty() ? accessToken : refresh)},
                                     {"token_type_hint", json::Value(std::string(refresh.empty() ? "access_token" : "refresh_token"))}};
            if (!refresh.empty()) request["client_id"] = json::Value(std::string(clientId));
            auto reply = http::send(authHost, L"/oauth/revoke", jsonHeader, json::Value(request).serialize());
            confirmed = reply.status >= 200 && reply.status < 300;
        }
    } catch (const std::exception&) {
        // Never let an offline identity provider prevent local sign-out.
    }
    accessToken.clear();
    sessionEmail.clear();
    sessionAlias.clear();
    try { vault::clear(); }
    catch (const std::exception&) { return {confirmed, false}; }
    return {confirmed, true};
}

void signIn(const CodePrompt& presentCode, const std::function<bool()>& cancelled) {
    http::Response start{};
    json::Value challenge;
    try {
        start=http::send(authHost,L"/api/accounts/deviceauth/usercode",jsonHeader,std::string("{\"client_id\":\"")+clientId+"\"}");
        challenge=json::parse(start.checked());
        json::required(challenge,"device_auth_id");
        json::required(challenge,challenge.contains("user_code")?"user_code":"usercode");
    } catch(const std::exception&) { throw DeviceStartError(start.status); }
    const auto code = json::required(challenge, challenge.contains("user_code") ? "user_code" : "usercode");
    const auto& uri=challenge.get("verification_uri");
    const auto page=uri.is<std::string>() ? uri.get<std::string>() : std::string{};
    const auto& full=challenge.get("verification_uri_complete");
    const auto complete=full.is<std::string>() ? full.get<std::string>() : std::string{};
    const auto& interval = challenge.get("interval");
    const int seconds = interval.is<std::string>() ? std::atoi(interval.get<std::string>().c_str()) : 5;
    picojson::object payload{{"device_auth_id", json::Value(json::required(challenge, "device_auth_id"))},
                             {"user_code", json::Value(code)}};
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::minutes(15);
    if (cancelled()) throw std::runtime_error("Cancelled");
    std::atomic_bool stop{false};
    auto poll = std::async(std::launch::async, [&] {
      while (!stop && !cancelled() && std::chrono::steady_clock::now() < deadline) {
        auto reply = http::send(authHost, L"/api/accounts/deviceauth/token", jsonHeader, json::Value(payload).serialize());
        if (reply.status == 403 || reply.status == 404) {
            for (int i = 0; i < std::clamp(seconds, 2, 60) && !stop && !cancelled(); ++i)
                std::this_thread::sleep_for(std::chrono::seconds(1));
            continue;
        }
        return json::parse(reply.checked());
      }
      throw std::runtime_error(stop || cancelled() ? "Cancelled" : "Login expired");
    });
    try {
        if (!presentCode(code, page, complete, [&] { return poll.wait_for(std::chrono::seconds(0)) == std::future_status::ready; }) || cancelled())
            throw std::runtime_error("Cancelled");
    } catch (...) { stop = true; throw; }
    auto grant = poll.get();
    if (cancelled()) throw std::runtime_error("Cancelled");
    exchange("grant_type=authorization_code&redirect_uri=https%3A%2F%2Fauth.openai.com%2Fdeviceauth%2Fcallback&code=" +
                 http::formValue(json::required(grant, "authorization_code")) + "&code_verifier=" +
                 http::formValue(json::required(grant, "code_verifier")));
}

quota::Snapshot readUsage() {
    if (!accessToken.empty()) {
        auto reply = usageRequest();
        if (reply.status != 401) return snapshotFrom(reply);
    }
    const auto refresh = vault::load();
    if (refresh.empty()) throw std::runtime_error("Sign in required");
    exchange("grant_type=refresh_token&refresh_token=" + http::formValue(refresh));
    return snapshotFrom(usageRequest());
}

const Provider& provider() {
    static const Provider instance{"openai-codex", "OpenAI Codex", "OpenAI", "https://auth.openai.com/codex/device",
        "https://chatgpt.com/settings/usage?tab=overview", signedIn, signOut, signIn, readUsage};
    return instance;
}
}
