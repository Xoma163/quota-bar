#include "http.h"
#include <curl/curl.h>
#include <memory>
#include <stdexcept>

namespace http {
namespace {
size_t append(char* data, size_t size, size_t count, void* ctx) {
    auto& body = *static_cast<std::string*>(ctx);
    const size_t bytes = size * count;
    if (bytes > 1024 * 1024 - body.size()) return 0;
    try { body.append(data, bytes); } catch (...) { return 0; }
    return bytes;
}
std::string ascii(const std::wstring& wide) { return {wide.begin(), wide.end()}; }
}
Response send(const wchar_t* host, const wchar_t* path, const std::wstring& headers, const std::string& body) {
    static const auto initialized = curl_global_init(CURL_GLOBAL_DEFAULT);
    if (initialized != CURLE_OK) throw std::runtime_error("Network initialization failed");
    std::unique_ptr<CURL, decltype(&curl_easy_cleanup)> request(curl_easy_init(), curl_easy_cleanup);
    if (!request) throw std::runtime_error("Network initialization failed");
    auto* h = request.get();
    const auto url = "https://" + ascii(host) + ascii(path);
    auto header = ascii(headers);
    while (!header.empty() && (header.back() == '\r' || header.back() == '\n')) header.pop_back();
    std::unique_ptr<curl_slist, decltype(&curl_slist_free_all)> fields(
        header.empty() ? nullptr : curl_slist_append(nullptr, header.c_str()), curl_slist_free_all);
    if (!header.empty() && !fields) throw std::bad_alloc();
    Response result{};
    curl_easy_setopt(h, CURLOPT_URL, url.c_str());
    curl_easy_setopt(h, CURLOPT_HTTPHEADER, fields.get());
    curl_easy_setopt(h, CURLOPT_TIMEOUT, 25L);
    curl_easy_setopt(h, CURLOPT_CONNECTTIMEOUT, 8L);
    curl_easy_setopt(h, CURLOPT_NOSIGNAL, 1L);
    curl_easy_setopt(h, CURLOPT_USERAGENT, "QuotaBar/0.2");
    curl_easy_setopt(h, CURLOPT_WRITEFUNCTION, append);
    curl_easy_setopt(h, CURLOPT_WRITEDATA, &result.body);
    if (!body.empty()) curl_easy_setopt(h, CURLOPT_POSTFIELDS, body.c_str());
    if (curl_easy_perform(h) != CURLE_OK) throw std::runtime_error("Network error");
    long status = 0;
    curl_easy_getinfo(h, CURLINFO_RESPONSE_CODE, &status);
    result.status = static_cast<unsigned>(status);
    return result;
}
}
