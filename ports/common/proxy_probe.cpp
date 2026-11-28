#include "global_proxy.h"
#include <curl/curl.h>
#include <memory>

namespace proxysettings {
int probeStatus(const std::string& draft) {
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
        if(!set(CURLOPT_URL,"https://chatgpt.com/backend-api/wham/usage") || !set(CURLOPT_USERAGENT,"QuotaBar") ||
            !set(CURLOPT_WRITEFUNCTION,discard) || !set(CURLOPT_NOSIGNAL,1L) || !set(CURLOPT_TIMEOUT,5L)) return 0;
        auto result=curl_easy_perform(h.get());
        long tunnel=0;curl_easy_getinfo(h.get(),CURLINFO_HTTP_CONNECTCODE,&tunnel);
        if(tunnel==407) return 407;
        if(result==CURLE_OK && curl_easy_getinfo(h.get(),CURLINFO_RESPONSE_CODE,&status)==CURLE_OK) return int(status);
        if(result==CURLE_OPERATION_TIMEDOUT) return -2;
        if(result==CURLE_PEER_FAILED_VERIFICATION || result==CURLE_SSL_CONNECT_ERROR) return -4;
        if(result==CURLE_COULDNT_CONNECT || result==CURLE_COULDNT_RESOLVE_PROXY || result==CURLE_COULDNT_RESOLVE_HOST) return -5;
#if LIBCURL_VERSION_NUM >= 0x074900
        if(result==CURLE_PROXY) return -3;
#endif
        return 0;
    } catch(...) {return -1;}
}
bool test(const std::string& draft){auto s=probeStatus(draft);return s==200 || s==401;}
}
