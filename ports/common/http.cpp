#include "http.h"
#include "route_posix.h"
#include <curl/curl.h>
#include <memory>
#include <stdexcept>

namespace http {
namespace {
size_t append(char* data, size_t size, size_t count, void* ctx) {
    const size_t bytes = size * count;
    if (!ctx) return bytes;
    auto& body = *static_cast<std::string*>(ctx);
    if (bytes > 1024 * 1024 - body.size()) return 0;
    try { body.append(data, bytes); } catch (...) { return 0; }
    return bytes;
}
std::string ascii(const std::wstring& wide) { return {wide.begin(), wide.end()}; }
Response perform(const wchar_t* host, const wchar_t* path, const std::wstring& headers,
                 const std::string& body, const route::Config* draft) {
    static const auto initialized = curl_global_init(CURL_GLOBAL_DEFAULT);
    if (initialized != CURLE_OK) throw std::runtime_error("Network initialization failed");
    std::unique_ptr<CURL, decltype(&curl_easy_cleanup)> request(curl_easy_init(), curl_easy_cleanup);
    if (!request) throw std::runtime_error("Network initialization failed");
    auto* h = request.get();
    auto set = [h](CURLoption option, auto value) {
        if (curl_easy_setopt(h, option, value) != CURLE_OK) throw std::runtime_error("Network error");
    };
    auto destination = ascii(host);
    if (destination == "auth.openai.com" || destination == "chatgpt.com") {
        const auto& config = draft ? *draft : routeposix::active;
        const auto endpoint = route::parse(config);
        if (config.mode == "api") {
            destination = endpoint.host + ":" + std::to_string(endpoint.port) + endpoint.prefix;
        } else if (config.mode == "proxy") {
            const auto proxy = "http://" + endpoint.host + ":" + std::to_string(endpoint.port);
            set(CURLOPT_PROXY, proxy.c_str());
            set(CURLOPT_NOPROXY, "");
        }
    }
    const auto url = "https://" + destination + ascii(path);
    auto header = ascii(headers);
    while (!header.empty() && (header.back() == '\r' || header.back() == '\n')) header.pop_back();
    std::unique_ptr<curl_slist, decltype(&curl_slist_free_all)> fields(
        header.empty() ? nullptr : curl_slist_append(nullptr, header.c_str()), curl_slist_free_all);
    if (!header.empty() && !fields) throw std::bad_alloc();
    Response result{};
    set(CURLOPT_URL, url.c_str());
    set(CURLOPT_SSL_VERIFYPEER, 1L);
    set(CURLOPT_SSL_VERIFYHOST, 2L);
    set(CURLOPT_FOLLOWLOCATION, 0L);
    set(CURLOPT_HTTPHEADER, fields.get());
    set(CURLOPT_TIMEOUT, 25L);
    set(CURLOPT_CONNECTTIMEOUT, 8L);
    set(CURLOPT_NOSIGNAL, 1L);
    set(CURLOPT_USERAGENT, "QuotaBar/0.2");
    set(CURLOPT_WRITEFUNCTION, append);
    set(CURLOPT_WRITEDATA, draft ? nullptr : &result.body);
    if (!body.empty()) set(CURLOPT_POSTFIELDS, body.c_str());
    if (curl_easy_perform(h) != CURLE_OK) throw std::runtime_error("Network error");
    long status = 0;
    if (curl_easy_getinfo(h, CURLINFO_RESPONSE_CODE, &status) != CURLE_OK) throw std::runtime_error("Invalid HTTP status");
    result.status = static_cast<unsigned>(status);
    return result;
}
}
Response send(const wchar_t* host, const wchar_t* path, const std::wstring& headers, const std::string& body) {
    return perform(host, path, headers, body, nullptr);
}
}

bool routeposix::test(const route::Config& draft) {
    try {
        const auto status = http::perform(L"chatgpt.com", L"/backend-api/wham/usage", {}, {}, &draft).status;
        return status == 200 || status == 401;
    } catch (const std::exception&) {
        return false;
    }
}
