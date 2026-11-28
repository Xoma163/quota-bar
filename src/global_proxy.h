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
// HTTP status if the API replied, negative category on transport failure.
int probeStatus(const std::string& draft);
inline std::string probeMessage(int status,bool ru) {
    if(status==200 || status==401) return ru?"API OpenAI доступен.":"OpenAI API reachable.";
    if(status==407) return ru?"Прокси отклонил авторизацию (HTTP 407).":"Proxy authentication rejected (HTTP 407).";
    if(status>0) return (ru?"Получен ответ от API OpenAI: HTTP ":"OpenAI API replied: HTTP ")+std::to_string(status)+".";
    switch(status){
    case -1:return ru?"Некорректный адрес прокси.":"Invalid proxy URL.";
    case -2:return ru?"Время ожидания истекло (5 секунд).":"Request timed out (5 seconds).";
    case -3:return ru?"Не удалось согласовать соединение SOCKS5. Проверьте авторизацию и доступ к chatgpt.com.":"SOCKS5 negotiation failed. Check credentials and access to chatgpt.com.";
    case -4:return ru?"Не удалось установить защищённое соединение TLS.":"Could not establish a trusted TLS connection.";
    case -5:return ru?"Не удалось подключиться. Проверьте имя, порт и доступность сервера.":"Could not connect. Check the server name, port and reachability.";
    default:return ru?"Не удалось получить ответ API OpenAI.":"No response from the OpenAI API.";
    }
}
void save(const std::string&);
}
