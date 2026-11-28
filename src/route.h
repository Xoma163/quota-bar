#pragma once
#include <string>
#include <stdexcept>
#include <charconv>

namespace route {
struct Config {std::string mode="official", address;};
struct Endpoint {std::string host,prefix; unsigned short port;};
inline Endpoint parse(const Config& c) {
    if(c.mode=="official" && c.address.empty()) return {{},{},443};
    std::string scheme="https://";
    auto invalid=[] {throw std::runtime_error("Invalid connection address");};
    if((c.mode!="api" && c.mode!="api-openai") || c.address.size()>1024 || c.address.compare(0,scheme.size(),scheme)) invalid();
    auto s=c.address.substr(scheme.size());
    if(s.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-.:/_~")!=s.npos) invalid();
    auto slash=s.find('/'); auto authority=s.substr(0,slash);
    auto prefix=slash==s.npos?"":s.substr(slash);
    if(!prefix.empty() && prefix.back()=='/') prefix.pop_back();
    if(prefix.find("//")!=s.npos || (prefix+"/").find("/../")!=s.npos || (prefix+"/").find("/./")!=s.npos) invalid();
    auto colon=authority.find(':');auto host=authority.substr(0,colon);
    if(host.empty() || host.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789.-")!=s.npos) invalid();
    unsigned port=443;
    if(colon!=s.npos) {auto end=authority.data()+authority.size();auto r=std::from_chars(authority.data()+colon+1,end,port);if(r.ec!=std::errc{} || r.ptr!=end || !port || port>65535) invalid();}
    return {host,prefix,static_cast<unsigned short>(port)};
}
inline bool useGateway(const Config& c,bool isUsageHost) {
    return c.mode=="api" || (c.mode=="api-openai" && isUsageHost);
}
inline std::string credentialAccount(const Config& c) {
    if(c.mode=="api-openai") return "openai-for-server/"+c.address;
    if(c.mode=="api") return "server/"+c.address;
    return "openai";
}
inline std::string devicePage(const Config& config,const std::string& supplied) {
    const auto endpoint=parse(config);
    if(supplied.empty()) {
        if(config.mode!="api") return "https://auth.openai.com/codex/device";
        return "https://"+endpoint.host+(endpoint.port==443?"":":"+std::to_string(endpoint.port))+endpoint.prefix+"/codex/device";
    }
    auto page=parse({"api",supplied});
    if((page.host=="auth.openai.com" && page.port==443) ||
       (config.mode=="api" && page.host==endpoint.host && page.port==endpoint.port)) return supplied;
    throw std::runtime_error("Unexpected verification host");
}
inline std::string devicePage(const Config& config,const std::string& supplied,const std::string& complete) {
    const auto manual=devicePage(config,supplied);
    if(complete.empty() || complete.size()>4096 || complete.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789:/-._~?&=%+")!=complete.npos) return manual;
    try {
        auto base=parse({"api",manual});
        auto target=parse({"api",complete.substr(0,complete.find('?'))});
        if(target.host==base.host && target.port==base.port) return complete;
    } catch(const std::exception&) { /* Invalid optional link: keep manual login available. */ }
    return manual;
}
}
