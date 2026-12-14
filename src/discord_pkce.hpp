#pragma once
#include <bcrypt.h>
#include <string>
#include <stdexcept>
#pragma comment(lib,"bcrypt.lib")
namespace gm::discord {
inline std::string PkceChallenge(const std::string& verifier) {
    BCRYPT_ALG_HANDLE algorithm{};
    if(BCryptOpenAlgorithmProvider(&algorithm,BCRYPT_SHA256_ALGORITHM,nullptr,0)<0) throw std::runtime_error("sha256");
    unsigned char digest[32]{};
    auto status=BCryptHash(algorithm,nullptr,0,reinterpret_cast<PUCHAR>(const_cast<char*>(verifier.data())),ULONG(verifier.size()),digest,sizeof(digest));
    BCryptCloseAlgorithmProvider(algorithm,0); if(status<0) throw std::runtime_error("sha256");
    constexpr char alphabet[]="ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";
    std::string out; unsigned bits=0,value=0;
    for(auto c:digest) { value=(value<<8)|c; bits+=8; while(bits>=6) { bits-=6; out+=alphabet[(value>>bits)&63]; } }
    if(bits) out+=alphabet[(value<<(6-bits))&63]; return out;
}
}
