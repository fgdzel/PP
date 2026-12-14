#pragma once
#include "discord_vmprotect.hpp"
#include <algorithm>
#include <atomic>
#include <cstdint>
#include <mutex>
#include <string>
#include <vector>

#if defined(IRIS_AUTH_TESTING) && defined(_WINDLL)
#error Test authentication must never be enabled in a DLL build.
#endif
namespace gm {
namespace discord {
#if __has_include("discord_config.local.hpp")
#include "discord_config.local.hpp"
#else
inline constexpr char ClientId[]="";
inline constexpr char GuildId[]="";
inline constexpr char RoleId[]="";
#endif
inline constexpr char Redirect[]="http://127.0.0.1:47653/callback";
inline constexpr unsigned short Port=47653;
enum class Status { SignedOut, Browser, Checking, Granted, Denied, NotMember, Cancelled, Timeout, PortBusy,
    NetworkError, RateLimited, InvalidReply, SetupError, Expired, BrowserError };
enum class Stage { None, Token, Profile, Membership };
struct View { Status status{Status::SignedOut}; std::string name,user; uint64_t expires{};
    Stage stage{Stage::None}; unsigned httpStatus{},systemError{}; uint64_t verifiedAt{}; };
// Authorization is a short-lived lease. Cancellation invalidates in-flight work.
class Session {
    mutable std::mutex mutex_;
    View view_;
    const std::string requiredRole_;
    uint64_t generation_{},until_{};
public:
    explicit Session(const char* requiredRole=RoleId) : requiredRole_(requiredRole) {}
    IRIS_VMP_NOINLINE uint64_t Begin(Status status=Status::Browser) {
        IRIS_VMP_VIRTUALIZE();
        std::lock_guard<std::mutex> l(mutex_); ++generation_; until_=0; view_={status}; return generation_;
    }
    uint64_t Generation() const { std::lock_guard<std::mutex> l(mutex_); return generation_; }
    IRIS_VMP_NOINLINE bool Current(uint64_t generation) const {
        IRIS_VMP_MUTATE();
        return generation==Generation();
    }
    IRIS_VMP_NOINLINE bool Set(uint64_t generation,Status status) {
        IRIS_VMP_VIRTUALIZE();
        std::lock_guard<std::mutex> l(mutex_); if(generation!=generation_) return false;
        until_=0; view_.status=status; view_.expires=0; return true;
    }
    void Diagnostic(uint64_t generation,Stage stage,unsigned httpStatus=0,unsigned systemError=0) {
        std::lock_guard<std::mutex> l(mutex_); if(generation!=generation_) return;
        view_.stage=stage; view_.httpStatus=httpStatus; view_.systemError=systemError;
    }
    IRIS_VMP_NOINLINE bool Grant(uint64_t generation,uint64_t now,uint64_t tokenUntil,const std::string& user,
        const std::string& name,const std::vector<std::string>& roles) {
        IRIS_VMP_VIRTUALIZE();
        std::lock_guard<std::mutex> l(mutex_);
        if(generation!=generation_) return false;
        until_=0;
        if(user.empty()||tokenUntil<=now||requiredRole_.empty()||
            std::find(roles.begin(),roles.end(),requiredRole_)==roles.end()) {
            view_={Status::Denied}; return false;
        }
        until_=std::min(tokenUntil,now+90000); view_={Status::Granted,name,user,until_}; view_.verifiedAt=now; return true;
    }
    IRIS_VMP_NOINLINE bool Allowed(uint64_t now) const {
        IRIS_VMP_MUTATE();
        std::lock_guard<std::mutex> l(mutex_);
        return until_&&now<until_;
    }
    View Read() const { std::lock_guard<std::mutex> l(mutex_); return view_; }
};
inline Session session;
inline std::atomic<bool> loginRequested{false};
}
#ifdef IRIS_AUTH_TESTING
inline std::atomic<bool> authTestAccess{true};
inline bool AuthAllowed() { return authTestAccess.load(); }
inline void InitializeDiscordAuth() {}
inline void BeginDiscordLogin() { discord::session.Begin(); }
inline void LogoutDiscord() { authTestAccess=false; discord::session.Begin(discord::Status::SignedOut); }
#else
inline bool AuthAllowed() { return discord::session.Allowed(GetTickCount64()); }
void InitializeDiscordAuth();
void BeginDiscordLogin();
void LogoutDiscord();
#endif
}
