#pragma once
#include <string>
#include <stdexcept>
#include <charconv>

namespace route {
struct Config {std::string mode="official", address;};
struct Endpoint {std::string host,prefix; unsigned short port;};
inline Endpoint parse(const Config& c) {
    if(c.mode=="official" && c.address.empty()) return {{},{},443};
    const bool api=c.mode=="api";
    std::string scheme=api?"https://":"http://";
    auto invalid=[] {throw std::runtime_error("Invalid connection address");};
    if((!api && c.mode!="proxy") || c.address.size()>1024 || c.address.compare(0,scheme.size(),scheme)) invalid();
    auto s=c.address.substr(scheme.size());
    if(s.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-.:/_~")!=s.npos) invalid();
    auto slash=s.find('/'); auto authority=s.substr(0,slash);
    auto prefix=slash==s.npos?"":s.substr(slash);
    if(!prefix.empty() && prefix.back()=='/') prefix.pop_back();
    if((!api && !prefix.empty()) || prefix.find("//")!=s.npos || (prefix+"/").find("/../")!=s.npos || (prefix+"/").find("/./")!=s.npos) invalid();
    auto colon=authority.find(':');auto host=authority.substr(0,colon);
    if(host.empty() || host.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789.-")!=s.npos) invalid();
    unsigned port=api?443:80;
    if(colon!=s.npos) {auto end=authority.data()+authority.size();auto r=std::from_chars(authority.data()+colon+1,end,port);if(r.ec!=std::errc{} || r.ptr!=end || !port || port>65535) invalid();}
    return {host,prefix,static_cast<unsigned short>(port)};
}
}
