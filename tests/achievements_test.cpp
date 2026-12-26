// Real rcheevos, synthetic N64 memory and in-process services. Never touches
// a user's ROM, network, or operating system credential store.
#include "tetrisphere/achievements.h"
#include "achievement_services.h"
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <thread>
#include <chrono>

using namespace tetrisphere;
using namespace tetrisphere::achievements;
#define CHECK(expr) do { if (!(expr)) { std::fprintf(stderr,"check failed at %d: %s\n",__LINE__,#expr); std::abort(); } } while(0)
namespace {
std::atomic<int> awards{}, logins{}, saved{}, removed{};
std::uint64_t vi = 0;
bool auto_login = false;
void tick() {
    frame(++vi);
    std::this_thread::sleep_for(std::chrono::milliseconds(1));
}
template<typename F> void until(F done) {
    for(int i=0;i<2000 && !done();++i) tick();
    CHECK(done());
}
}
namespace tetrisphere::achievements {
Credential restore() { return auto_login ? Credential{"Pilot","SavedToken"}:Credential{}; }
bool remember(const Credential& c) { CHECK(c.user=="Pilot" && c.token=="MockToken"); ++saved; return true; }
bool forget() { ++removed; return true; }
Response post(const std::string& agent,const std::string& data) {
    CHECK(agent.starts_with("Blocksphere/") && agent.find("rcheevos/")!=std::string::npos);
    CHECK(data.find("&h=1")==std::string::npos);
    if(data.starts_with("r=login2&")) {
        ++logins;
        CHECK(data.find("u=Pilot")!=std::string::npos);
        if(auto_login) {
            CHECK(data.find("&t=SavedToken")!=std::string::npos);
            CHECK(data.find("&p=")==std::string::npos);
        } else if(logins==1) return {200,R"({"Success":false,"Error":"Invalid credentials","Code":"invalid_credentials"})"};
        return {200,R"({"Success":true,"User":"Pilot","Token":"MockToken","Score":0,"SoftcoreScore":0,"Messages":0,"Permissions":1,"AccountType":"Registered"})"};
    }
    if(data.starts_with("r=achievementsets&"))
        return {200,R"({"Success":true,"GameId":1234,"Title":"Example","ConsoleId":2,"ImageIconUrl":"https://example.org/test.png","RichPresenceGameId":1234,"RichPresencePatch":"","Sets":[{"AchievementSetId":1111,"GameId":1234,"Title":null,"Type":"core","ImageIconUrl":"https://example.org/test.png","Achievements":[{"ID":5501,"Title":"First steps","Description":"Try the test","Flags":3,"Points":5,"MemAddr":"0xH0001=3","Author":"User1","BadgeName":"00234","Created":1367266583,"Modified":1376929305}],"Leaderboards":[]}]})"};
    if(data.starts_with("r=startsession&")) {
        CHECK(data.find("&h=0")!=std::string::npos);
        return {200,R"({"Success":true,"Unlocks":[],"HardcoreUnlocks":[]})"};
    }
    if(data.starts_with("r=awardachievement&")) {
        CHECK(data.find("&h=0")!=std::string::npos);
        ++awards;
        return {200,R"({"Success":true,"Score":0,"SoftcoreScore":5,"AchievementID":5501,"AchievementsRemaining":0})"};
    }
    CHECK(false);
    return {};
}
}

int main(int argc,char**) {
    auto_login = argc>1;
    std::vector<uint8_t> rom(65536), ram(8*1024*1024);
    rom[0]=0x80; rom[1]=0x37; rom[2]=0x12; rom[3]=0x40;
    initialize(rom,ram.data());
    until([] {return !snapshot().busy;});
    if(auto_login) {
        CHECK(logins==1 && snapshot().remember && snapshot().connected);
        CHECK(snapshot().entries.size()==1 && saved==1);
        open();
        command(ControlsCommand::Previous);
        command(ControlsCommand::Activate);
        shutdown();
        CHECK(removed==1 && !awards);
        return 0;
    }
    CHECK(!snapshot().remember && !logins);
    open();
    using C=ControlsCommand;
    command(C::Activate); type("PilotX"); erase(); command(C::Activate);
    CHECK(snapshot().username=="Pilot");
    command(C::Next); command(C::Activate); type("Discard"); command(C::Back);
    CHECK(!editing() && !snapshot().password_length);
    command(C::Activate); type("Wrong"); command(C::Activate);
    command(C::Next); command(C::Next); command(C::Activate);
    until([] {return !snapshot().busy;});
    CHECK(!snapshot().connected && !snapshot().password_length && !saved);
    command(C::Previous); command(C::Previous); command(C::Activate);
    type("TestPass"); command(C::Activate); command(C::Next); command(C::Activate);
    command(C::Next); command(C::Activate);
    until([] {return !snapshot().busy;});
    CHECK(snapshot().connected && snapshot().entries.size()==1 && saved==1);
    CHECK(!snapshot().entries[0].unlocked);
    command(C::Right);
    CHECK(snapshot().focus==0);
    command(C::Back);
    tick();
    ram[1]=3;
    frame(vi);
    CHECK(notification().empty());
    until([] {return awards==1;});
    CHECK(snapshot().entries[0].unlocked && notification()=="First steps");
    tick(); tick();
    open();
    command(C::Next); command(C::Activate);
    until([] {return removed==1;});
    CHECK(!snapshot().connected && snapshot().entries.empty() && notification().empty());
    shutdown();
    CHECK(awards==1);
}
