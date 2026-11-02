#include "MahjongCore.h"
#include <iostream>
#include <stdexcept>
#include <algorithm>
#include <chrono>
using namespace mj;
static int checks=0;
static void check(bool value,const char* message){++checks;if(!value)throw std::runtime_error(message);}
static Player P(std::initializer_list<int> tiles){Player p;p.hand=tiles;return p;}
static bool has(const Win& w,const std::string& name){for(auto p:w.patterns)if(p.name==name)return true;return false;}
static bool legal(const Match& m,int p,Kind k,int t=-1){auto a=m.Legal(p);return std::find(a.begin(),a.end(),Action{k,t})!=a.end();}
static Match fixture(Player p,Phase phase=Phase::Turn){Match m;m.Start(1,0,true);m.players={};m.players[0]=p;m.phase=phase;m.current=0;m.source=0;m.chain=0;m.afterKong=false;m.wall={1,2,3,4,5,6};return m;}
static void passOthers(Match& m){for(int a=0;a<3;++a)if(legal(m,a,Kind::Pass))check(m.Submit(a,{Kind::Pass,-1}),"pass response");}
int main(int argc,char** argv){try{
    Rules r;
    auto plain=P({0,1,2,3,4,5,9,10,11,15,16,17,18,18});plain.drawn=18;
    auto w=Evaluate(plain,18,true,false,false);check(w.valid && w.raw==1,"plain self draw");
    check(Shanten(plain.hand,0)==-1,"complete shanten");
    auto seven=P({0,0,1,1,4,4,9,9,11,11,18,18,20,20});w=Evaluate(seven,20,true,false,false);check(w.valid && has(w,"七对") && w.raw==4,"seven pairs");
    auto dragon=P({0,0,0,0,4,4,9,9,11,11,18,18,20,20});w=Evaluate(dragon,20,true,false,false);check(w.valid && w.raw==8 && !has(w,"暗四归") && !has(w,"七对"),"dragon exclusions");check(Shanten(dragon.hand,0)==-1,"quad seven shanten");
    auto ka=P({0,1,2,3,5,9,10,11,15,16,17,18,18});w=Evaluate(ka,4,false,false,false);check(w.valid && has(w,"卡五星"),"winning 5 in 456");
    auto notka=P({3,4,5,9,10,11,15,16,17,18,18,18,20});w=Evaluate(notka,20,false,false,false);check(w.valid && !has(w,"卡五星"),"existing 456 not ka5");
    auto three=P({18,18,18,19,19,19,20,20,20,0,1,2,9,9});w=Evaluate(three,9,true,false,false);check(w.valid && has(w,"大三元"),"big dragons");
    auto small=P({18,18,18,19,19,19,20,20,0,1,2,9,10,11});w=Evaluate(small,11,true,false,false);check(w.valid && has(w,"小三元"),"small dragons");
    auto four=P({0,0,0,0,1,2,9,10,11,15,16,17,18,18});w=Evaluate(four,18,true,false,false);check(w.valid && has(w,"暗四归"),"concealed four receipt");
    auto ming=P({0,1,2,9,10,11,15,16,17,18,18});ming.melds={{0,Kind::Pong,1}};w=Evaluate(ming,18,true,false,false);check(w.valid && has(w,"明四归"),"exposed four");
    auto grab=P({18,18});grab.melds={{0,Kind::Pong,1},{3,Kind::Pong,2},{9,Kind::Pong,1},{12,Kind::Pong,2}};w=Evaluate(grab,18,true,false,false);check(w.valid && has(w,"手抓一") && has(w,"碰碰胡") && w.raw==4,"single hand stacks");
    auto pure=P({0,0,0,1,1,1,2,2,2,3,3,3,4,4});w=Evaluate(pure,4,true,false,false);check(w.raw==8 && w.capped==8,"pure triplets cap");
    auto m=fixture(plain);check(m.Submit(0,{Kind::Hu,18}),"plain hu");check(m.delta==std::array<int,3>{2,-1,-1},"plain self payment");
    m=fixture(pure);m.players[0].drawn=4;m.players[0].ready=true;check(m.Submit(0,{Kind::Hu,4}),"ready hu");check(m.delta==std::array<int,3>{32,-16,-16},"ready capped self payment");
    auto wait=pure;wait.hand.pop_back();wait.drawn=-1;wait.ready=true;wait.lockedWaits=Waits(wait);
    m=fixture(P({4,7,8,9,10,11,12,13,14,15,16,17,20,20}));m.players[1]=wait;check(m.Submit(0,{Kind::Discard,4}),"offer for package");check(m.Submit(1,{Kind::Hu,4}),"package hu");passOthers(m);check(m.delta==std::array<int,3>{-32,32,0},"ready package 32");
    // A single discard may be claimed by two winners; no physical tile duplication.
    m=fixture(P({4,7,8,9,10,11,12,13,14,15,16,17,20,20}));m.players[1]=wait;m.players[2]=wait;check(m.Submit(0,{Kind::Discard,4}),"double offer");check(m.Submit(1,{Kind::Hu,4}),"first double hu");check(m.phase==Phase::Responses,"wait for second response");check(m.Submit(2,{Kind::Hu,4}),"second double hu");check(m.winners.size()==2 && m.nextDealer==0,"double dealer");
    auto konghand=P({0,0,0,0,1,1,1,1,9,10,11,18,18,20});m=fixture(konghand);check(m.Submit(0,{Kind::KongClosed,0}),"closed kong");check(m.delta[0]==4,"closed payment");check(m.Submit(0,{Kind::KongClosed,1}),"chain kong");check(m.delta[0]==12 && m.chain==2,"chain doubles");
    auto direct=P({0,0,0,1,2,3,9,10,11,15,16,17,18});m=fixture(P({0,1,2,3,4,5,6,7,8,9,10,11,18,18}));m.players[1]=direct;check(m.Submit(0,{Kind::Discard,0}),"direct offer");check(m.Submit(1,{Kind::KongOpen,0}),"direct kong");passOthers(m);check(m.delta==std::array<int,3>{-2,2,0},"direct payment");
    auto added=P({4,0,1,2,9,10,11,15,16,17,18});added.melds={{4,Kind::Pong,1}};m=fixture(added);m.players[1]=ka;check(m.Submit(0,{Kind::KongAdded,4}),"added attempt");check(m.delta[0]==0,"no payment before rob response");check(m.Submit(1,{Kind::Hu,4}),"rob hu");passOthers(m);check(m.players[0].melds[0].kind==Kind::Pong && m.chain==0 && m.payments.size()==1,"rob cancels kong");check(has(m.winningHands[1],"抢补杠"),"rob pattern");
    m=fixture(added);check(m.Submit(0,{Kind::KongAdded,4}),"unrobbed added");passOthers(m);check(m.delta==std::array<int,3>{2,-1,-1},"added payment");
    m=fixture(plain);m.wall.clear();check(!legal(m,0,Kind::KongClosed,0),"last tile no kong");check(m.Submit(0,{Kind::Discard,18}),"last discard");passOthers(m);check(m.phase==Phase::Finished && m.winners.empty() && m.nextDealer==m.dealer,"draw dealer");
    m=fixture(konghand);m.players[0].ready=true;m.players[0].drawn=20; // incompatible locked waits reject kong
    m.players[0].lockedWaits={7};check(!legal(m,0,Kind::Discard,0) && !legal(m,0,Kind::KongClosed,0),"ready locks hand and waits");
    m=fixture(P({4,7,8,9,10,11,12,13,14,15,16,17,20,20}));m.players[1]=ka;m.players[1].blocked=true;check(m.Submit(0,{Kind::Discard,4}),"blocked offer");check(!legal(m,1,Kind::Hu,4),"missed hu lock");
    m=fixture(P({4,7,8,9,10,11,12,13,14,15,16,17,20,20}));m.players[2]=ka;m.wall={1,2,3,4};
    check(m.Submit(0,{Kind::Discard,4}) && legal(m,2,Kind::Hu,4),"real missed hu offered");
    check(m.Submit(2,{Kind::Pass,-1}),"real missed hu pass");check(m.players[2].blocked,"pass sets missed hu flag");
    check(m.Submit(1,{Kind::Discard,4}),"intervening discard");check(!m.players[2].blocked && m.current==2,"own next draw releases missed hu");
    auto lockedReady=P({0,0,0,3,4,5,9,10,11,15,16,17,18});lockedReady.ready=true;lockedReady.lockedWaits=Waits(lockedReady);lockedReady.hand.push_back(0);lockedReady.drawn=0;
    m=fixture(lockedReady);check(legal(m,0,Kind::KongClosed,0),"ready kong preserves waits");check(m.Submit(0,{Kind::KongClosed,0}) && m.players[0].lockedWaits==lockedReady.lockedWaits,"ready kong accepted");
    m=fixture(konghand);check(m.Submit(0,{Kind::KongClosed,0}),"draw retains kong setup");m.wall.clear();int kongGain=m.delta[0];int discard=m.players[0].hand.back();check(m.Submit(0,{Kind::Discard,discard}),"draw after kong discard");passOthers(m);check(m.phase==Phase::Finished && m.delta[0]==kongGain && kongGain==4,"draw retains kong ledger");
    m=fixture(P({4,7,8,9,10,11,12,13,14,15,16,17,20,20}));m.players[1]=ka;m.wall.clear();check(m.Submit(0,{Kind::Discard,4}) && legal(m,1,Kind::Hu,4),"last discard still permits hu");check(m.Submit(1,{Kind::Hu,4}),"last discard hu accepted");passOthers(m);check(m.winners.size()==1,"last discard winner");
    Match original,replay;original.Start(42,2,true);replay.Start(42,2,true);for(int i=0;i<3;++i)check(original.players[i].hand==replay.players[i].hand,"deterministic deal");check(original.wall==replay.wall,"deterministic wall");
    auto oldLog=original.log;check(!original.Submit(0,{Kind::Discard,20}) && original.log==oldLog,"illegal action does not mutate");
    // Decisions are identical when hidden information changes but Observation does not.
    auto view=original.View(2);auto decision=DecideLegacy(view);std::reverse(original.wall.begin(),original.wall.end());std::swap(original.players[0].hand,original.players[1].hand);check(DecideLegacy(original.View(2))==decision,"AI hidden-information independence");
    const int games=argc>1?std::stoi(argv[1]):1000;int draws=0,hu=0,kongs=0;auto start=std::chrono::steady_clock::now();
    for(int n=0;n<games;++n){Match game,copy;game.Start(uint32_t(n+100),n%3,true,(n%42)*2);copy.Start(uint32_t(n+100),n%3,true,(n%42)*2);int steps=0;
        while(game.phase!=Phase::Finished){std::string error;check(game.Invariant(&error),error.c_str());check(++steps<800,"simulation timeout");bool moved=false;
            for(int a=0;a<3;++a){auto v=game.View(a);if(v.legal.empty())continue;Action action;
                // Full heuristic AI on a representative batch; broader seeded policy fuzzes state transitions.
                if(n<12 || argc>2)action=DecideLegacy(v);
                else {action=v.legal[(n+steps*7)%v.legal.size()];for(auto x:v.legal)if(x.kind==Kind::Hu){action=x;break;}}
                if(action.kind==Kind::KongAdded||action.kind==Kind::KongClosed||action.kind==Kind::KongOpen)++kongs;
                check(game.Submit(a,action),"legal action accepted");check(copy.Submit(a,action),"replay legal action");check(game.wall==copy.wall && game.scores==copy.scores && game.phase==copy.phase && game.log==copy.log,"deterministic action replay");moved=true;break;
            }check(moved,"no pending action");
        }
        std::string error;check(game.Invariant(&error),error.c_str());if(game.winners.empty())++draws;else ++hu;
        if(n%100==0)std::cout<<"simulated "<<n<<std::endl;
    }
    auto elapsed=std::chrono::duration<double>(std::chrono::steady_clock::now()-start).count();
    std::cout<<"PASS checks="<<checks<<" games="<<games<<" wins="<<hu<<" draws="<<draws<<" kong_actions="<<kongs<<" seconds="<<elapsed<<std::endl;return 0;
}catch(const std::exception& e){std::cerr<<"FAIL after "<<checks<<": "<<e.what()<<std::endl;return 1;}}
