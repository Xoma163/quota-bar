#include "http.h"
#include "global_proxy.h"
#include <curl/curl.h>
#include <memory>
#include <stdexcept>
#include <cstdio>
#include "release.h"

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
                 const std::string& body) {
    static const auto initialized = curl_global_init(CURL_GLOBAL_DEFAULT);
    if (initialized != CURLE_OK) throw std::runtime_error("Network initialization failed");
    std::unique_ptr<CURL, decltype(&curl_easy_cleanup)> request(curl_easy_init(), curl_easy_cleanup);
    if (!request) throw std::runtime_error("Network initialization failed");
    auto* h = request.get();
    auto set = [h](CURLoption option, auto value) {
        if (curl_easy_setopt(h, option, value) != CURLE_OK) throw std::runtime_error("Network error");
    };
    auto destination = ascii(host);
    auto proxy=proxysettings::curlUrl(proxysettings::load());
    if(!proxy.empty()) { set(CURLOPT_PROXY,proxy.c_str());set(CURLOPT_NOPROXY,""); }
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
    set(CURLOPT_WRITEDATA, &result.body);
    if (!body.empty()) set(CURLOPT_POSTFIELDS, body.c_str());
    if (curl_easy_perform(h) != CURLE_OK) throw std::runtime_error("Network error");
    long status = 0;
    if (curl_easy_getinfo(h, CURLINFO_RESPONSE_CODE, &status) != CURLE_OK) throw std::runtime_error("Invalid HTTP status");
    result.status = static_cast<unsigned>(status);
    return result;
}
}
Response send(const wchar_t* host, const wchar_t* path, const std::wstring& headers, const std::string& body) {
    return perform(host, path, headers, body);
}
}

#ifndef __APPLE__
bool http::downloadUpdateAsset(const std::string& build,const std::string& name) {
    if(release::number("build-"+build)<=0 || (name!="SHA256SUMS.txt" && name!="SHA256SUMS.sig" &&
        name!="QuotaBar-linux-x64.tar.gz" && name!="QuotaBar-linux-arm64.tar.gz")) return false;
    auto proxy=proxysettings::curlUrl(proxysettings::load());
    if(proxy.empty()) return false; // Invoked only for a configured proxy; never retry directly.
    auto url="https://github.com/Xoma163/quota-bar/releases/download/build-"+build+"/"+name;
    std::unique_ptr<CURL,decltype(&curl_easy_cleanup)> h(curl_easy_init(),curl_easy_cleanup);
    if(!h) return false;
    auto set=[&](CURLoption k,auto v){return curl_easy_setopt(h.get(),k,v)==CURLE_OK;};
    return set(CURLOPT_PROXY,proxy.c_str()) && set(CURLOPT_NOPROXY,"") && set(CURLOPT_URL,url.c_str()) &&
        set(CURLOPT_PROTOCOLS_STR,"https") && set(CURLOPT_REDIR_PROTOCOLS_STR,"https") && set(CURLOPT_FOLLOWLOCATION,1L) &&
        set(CURLOPT_FAILONERROR,1L) && set(CURLOPT_TIMEOUT,180L) && set(CURLOPT_MAXFILESIZE_LARGE,curl_off_t(128*1024*1024)) &&
        curl_easy_perform(h.get())==CURLE_OK;
}
#endif
