#pragma once
#include "discord_auth.hpp"
#include "../vendor/nlohmann/json.hpp"
#include <map>
#include <sstream>
#include <stdexcept>
namespace gm::discord {
inline bool Snowflake(const std::string& value) {
    return !value.empty()&&value.size()<=20&&std::all_of(value.begin(),value.end(),[](char c){return c>='0'&&c<='9';});
}
inline std::string Encode(const std::string& value) {
    static const char hex[]="0123456789ABCDEF"; std::string out;
    for(unsigned char c:value) {
        if((c>='a'&&c<='z')||(c>='A'&&c<='Z')||(c>='0'&&c<='9')||c=='-'||c=='_'||c=='.'||c=='~') out+=char(c);
        else { out+='%'; out+=hex[c>>4]; out+=hex[c&15]; }
    }
    return out;
}
inline std::string Decode(const std::string& value) {
    auto digit=[](char c)->int { if(c>='0'&&c<='9') return c-'0'; if(c>='a'&&c<='f') return c-'a'+10; if(c>='A'&&c<='F') return c-'A'+10; return -1; };
    std::string out;
    for(size_t i=0;i<value.size();++i) {
        unsigned char c=static_cast<unsigned char>(value[i]);
        if(c=='%') {
            if(i+2>=value.size()||digit(value[i+1])<0||digit(value[i+2])<0) throw std::runtime_error("encoding");
            c=static_cast<unsigned char>(digit(value[i+1])*16+digit(value[i+2])); i+=2;
        } else if(c=='+') c=' ';
        if(c<32||c==127) throw std::runtime_error("control character");
        out+=char(c);
    }
    return out;
}
inline std::map<std::string,std::string> Query(const std::string& text) {
    if(text.size()>8192) throw std::runtime_error("query size");
    std::map<std::string,std::string> result; std::istringstream stream(text); std::string pair;
    while(std::getline(stream,pair,'&')) {
        auto at=pair.find('='); if(at==std::string::npos) throw std::runtime_error("query field");
        auto key=Decode(pair.substr(0,at)),value=Decode(pair.substr(at+1));
        if(!result.emplace(key,value).second) throw std::runtime_error("duplicate field");
    }
    return result;
}
struct Callback { bool valid{},denied{}; std::string code; };
IRIS_VMP_NOINLINE inline Callback ReadCallback(const std::string& target,const std::string& expectedState) {
    IRIS_VMP_VIRTUALIZE();
    try {
        constexpr char prefix[]="/callback?";
        if(expectedState.empty()||target.find('#')!=std::string::npos||target.compare(0,sizeof(prefix)-1,prefix)) return {};
        auto fields=Query(target.substr(sizeof(prefix)-1));
        if(fields["state"]!=expectedState||
            (fields.count("iss")&&fields["iss"]!="https://discord.com")) return {};
        if(fields.count("error")) return {true,true,{}};
        auto code=fields["code"]; if(code.empty()||code.size()>2048) return {};
        return {true,false,code};
    } catch(...) { return {}; }
}
IRIS_VMP_NOINLINE inline Callback ReadHttpCallback(const std::string& request,const std::string& expectedState) {
    IRIS_VMP_VIRTUALIZE();
    if(request.size()>8192||request.find("\r\n\r\n")==std::string::npos) return {};
    std::istringstream lines(request); std::string line,method,target,version,extra;
    if(!std::getline(lines,line)) return {};
    std::istringstream first(line); first>>method>>target>>version;
    if(method!="GET"||version!="HTTP/1.1"||(first>>extra)) return {};
    bool host=false;
    while(std::getline(lines,line)&&line!="\r") {
        auto colon=line.find(':'); if(colon==std::string::npos) return {};
        auto key=line.substr(0,colon);
        std::transform(key.begin(),key.end(),key.begin(),[](unsigned char c){ return c>='A'&&c<='Z'?char(c+32):char(c); });
        if(key!="host") continue;
        if(host) return {};
        auto value=line.substr(colon+1); auto begin=value.find_first_not_of(" \t");
        auto end=value.find_last_not_of(" \t\r");
        if(begin==std::string::npos||value.substr(begin,end-begin+1)!="127.0.0.1:47653") return {};
        host=true;
    }
    return host?ReadCallback(target,expectedState):Callback{};
}
inline nlohmann::json Parse(const std::string& body) {
    if(body.size()>65536) throw std::runtime_error("body size");
    auto value=nlohmann::json::parse(body,[](int depth,nlohmann::json::parse_event_t,nlohmann::json&) {
        if(depth>16) throw std::runtime_error("JSON nesting"); return true;
    });
    if(!value.is_object()) throw std::runtime_error("object required"); return value;
}
inline std::string String(const nlohmann::json& value,const char* key,size_t limit=2048) {
    if(!value.contains(key)||!value.at(key).is_string()) throw std::runtime_error("string required");
    auto text=value.at(key).get<std::string>(); if(text.size()>limit) throw std::runtime_error("string size"); return text;
}
inline bool HasScope(const std::string& text,const std::string& scope) {
    std::istringstream stream(text); std::string part; while(stream>>part) if(part==scope) return true; return false;
}
struct Token { std::string access; uint64_t seconds{}; };
IRIS_VMP_NOINLINE inline Token ReadToken(const std::string& body) {
    IRIS_VMP_VIRTUALIZE();
    auto value=Parse(body); auto access=String(value,"access_token",8192),scope=String(value,"scope");
    if(String(value,"token_type")!="Bearer"||access.empty()||
        !std::all_of(access.begin(),access.end(),[](unsigned char c){return c>32&&c<127;})||
        !HasScope(scope,"identify")||!HasScope(scope,"guilds.members.read")||
        !value.at("expires_in").is_number_unsigned()) throw std::runtime_error("token rejected");
    auto seconds=value.at("expires_in").get<uint64_t>();
    if(!seconds||seconds>31536000) throw std::runtime_error("token lifetime");
    return {access,seconds};
}
IRIS_VMP_NOINLINE inline std::vector<std::string> ReadRoles(const std::string& body,const std::string& user) {
    IRIS_VMP_VIRTUALIZE();
    auto value=Parse(body);
    if(value.contains("user")&&String(value.at("user"),"id",20)!=user) throw std::runtime_error("identity mismatch");
    if(!value.contains("roles")||!value.at("roles").is_array()||value.at("roles").size()>512) throw std::runtime_error("roles required");
    std::vector<std::string> roles;
    for(const auto& role:value.at("roles")) {
        if(!role.is_string()) throw std::runtime_error("role type");
        auto id=role.get<std::string>(); if(!Snowflake(id)) throw std::runtime_error("role id"); roles.push_back(id);
    }
    return roles;
}
}
