#include "MahjongAI.h"
#include <algorithm>
#include <chrono>
#include <iostream>
#include <stdexcept>
#include <thread>
using namespace mj;
static int checks=0;
static void check(bool ok,const char* message){++checks;if(!ok)throw std::runtime_error(message);}
static Match lateFixture(std::array<Player,3> players,int wallSize){
    Counts left{};left.fill(4);for(int a=0;a<3;++a){for(int t:players[a].hand)--left[t];for(auto m:players[a].melds)left[m.tile]-=m.kind==Kind::Pong?3:4;}
    int discardSeat=0;std::vector<int> wall;for(int t=20;t>=0;--t){check(left[t]>=0,"fixture physical limit");for(int n=0;n<left[t];++n){if(players[2].hand.size()<13)players[2].hand.push_back(t);else if(int(wall.size())<wallSize)wall.push_back(t);else players[(discardSeat++)%3].river.push_back(t);}}
    Observation context;context.current=0;context.phase=Phase::Turn;return Match::Sampled(context,players,wall);
}
static Match knownWallFixture(std::array<Player,3> players,const std::vector<int>& wall){
    Counts left{};left.fill(4);for(const auto& p:players)for(int t:p.hand)--left[t];for(int t:wall)--left[t];int seat=0;
    for(int t=0;t<21;++t){check(left[t]>=0,"known wall physical limit");for(int n=0;n<left[t];++n)players[(seat++)%3].river.push_back(t);}
    Observation context;context.current=0;context.phase=Phase::Turn;return Match::Sampled(context,players,wall);
}
int main(int argc,char** argv){try{
    Match real;real.Start(123,0,true);auto view=real.View(0);
    for(int i=0;i<100;++i){Match sample;check(SampleWorld(view,i,sample),"initial sample");std::string error;check(sample.Invariant(&error),error.c_str());check(sample.players[0].hand==real.players[0].hand,"own hand preserved");}
    SearchOptions options;options.minSimulations=64;options.maxSimulations=128;options.workers=1;options.batchWorlds=4;
    auto start=std::chrono::steady_clock::now();auto result=DecideSearch(view,987,options);std::cout<<DescribeSearch(result)<<std::flush;
    check(result.completed&&!result.fallback,"search completes");check(result.simulations>=64,"minimum budget");check(result.candidates.size()==view.legal.size(),"every legal action evaluated");
    auto log=real.log;auto wall=real.wall;std::reverse(real.wall.begin(),real.wall.end());std::swap(real.players[1].hand,real.players[2].hand);
    real.players[1].blocked=true;auto again=DecideSearch(real.View(0),987,options);check(DescribeSearch(again)==DescribeSearch(result),"hidden state and unknown passed-win isolation");check(real.log==log,"search leaves real state unchanged");
    options.workers=2;auto parallel=DecideSearch(view,987,options);check(DescribeSearch(parallel)==DescribeSearch(result),"worker count deterministic");
    std::atomic<bool> cancel=true;auto cancelled=DecideSearch(view,1,options,&cancel);check(cancelled.cancelled&&!cancelled.completed,"cancelled before search");
    cancel=false;SearchResult interrupted;options.minSimulations=4096;options.maxSimulations=65536;std::thread searching([&](){interrupted=DecideSearch(view,901,options,&cancel);});std::this_thread::sleep_for(std::chrono::milliseconds(10));cancel=true;searching.join();check(interrupted.cancelled,"in-flight cancellation");
    // Revealed locked tiles are public; the newly drawn tile is still private.
    real.players[1].ready=true;real.players[1].drawn=real.players[1].hand.back();auto privateTile=real.players[1].drawn;
    auto publicView=real.View(0);check(publicView.knownHands[1].size()+1==real.players[1].hand.size(),"ready draw masked");
    auto committed=publicView.knownHands[1];real.players[1].hand.back()=(privateTile+1)%21;real.players[1].drawn=real.players[1].hand.back();check(real.View(0).knownHands[1]==committed,"ready private draw independent");
    real.players[2].melds={{5,Kind::KongClosed,2}};real.history.push_back({EventKind::KongClosed,2,5});check(real.View(0).melds[2][0].tile==-1&&real.View(0).history.back().tile==-1,"concealed kong masked");
    // A previous discard by the threatened player does not make a tile safe here.
    Observation danger;danger.self=0;danger.ready[1]=true;danger.knownHands[1]={0,0,0,1,1,1,2,2,2,3,3,3,4};danger.rivers[1]={4};
    check(ImmediateLoss(danger,4)==32,"package even when winner discarded same tile");danger.ready[2]=true;danger.knownHands[2]=danger.knownHands[1];check(ImmediateLoss(danger,4)==64,"double win package sum");check(ImmediateLoss(danger,4,true)==32,"declaring ready changes package liability");
    Player wait;wait.hand=danger.knownHands[1];wait.ready=true;danger.own=wait;auto analysis=AnalyseHand(danger,wait);check(analysis.shanten==0&&std::find(analysis.waits.begin(),analysis.waits.end(),4)!=analysis.waits.end(),"exact ready shape");check(analysis.selfDrawNet[4]==32&&analysis.discardNet[1][4]==16,"exact visible payment");
    Observation quad;quad.own.hand={0,0,0,0,1,2,9,10,11,15,16,18,18};auto quadAnalysis=AnalyseHand(quad,quad.own);check(quadAnalysis.remaining[0]==0&&quadAnalysis.effective[0]==0,"no impossible fifth tile in effective outs");
    // Last-discard defence: all 84 tiles accounted for, package danger is structural.
    std::array<Player,3> latePlayers;latePlayers[0].hand={4,5,5,6,6,7,7,8,8,9,10,11,18,18};latePlayers[0].drawn=18;
    latePlayers[1]=wait;latePlayers[1].lockedWaits=Waits(wait);auto late=lateFixture(latePlayers,0);std::string lateError;check(late.Invariant(&lateError),lateError.c_str());
    options.minSimulations=4096;options.maxSimulations=65536;options.workers=2;auto defended=DecideSearch(late.View(0),701,options);check(defended.completed&&!defended.fallback,"late search complete");check(defended.simulations>=4096,"production minimum completed");check(defended.action.tile!=4,"avoids revealed package on last discard");
    check(defended.action.kind==Kind::Discard,"no automatic ready bonus on final discard");
    std::array<Player,3> robPlayers;robPlayers[0].hand={4,0,1,2,9,10,11,15,16,17,18};robPlayers[0].melds={{4,Kind::Pong,1}};robPlayers[0].drawn=18;
    robPlayers[1].hand={0,1,2,3,5,9,10,11,15,16,17,18,18};robPlayers[1].ready=true;robPlayers[1].lockedWaits=Waits(robPlayers[1]);auto badKong=lateFixture(robPlayers,1);check(badKong.Invariant(&lateError),lateError.c_str());
    auto robView=badKong.View(0);check(std::find(robView.legal.begin(),robView.legal.end(),Action{Kind::KongAdded,4})!=robView.legal.end(),"risky added kong is legal");auto avoided=DecideSearch(robView,702,options);check(avoided.completed&&!avoided.fallback&&avoided.action.kind!=Kind::KongAdded,"declines guaranteed robbed kong");
    std::array<Player,3> doublePlayers;doublePlayers[0].hand={4,0,0,1,1,2,2,8,8,9,10,11,12,13};doublePlayers[0].drawn=13;
    doublePlayers[1].hand={18,18,18,19,19,19,20,20,20,0,1,2,4};doublePlayers[2].hand={3,3,3,5,5,5,6,6,6,7,7,7,4};
    for(int a=1;a<3;++a){doublePlayers[a].ready=true;doublePlayers[a].lockedWaits=Waits(doublePlayers[a]);}
    auto doubleRisk=lateFixture(doublePlayers,0);check(doubleRisk.Invariant(&lateError),lateError.c_str());auto doubleView=doubleRisk.View(0);check(ImmediateLoss(doubleView,4)==64,"physical double-package exposure");auto doubleSearch=DecideSearch(doubleView,703,options);check(doubleSearch.completed&&!doubleSearch.fallback&&doubleSearch.action.tile!=4,"search avoids double package");
    check(doubleRisk.Submit(0,{Kind::Discard,4})&&doubleRisk.Submit(1,{Kind::Hu,4})&&doubleRisk.Submit(2,{Kind::Hu,4}),"double package terminal actions");check(doubleRisk.delta[0]==-64&&doubleRisk.Invariant(&lateError),"double package terminal ledger");
    // Fully revealed opponents cannot win on these last three tiles. With 6,6,5
    // left, discard 4 has two high-value outs: first/second forced discard 6 pays
    // 16. Wide discard 1 has three outs but each first response pays only 8.
    std::array<Player,3> choicePlayers;choicePlayers[0].hand={0,0,0,1,1,1,2,2,2,3,3,3,4,6};choicePlayers[0].drawn=6;
    choicePlayers[1].hand={9,9,9,10,11,12,13,14,15,16,17,18,18};choicePlayers[2].hand={9,10,11,12,12,12,13,14,15,16,16,16,20};
    for(int a=1;a<3;++a){choicePlayers[a].ready=true;choicePlayers[a].lockedWaits=Waits(choicePlayers[a]);}
    auto high=knownWallFixture(choicePlayers,{6,6,5});check(high.Invariant(&lateError),lateError.c_str());auto highView=high.View(0);check(!high.IsLegal(0,{Kind::Hu,6}),"tradeoff fixture cannot already win");auto narrow=choicePlayers[0],wide=narrow;narrow.hand.erase(std::find(narrow.hand.begin(),narrow.hand.end(),4));wide.hand.erase(std::find(wide.hand.begin(),wide.hand.end(),1));
    auto narrowInfo=AnalyseHand(highView,narrow),wideInfo=AnalyseHand(highView,wide);check(narrowInfo.effectiveTiles==2&&wideInfo.effectiveTiles==3,"narrow and wide live outs");auto highSearch=DecideSearch(highView,704,options);check(highSearch.completed&&!highSearch.fallback&&highSearch.action.tile==4,"prefers profitable narrow wait over more low-value outs");
    for(const auto& c:highSearch.candidates){if(c.action==Action{Kind::Discard,4})check(c.mean==16&&c.standardError==0,"narrow exact terminal return");if(c.action==Action{Kind::Discard,1})check(c.mean==8&&c.standardError==0,"wide exact terminal return");}
    auto dead=knownWallFixture(choicePlayers,{5,5,5});auto deadSearch=DecideSearch(dead.View(0),705,options);check(deadSearch.completed&&!deadSearch.fallback&&deadSearch.action.tile!=4,"prefers live wide wait over dead high-value wait");
    int games=argc>1?std::stoi(argv[1]):100;int fallbacks=0;
    for(int n=0;n<games;++n){Match game;game.Start(n+500, n%3,true);int steps=0;while(game.phase!=Phase::Finished){check(++steps<600,"fast game terminates");bool moved=false;for(int a=0;a<3;++a){auto v=game.View(a,false);if(v.legal.empty())continue;
            for(int k=0;k<2;++k){Match sample;check(SampleWorld(v,uint64_t(n)*10000+steps*2+k,sample),"midgame sample");std::string error;check(sample.Invariant(&error),error.c_str());check(sample.IsLegal(a,DecideFast(v)),"root legal in sampled world");}
            auto action=DecideFast(v);check(game.Submit(a,action),"fast legal action");std::string error;check(game.Invariant(&error),error.c_str());moved=true;break;}check(moved,"fast game advances");}
        if(n<10){Match opening;opening.Start(n+750,n%3,true);options.workers=1;options.minSimulations=32;options.maxSimulations=64;auto r=DecideSearch(opening.View(n%3),n+6,options);if(r.fallback){++fallbacks;std::cerr<<"fallback seed="<<n<<" "<<r.reason<<"\n";}}
    }
    check(fallbacks==0,"sampled rollouts complete across seeds");
    std::cout<<"PASS checks="<<checks<<" games="<<games<<" seconds="<<std::chrono::duration<double>(std::chrono::steady_clock::now()-start).count()<<"\n";return 0;
}catch(const std::exception& e){std::cerr<<"FAIL after "<<checks<<": "<<e.what()<<"\n";return 1;}}
