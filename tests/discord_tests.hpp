#pragma once
#include "../src/discord_protocol.hpp"
#include "../src/discord_pkce.hpp"
void TestDiscordAuth() {
    using namespace gm::discord;
    require(PkceChallenge("dBjftJeZ4CVP-mB92K27uhbUJU1p1r_wW1gFWFOEjXk")=="E9Melhoa2OwvFrEMTJguCHaoeK1t8URWbuGJSstw-cM",
        "Discord S256 PKCE matches RFC 7636 test vector");
    constexpr char testRoleId[]="123456789012345678";
    Session lease{testRoleId}; auto gen=lease.Begin();
    Session unconfigured{""}; auto unconfiguredGen=unconfigured.Begin();
    require(!unconfigured.Grant(unconfiguredGen,100,100000,"42","name",{""}),"Discord denies access with no configured role");
    require(!lease.Allowed(100),"Discord starts locked");
    require(!lease.Grant(gen,100,100000,"42","name",{"Iris Beta"}),"Discord checks role ID rather than name");
    require(lease.Grant(gen,100,100000,"42","name",{testRoleId}),"Discord exact role grants access");
    require(lease.Allowed(90099)&&!lease.Allowed(90100),"Discord lease expires without a successful recheck");
    auto next=lease.Begin();
    require(!lease.Grant(gen,100,100000,"42","name",{testRoleId})&&!lease.Allowed(100),"Cancelled Discord login cannot grant late access");
    require(lease.Grant(next,100,500,"42","name",{testRoleId})&&!lease.Allowed(500),"Discord token expiry bounds lease");
    lease.Set(next,Status::NetworkError);
    require(!lease.Allowed(101),"Discord failed membership check revokes lease");
    lease.Diagnostic(next,Stage::Token,400,0);
    require(lease.Read().httpStatus==400&&lease.Read().stage==Stage::Token,"Discord exposes only structured failure diagnostics");
    lease.Diagnostic(gen,Stage::Profile,200,0);
    require(lease.Read().httpStatus==400,"Discord stale network result cannot overwrite current diagnostics");
    require(!lease.Grant(next,100,500,"42","name",{}),"Discord removed role denies access");
    auto cb=ReadCallback("/callback?code=hello%2Bworld&state=nonce&iss=https%3A%2F%2Fdiscord.com","nonce");
    require(cb.valid&&!cb.denied&&cb.code=="hello+world","Discord callback decoded once");
    for(const auto* bad:{"/callback?code=x&state=other","/callback?code=x&state=nonce&state=nonce",
        "/callback?code=x&state=nonce&iss=https://example.com","/callback?code=%0D%0A&state=nonce",
        "/callback?state=nonce","/other?code=x&state=nonce","/callback?code=x&state=nonce#frag",
        "/callback?code=%XX&state=nonce"})
        require(!ReadCallback(bad,"nonce").valid,"Discord malformed or forged callback rejected");
    require(ReadCallback("/callback?error=access_denied&state=nonce","nonce").denied,"Discord consent denial recognized");
    const std::string request="GET /callback?code=x&state=nonce HTTP/1.1\r\n";
    require(ReadHttpCallback(request+"Host: 127.0.0.1:47653\r\n\r\n","nonce").valid,"Discord loopback Host accepted");
    require(!ReadHttpCallback(request+"Host: example.com\r\n\r\n","nonce").valid,"Discord foreign Host rejected");
    require(!ReadHttpCallback(request+"Host: 127.0.0.1:47653\r\nHost: 127.0.0.1:47653\r\n\r\n","nonce").valid,"Discord duplicate Host rejected");
    require(Encode("http://127.0.0.1:47653/callback")=="http%3A%2F%2F127.0.0.1%3A47653%2Fcallback","Discord redirect encoded correctly");
    const std::string good=R"({"access_token":"test-token","token_type":"Bearer","scope":"identify guilds.members.read","expires_in":3600})";
    require(ReadToken(good).seconds==3600,"Discord scoped token parsed");
    auto reject=[](auto fn){try { fn(); return false; } catch(...) { return true; }};
    for(const auto* bad:{R"({"access_token":"x","token_type":"Bearer","scope":"identify","expires_in":3600})",
        R"({"access_token":"x","token_type":"Bearer","scope":"identify guilds.members.read","expires_in":-1})",
        R"({"access_token":"x\r\nHeader: x","token_type":"Bearer","scope":"identify guilds.members.read","expires_in":3600})"})
        require(reject([&]{ReadToken(bad);}),"Discord invalid token rejected");
    const auto body=std::string("{\"user\":{\"id\":\"42\"},\"roles\":[\"")+testRoleId+"\"]}";
    require(ReadRoles(body,"42")==std::vector<std::string>{testRoleId},"Discord snowflakes retain exact 64-bit decimal value");
    require(reject([&]{ReadRoles(body,"43");}),"Discord mismatched member identity rejected");
    const auto numericRoles=std::string("{\"roles\":[")+testRoleId+"]}";
    require(reject([&]{ReadRoles(numericRoles,"42");}),"Discord numeric role IDs rejected");
    require(reject([&]{ReadRoles("{}","42");}),"Discord missing role list cannot grant access");
    gm::authTestAccess=false;
    gm::SharedState queue;
    require(!queue.Push({gm::Action::Teleport})&&queue.Drain().empty(),"Discord gate rejects commands while signed out");
    gm::authTestAccess=true;
    require(queue.Push({gm::Action::Teleport}),"Discord gate allows commands after authorization");
}
