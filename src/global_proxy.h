#pragma once
#include <charconv>
#include <string>
#include <stdexcept>
#include <cctype>

namespace proxysettings {
// Never include the input in exceptions. The entire URI is a credential.
inline std::string curlUrl(const std::string& raw) {
    if(raw.empty()) return {};
    auto invalid=[] { throw std::runtime_error("Invalid proxy URL"); };
    bool socks=raw.rfind("socks5://",0)==0;
    if((!socks && raw.rfind("http://",0)!=0) || raw.size()>1024) invalid();
    auto authority=raw.substr(socks?9:7);
    if(authority.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789.-_~:%@[]")!=authority.npos) invalid();
    auto at=authority.find('@');
    if(at!=authority.npos) {
        auto info=authority.substr(0,at); auto sep=info.find(':');
        if(sep==0 || sep==info.npos || sep+1==info.size()) invalid();
        for(size_t i=0;i<info.size();++i) if(info[i]=='%') {
            if(i+2>=info.size() || !std::isxdigit((unsigned char)info[i+1]) || !std::isxdigit((unsigned char)info[i+2])) invalid();
            i+=2;
        }
    }
    auto endpoint=authority.substr(at==authority.npos?0:at+1);auto colon=endpoint.rfind(':');
    if(colon==endpoint.npos || !colon) invalid();
    auto host=endpoint.substr(0,colon);
    if(host.front()=='[' && host.back()==']') {
        auto addr=host.substr(1,host.size()-2);
        if(addr.find(':')==addr.npos || addr.find_first_not_of("0123456789abcdefABCDEF:.")!=addr.npos) invalid();
    } else if(host.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789.-")!=host.npos) invalid();
    unsigned port=0;auto end=endpoint.data()+endpoint.size();auto r=std::from_chars(endpoint.data()+colon+1,end,port);
    if(r.ec!=std::errc{} || r.ptr!=end || !port || port>65535) invalid();
    return socks?"socks5h://"+authority:raw;
}
std::string load();
bool test(const std::string& draft);
void save(const std::string&);
}
