#include "../src/common.hpp"
#include <iostream>
// Uses the exact production transport and gate, without IRIS_AUTH_TESTING.
// Prints status/error codes only; never tokens, authorization URLs or account IDs.
int main() {
    if(gm::AuthAllowed()) { std::cerr<<"FAIL unlocked at startup\n"; return 1; }
    std::cout<<"PASS production gate starts locked\n"<<std::flush;
    gm::BeginDiscordLogin();
    auto deadline=GetTickCount64()+420000;
    gm::discord::Status previous=gm::discord::Status::SignedOut;
    uint64_t firstCheck{};
    while(GetTickCount64()<deadline) {
        auto view=gm::discord::session.Read();
        if(view.status!=previous) {
            std::cout<<"AUTH status="<<int(view.status)<<" stage="<<int(view.stage)
                <<" http="<<view.httpStatus<<" system="<<view.systemError<<'\n'<<std::flush;
            previous=view.status;
        }
        using S=gm::discord::Status;
        if(view.status==S::Granted&&gm::AuthAllowed()) {
            if(!firstCheck) {
                firstCheck=view.verifiedAt;
                std::cout<<"PASS real Discord token exchange and exact guild/role membership; waiting for periodic recheck\n"<<std::flush;
            } else if(view.verifiedAt>firstCheck) {
                std::cout<<"PASS real periodic membership recheck\n";
                gm::LogoutDiscord();
                if(gm::AuthAllowed()) { std::cerr<<"FAIL logout did not lock\n"; return 1; }
                Sleep(1000);
                if(gm::AuthAllowed()) { std::cerr<<"FAIL late grant after logout\n"; return 1; }
                std::cout<<"PASS logout locks production gate; no late regrant\n"<<std::flush;
                return 0;
            }
        }
        if(view.status==S::Denied||view.status==S::NotMember) {
            if(gm::AuthAllowed()) { std::cerr<<"FAIL unauthorized member allowed\n"; return 1; }
            std::cout<<"PASS real unauthorized membership blocked; authorized account test still needed\n"<<std::flush;
            return 2;
        }
        if(view.status!=S::Browser&&view.status!=S::Checking&&view.status!=S::Granted) {
            gm::LogoutDiscord(); std::cout<<"INCOMPLETE live authorization\n"<<std::flush; return 3;
        }
        Sleep(100);
    }
    gm::LogoutDiscord(); std::cout<<"INCOMPLETE authorization timed out\n"<<std::flush; return 4;
}
