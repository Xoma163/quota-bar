// Sparkle checks signatures and installs the archive. Its network session does
// not accept QuotaBar's authenticated SOCKS settings, so expose just the two
// release assets on a private, per-session loopback URL. Never forward arbitrary URLs.
#import <Foundation/Foundation.h>
#include <curl/curl.h>
#include <arpa/inet.h>
#include <sys/socket.h>
#include <unistd.h>
#include <fcntl.h>
#include <memory>
#include <cstring>

namespace qbfeed {
struct Payload { NSMutableData* bytes; size_t limit; };
inline size_t append(char* p,size_t size,size_t count,void* context) {
    auto& out=*static_cast<Payload*>(context);
    if(size && count>(out.limit-out.bytes.length)/size) return 0;
    [out.bytes appendBytes:p length:size*count];return size*count;
}
inline NSData* fetch(NSString* url,NSString* proxy,size_t limit) {
    static const auto init=curl_global_init(CURL_GLOBAL_DEFAULT);
    if(init!=CURLE_OK) return nil;
    std::unique_ptr<CURL,decltype(&curl_easy_cleanup)> h(curl_easy_init(),curl_easy_cleanup);
    if(!h) return nil;
    auto set=[&](CURLoption k,auto v){return curl_easy_setopt(h.get(),k,v)==CURLE_OK;};
    Payload data{[NSMutableData data],limit};
    if(proxy.length && (!set(CURLOPT_PROXY,proxy.UTF8String)||!set(CURLOPT_NOPROXY,""))) return nil;
    if(!set(CURLOPT_URL,url.UTF8String)||!set(CURLOPT_PROTOCOLS,long(CURLPROTO_HTTPS))||
       !set(CURLOPT_REDIR_PROTOCOLS,long(CURLPROTO_HTTPS))||!set(CURLOPT_FOLLOWLOCATION,1L)||!set(CURLOPT_MAXREDIRS,5L)||
       !set(CURLOPT_USERAGENT,"QuotaBar")||!set(CURLOPT_TIMEOUT,5L)||!set(CURLOPT_NOSIGNAL,1L)||
       !set(CURLOPT_WRITEFUNCTION,append)||!set(CURLOPT_WRITEDATA,&data)||curl_easy_perform(h.get())!=CURLE_OK) return nil;
    long status=0;return curl_easy_getinfo(h.get(),CURLINFO_RESPONSE_CODE,&status)==CURLE_OK && status==200?data.bytes:nil;
}
inline bool sendAll(int fd,const void* bytes,size_t length) {
    auto p=static_cast<const char*>(bytes);
    while(length){auto n=send(fd,p,length,0);if(n<=0)return false;p+=n;length-=n;}return true;
}
}

