#pragma once
#include <stdexcept>
#include <string>

namespace account::codex {
inline std::string codexDevicePage(const std::string& supplied,const std::string& complete) {
    auto trusted=[](const std::string& url) {
        return url.size()<=4096 && (url.rfind("https://auth.openai.com/",0)==0 || url.rfind("https://auth.openai.com:443/",0)==0) &&
            url.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789:/-._~?&=%+")==url.npos;
    };
    if(!supplied.empty() && !trusted(supplied)) throw std::runtime_error("Unexpected verification host");
    if(trusted(complete)) return complete;
    return supplied.empty()?"https://auth.openai.com/codex/device":supplied;
}
}
