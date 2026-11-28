#include "global_proxy.h"
#include <curl/curl.h>
#include <memory>

namespace proxysettings {
bool test(const std::string& draft) {
    try {
        auto proxy=curlUrl(draft);
        static const auto initialized=curl_global_init(CURL_GLOBAL_DEFAULT);
        if(initialized!=CURLE_OK) return false;
        std::unique_ptr<CURL,decltype(&curl_easy_cleanup)> h(curl_easy_init(),curl_easy_cleanup);
        if(!h) return false;
        auto set=[&](CURLoption k,auto v){return curl_easy_setopt(h.get(),k,v)==CURLE_OK;};
        if(!proxy.empty() && (!set(CURLOPT_PROXY,proxy.c_str()) || !set(CURLOPT_NOPROXY,""))) return false;
        auto discard=+[](char*,size_t n,size_t m,void*)->size_t{return n*m;};
        long status=0;
        return set(CURLOPT_URL,"https://chatgpt.com/backend-api/wham/usage") && set(CURLOPT_USERAGENT,"QuotaBar/0.2") &&
            set(CURLOPT_WRITEFUNCTION,discard) && set(CURLOPT_NOSIGNAL,1L) && set(CURLOPT_TIMEOUT,15L) &&
            curl_easy_perform(h.get())==CURLE_OK && curl_easy_getinfo(h.get(),CURLINFO_RESPONSE_CODE,&status)==CURLE_OK &&
            (status==200 || status==401);
    } catch(...) {return false;}
}
}