@interface QBUpdateFeed : NSObject
@property(nonatomic,readonly) NSString* address;
- (instancetype)initWithProxy:(NSString*)proxy;
@end
@implementation QBUpdateFeed {
    dispatch_source_t _listener;
    NSString *_proxy,*_base,*_archivePath,*_archiveURL;
}
- (NSString*)address {return [_base stringByAppendingString:@"appcast.xml"];}
- (instancetype)initWithProxy:(NSString*)proxy {
    if(!(self=[super init])) return nil;
    int fd=socket(AF_INET,SOCK_STREAM,0);if(fd<0)return nil;
    if(fcntl(fd,F_SETFD,FD_CLOEXEC)<0){close(fd);return nil;}
    sockaddr_in addr{};addr.sin_family=AF_INET;addr.sin_addr.s_addr=htonl(INADDR_LOOPBACK);
    socklen_t len=sizeof addr;
    if(bind(fd,(sockaddr*)&addr,len)||getsockname(fd,(sockaddr*)&addr,&len)||listen(fd,4)){close(fd);return nil;}
    _proxy=[proxy copy];_base=[NSString stringWithFormat:@"http://127.0.0.1:%u/%@/",ntohs(addr.sin_port),NSUUID.UUID.UUIDString];
    _listener=dispatch_source_create(DISPATCH_SOURCE_TYPE_READ,fd,0,dispatch_queue_create("QuotaBar.release",DISPATCH_QUEUE_SERIAL));
    if(!_listener){close(fd);return nil;}
    __weak QBUpdateFeed* weak=self;
    dispatch_source_set_event_handler(_listener,^{
        int peer=accept(fd,nullptr,nullptr);if(peer<0)return;
        if(fcntl(peer,F_SETFD,FD_CLOEXEC)<0){close(peer);return;}
        @autoreleasepool { [weak serve:peer]; } close(peer);
    });
    dispatch_source_set_cancel_handler(_listener,^{close(fd);});dispatch_resume(_listener);return self;
}
- (void)dealloc {if(_listener)dispatch_source_cancel(_listener);}
- (NSData*)feed {
    NSData* remote=qbfeed::fetch(@"https://github.com/Xoma163/quota-bar/releases/latest/download/appcast.xml",_proxy,65536);
    if(!remote)return nil;
    NSString* xml=[[NSString alloc] initWithData:remote encoding:NSUTF8StringEncoding];
    if(!xml || [xml containsString:@"<!DOCTYPE"])return nil;
    NSXMLDocument* doc=[[NSXMLDocument alloc] initWithXMLString:xml options:NSXMLNodeLoadExternalEntitiesNever error:nullptr];
    NSXMLElement* enclosure=(NSXMLElement*)[doc nodesForXPath:@"/rss/channel/item/enclosure" error:nullptr].firstObject;
    NSString* url=[enclosure attributeForName:@"url"].stringValue;
    NSXMLNode* version=[enclosure.parent nodesForXPath:@"./*[local-name()='version']" error:nullptr].firstObject;
    NSString* build=version.stringValue;
    if(!build.length || build.length>12 || [build rangeOfCharacterFromSet:[[NSCharacterSet characterSetWithCharactersInString:@"0123456789"] invertedSet]].location!=NSNotFound)return nil;
    NSString* expected=[NSString stringWithFormat:@"https://github.com/Xoma163/quota-bar/releases/download/build-%@/QuotaBar-macos-universal.zip",build];
    NSString* sig=[enclosure attributeForLocalName:@"edSignature" URI:@"http://www.andymatuschak.org/xml-namespaces/sparkle"].stringValue;
    if(![url isEqual:expected] || [[NSData alloc] initWithBase64EncodedString:sig?:@"" options:0].length!=64)return nil;
    _archiveURL=expected;_archivePath=[NSString stringWithFormat:@"build-%@/QuotaBar-macos-universal.zip",build];
    // Only copy validated fields. Never let release notes, deltas or external
    // links make Sparkle connect outside this bridge. Keep the EdDSA signature.
    return [[NSString stringWithFormat:@"<rss version='2.0' xmlns:sparkle='http://www.andymatuschak.org/xml-namespaces/sparkle'><channel><title>QuotaBar</title><item><title>QuotaBar build-%@</title><sparkle:version>%@</sparkle:version><sparkle:shortVersionString>build-%@</sparkle:shortVersionString><enclosure url='%@%@' type='application/zip' sparkle:edSignature='%@'/></item></channel></rss>",build,build,build,_base,_archivePath,sig] dataUsingEncoding:NSUTF8StringEncoding];
}
- (void)serve:(int)fd {
    timeval timeout{5,0};int one=1;
    setsockopt(fd,SOL_SOCKET,SO_NOSIGPIPE,&one,sizeof one);setsockopt(fd,SOL_SOCKET,SO_RCVTIMEO,&timeout,sizeof timeout);setsockopt(fd,SOL_SOCKET,SO_SNDTIMEO,&timeout,sizeof timeout);
    char buf[4096];size_t used=0;
    do{auto n=recv(fd,buf+used,sizeof(buf)-used,0);if(n<=0)return;used+=n;}while(!memchr(buf,'\n',used)&&used<sizeof buf);
    NSString* req=[[NSString alloc] initWithBytes:buf length:used encoding:NSASCIIStringEncoding];
    NSArray* parts=[[req componentsSeparatedByString:@"\r\n"].firstObject componentsSeparatedByString:@" "];
    NSData* data=nil;NSString* type=@"application/octet-stream";
    if(parts.count==3 && [parts[0] isEqual:@"GET"]){
        NSString* path=[NSURL URLWithString:_base].path;
        if([parts[1] isEqual:[path stringByAppendingPathComponent:@"appcast.xml"]]){data=[self feed];type=@"application/xml";}
        else if(_archivePath && [parts[1] isEqual:[path stringByAppendingPathComponent:_archivePath]])data=qbfeed::fetch(_archiveURL,_proxy,128*1024*1024);
    }
    NSString* header=[NSString stringWithFormat:@"HTTP/1.1 %@\r\nConnection: close\r\nContent-Type: %@\r\nContent-Length: %lu\r\n\r\n",data?@"200 OK":@"502 Bad Gateway",type,(unsigned long)data.length];
    if(qbfeed::sendAll(fd,header.UTF8String,header.length)&&data)qbfeed::sendAll(fd,data.bytes,data.length);
}
@end
