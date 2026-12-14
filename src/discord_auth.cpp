#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <winsock2.h>
#include <ws2tcpip.h>
#include "common.hpp"
#include "discord_protocol.hpp"
#include "discord_pkce.hpp"
#include <winhttp.h>
#include <bcrypt.h>
#include <shellapi.h>
#include <memory>
#pragma comment(lib,"winhttp.lib")
#pragma comment(lib,"bcrypt.lib")
#pragma comment(lib,"ws2_32.lib")
#pragma comment(lib,"shell32.lib")

namespace gm {
namespace {
using namespace discord;
struct NetworkFailure:std::runtime_error {
    unsigned code;
    explicit NetworkFailure(unsigned value=GetLastError()):std::runtime_error("network"),code(value) {}
};
struct Internet {
    HINTERNET handle{};
    explicit Internet(HINTERNET value):handle(value) { if(!handle) throw NetworkFailure(); }
    ~Internet() { WinHttpCloseHandle(handle); }
    Internet(const Internet&)=delete;
};
struct Socket {
    SOCKET handle{INVALID_SOCKET};
    explicit Socket(SOCKET value):handle(value) {}
    ~Socket() { if(handle!=INVALID_SOCKET) closesocket(handle); }
    Socket(const Socket&)=delete;
};
struct HttpReply { DWORD code{}; std::string body; };
std::atomic<uint64_t> rateUntil{};
std::wstring Wide(const std::string& value) { return std::wstring(value.begin(),value.end()); }
HttpReply Request(const wchar_t* verb,const std::wstring& path,const std::string& body={},const std::string& access={}) {
    Internet http(WinHttpOpen(L"PetitPlanet-Iris/DiscordOAuth",WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,
        WINHTTP_NO_PROXY_NAME,WINHTTP_NO_PROXY_BYPASS,0));
    WinHttpSetTimeouts(http.handle,5000,5000,5000,5000);
    Internet host(WinHttpConnect(http.handle,L"discord.com",INTERNET_DEFAULT_HTTPS_PORT,0));
    Internet request(WinHttpOpenRequest(host.handle,verb,path.c_str(),nullptr,WINHTTP_NO_REFERER,
        WINHTTP_DEFAULT_ACCEPT_TYPES,WINHTTP_FLAG_SECURE));
    DWORD redirects=WINHTTP_OPTION_REDIRECT_POLICY_NEVER,disable=WINHTTP_DISABLE_COOKIES;
    if(!WinHttpSetOption(request.handle,WINHTTP_OPTION_REDIRECT_POLICY,&redirects,sizeof(redirects))||
        !WinHttpSetOption(request.handle,WINHTTP_OPTION_DISABLE_FEATURE,&disable,sizeof(disable))) throw NetworkFailure();
    std::wstring headers=L"Accept: application/json\r\n";
    if(!body.empty()) headers+=L"Content-Type: application/x-www-form-urlencoded\r\n";
    if(!access.empty()) headers+=L"Authorization: Bearer "+Wide(access)+L"\r\n";
    if(!WinHttpSendRequest(request.handle,headers.c_str(),DWORD(headers.size()),
        body.empty()?WINHTTP_NO_REQUEST_DATA:const_cast<char*>(body.data()),DWORD(body.size()),DWORD(body.size()),0)||
        !WinHttpReceiveResponse(request.handle,nullptr)) throw NetworkFailure();
    HttpReply reply; DWORD size=sizeof(reply.code);
    if(!WinHttpQueryHeaders(request.handle,WINHTTP_QUERY_STATUS_CODE|WINHTTP_QUERY_FLAG_NUMBER,
        WINHTTP_HEADER_NAME_BY_INDEX,&reply.code,&size,WINHTTP_NO_HEADER_INDEX)) throw NetworkFailure();
    auto deadline=GetTickCount64()+15000;
    for(;;) {
        char buffer[4096]; DWORD read{};
        if(GetTickCount64()>deadline) throw NetworkFailure(ERROR_WINHTTP_TIMEOUT);
        if(!WinHttpReadData(request.handle,buffer,sizeof(buffer),&read)) throw NetworkFailure();
        if(!read) break;
        if(reply.body.size()+read>65536) throw std::runtime_error("http size");
        reply.body.append(buffer,read);
    }
    if(reply.code==429) {
        double seconds=60;
        try { auto json=Parse(reply.body); if(json.contains("retry_after")&&json["retry_after"].is_number())
            seconds=std::max(60.0,json["retry_after"].get<double>()); } catch(...) {}
        if(!std::isfinite(seconds)||seconds>31536000) seconds=31536000;
        rateUntil=GetTickCount64()+uint64_t(seconds*1000)+1000;
    }
    return reply;
}
std::string RandomHex() {
    unsigned char bytes[32]{};
    if(BCryptGenRandom(nullptr,bytes,sizeof(bytes),BCRYPT_USE_SYSTEM_PREFERRED_RNG)<0) throw std::runtime_error("random");
    const char hex[]="0123456789abcdef"; std::string out;
    for(auto c:bytes) { out+=hex[c>>4]; out+=hex[c&15]; } return out;
}
void ReplyBrowser(SOCKET client,bool accepted) {
    const std::string text=accepted?"Discord authorization received. Return to Iris to see the membership check result.":
        "This callback was not accepted. Return to Iris and start login again.";
    std::string response="HTTP/1.1 "+std::string(accepted?"200 OK":"400 Bad Request")+
        "\r\nContent-Type: text/plain; charset=utf-8\r\nCache-Control: no-store\r\nReferrer-Policy: no-referrer\r\nConnection: close\r\nContent-Length: "+
        std::to_string(text.size())+"\r\n\r\n"+text;
    send(client,response.data(),int(response.size()),0);
}
Callback BrowserLogin(uint64_t generation,const std::string& verifier) {
    Socket listener(socket(AF_INET,SOCK_STREAM,IPPROTO_TCP));
    if(listener.handle==INVALID_SOCKET) throw std::runtime_error("socket");
    BOOL exclusive=TRUE;
    if(setsockopt(listener.handle,SOL_SOCKET,SO_EXCLUSIVEADDRUSE,reinterpret_cast<const char*>(&exclusive),sizeof(exclusive))!=0)
        throw std::runtime_error("socket options");
    sockaddr_in local{}; local.sin_family=AF_INET; local.sin_port=htons(Port); local.sin_addr.s_addr=htonl(INADDR_LOOPBACK);
    if(bind(listener.handle,reinterpret_cast<sockaddr*>(&local),sizeof(local))!=0||listen(listener.handle,4)!=0) {
        session.Set(generation,Status::PortBusy); return {};
    }
    const auto nonce=RandomHex();
    auto url="https://discord.com/oauth2/authorize?response_type=code&client_id="+std::string(ClientId)+
        "&redirect_uri="+Encode(Redirect)+"&scope=identify%20guilds.members.read&state="+nonce+
        "&code_challenge="+PkceChallenge(verifier)+"&code_challenge_method=S256&prompt=consent";
    if(!session.Current(generation)) return {};
    if(reinterpret_cast<INT_PTR>(ShellExecuteW(nullptr,L"open",Wide(url).c_str(),nullptr,nullptr,SW_SHOWNORMAL))<=32) {
        session.Set(generation,Status::BrowserError); return {};
    }
    const auto deadline=GetTickCount64()+300000;
    while(session.Current(generation)&&GetTickCount64()<deadline) {
        fd_set read; FD_ZERO(&read); FD_SET(listener.handle,&read); timeval timeout{0,100000};
        int ready=select(0,&read,nullptr,nullptr,&timeout);
        if(ready==SOCKET_ERROR) throw std::runtime_error("select");
        if(!ready) continue;
        sockaddr_in peer{}; int peerSize=sizeof(peer);
        Socket client(accept(listener.handle,reinterpret_cast<sockaddr*>(&peer),&peerSize));
        if(client.handle==INVALID_SOCKET||peer.sin_addr.s_addr!=htonl(INADDR_LOOPBACK)) continue;
        DWORD receiveTimeout=1000;
        setsockopt(client.handle,SOL_SOCKET,SO_RCVTIMEO,reinterpret_cast<const char*>(&receiveTimeout),sizeof(receiveTimeout));
        setsockopt(client.handle,SOL_SOCKET,SO_SNDTIMEO,reinterpret_cast<const char*>(&receiveTimeout),sizeof(receiveTimeout));
        std::string request; auto receiveDeadline=GetTickCount64()+2000;
        while(request.find("\r\n\r\n")==std::string::npos&&request.size()<8192&&GetTickCount64()<receiveDeadline&&session.Current(generation)) {
            char buffer[1024]; int got=recv(client.handle,buffer,sizeof(buffer),0); if(got<=0) break; request.append(buffer,got);
        }
        auto callback=ReadHttpCallback(request,nonce);
        ReplyBrowser(client.handle,callback.valid);
        if(callback.valid) return callback;
    }
    if(session.Current(generation)) session.Set(generation,Status::Timeout);
    return {};
}
Status HttpFailure(DWORD code) {
    return code==429?Status::RateLimited:code==401?Status::Expired:code==404?Status::NotMember:
        code==400||code==403?Status::SetupError:Status::NetworkError;
}
void ClearSecret(std::string& value) { if(!value.empty()) SecureZeroMemory(value.data(),value.size()); value.clear(); }
DWORD WINAPI AuthWorker(void*) {
    WSADATA winsock{};
    if(WSAStartup(MAKEWORD(2,2),&winsock)!=0) { session.Begin(Status::NetworkError); return 1; }
    std::string token,user,name; uint64_t generation{},tokenUntil{},nextCheck{};
    Stage stage=Stage::None;
    for(;;) {
        if(!session.Current(generation)) { ClearSecret(token); user.clear(); name.clear(); tokenUntil=0; }
        if(loginRequested.exchange(false)) {
            generation=session.Generation(); ClearSecret(token); user.clear(); name.clear(); tokenUntil=0;
            try {
                auto verifier=RandomHex(); auto callback=BrowserLogin(generation,verifier);
                if(!callback.valid||!session.Current(generation)) continue;
                if(callback.denied) { session.Set(generation,Status::Cancelled); continue; }
                if(!session.Set(generation,Status::Checking)) continue;
                stage=Stage::Token; session.Diagnostic(generation,stage);
                auto reply=Request(L"POST",L"/api/v10/oauth2/token","grant_type=authorization_code&client_id="+std::string(ClientId)+
                    "&redirect_uri="+Encode(Redirect)+"&code="+Encode(callback.code)+"&code_verifier="+Encode(verifier));
                ClearSecret(verifier); ClearSecret(callback.code);
                if(!session.Current(generation)) continue;
                session.Diagnostic(generation,stage,reply.code);
                if(reply.code!=200) { session.Set(generation,HttpFailure(reply.code)); continue; }
                auto parsed=ReadToken(reply.body); ClearSecret(reply.body);
                token=std::move(parsed.access); tokenUntil=GetTickCount64()+parsed.seconds*1000; nextCheck=0;
            } catch(const NetworkFailure& e) {
                session.Diagnostic(generation,stage,0,e.code); session.Set(generation,Status::NetworkError); ClearSecret(token);
            } catch(...) { session.Set(generation,Status::InvalidReply); ClearSecret(token); }
        }
        auto now=GetTickCount64();
        if(!token.empty()&&session.Current(generation)&&now>=nextCheck&&now>=rateUntil.load()) {
            nextCheck=now+60000;
            try {
                if(now>=tokenUntil) { session.Set(generation,Status::Expired); ClearSecret(token); continue; }
                if(user.empty()) {
                    stage=Stage::Profile; session.Diagnostic(generation,stage);
                    auto reply=Request(L"GET",L"/api/v10/users/@me",{},token);
                    session.Diagnostic(generation,stage,reply.code);
                    if(reply.code!=200) { session.Set(generation,HttpFailure(reply.code)); continue; }
                    auto profile=Parse(reply.body); user=String(profile,"id",20); name=String(profile,"username",128);
                    if(!Snowflake(user)) throw std::runtime_error("user id");
                }
                stage=Stage::Membership; session.Diagnostic(generation,stage);
                auto reply=Request(L"GET",L"/api/v10/users/@me/guilds/"+Wide(GuildId)+L"/member",{},token);
                if(!session.Current(generation)) continue;
                session.Diagnostic(generation,stage,reply.code);
                if(reply.code!=200) { session.Set(generation,HttpFailure(reply.code)); continue; }
                auto roles=ReadRoles(reply.body,user);
                session.Grant(generation,GetTickCount64(),tokenUntil,user,name,roles);
            } catch(const NetworkFailure& e) {
                session.Diagnostic(generation,stage,0,e.code); session.Set(generation,Status::NetworkError);
            } catch(...) { session.Set(generation,Status::InvalidReply); }
        }
        Sleep(100);
    }
}
}
void InitializeDiscordAuth() {
    static std::atomic<bool> started{false}; if(started.exchange(true)) return;
    HANDLE worker=CreateThread(nullptr,0,AuthWorker,nullptr,0,nullptr);
    if(worker) CloseHandle(worker); else { started=false; discord::session.Begin(discord::Status::NetworkError); }
}
void BeginDiscordLogin() {
    if(!discord::Snowflake(discord::ClientId)||!discord::Snowflake(discord::GuildId)||!discord::Snowflake(discord::RoleId)) {
        discord::session.Begin(discord::Status::SetupError);
        return;
    }
    if(GetTickCount64()<rateUntil.load()) { discord::session.Begin(discord::Status::RateLimited); return; }
    discord::session.Begin(); discord::loginRequested=true; InitializeDiscordAuth();
}
void LogoutDiscord() {
    discord::loginRequested=false; discord::session.Begin(discord::Status::SignedOut);
}
}
