#include "MahjongCore.h"
#include <algorithm>
#include <numeric>
#include <random>
#include <functional>
#include <limits>
#include <unordered_map>

namespace mj {
Counts Count(const std::vector<int>& hand) {
    Counts c{}; for (int t:hand) if(t>=0 && t<21) ++c[t]; return c;
}
std::string TileName(int t) {
    if(t<0 || t>=21) return "?";
    if(t>=18) return std::array<std::string,3>{"中","发","白"}[t-18];
    return std::to_string(t%9+1)+(t<9?"筒":"条");
}
std::string ActionName(Kind k) {
    switch(k) {
    case Kind::Discard:return "出牌"; case Kind::Ready:return "亮倒";
    case Kind::Pong:return "碰"; case Kind::KongOpen:return "直杠";
    case Kind::KongAdded:return "补杠"; case Kind::KongClosed:return "暗杠";
    case Kind::Hu:return "胡"; default:return "过";
    }
}
static bool Shape(Counts& c, int groups) {
    int t=0; while(t<21 && c[t]==0) ++t;
    if(t==21) return groups==0;
    if(groups<=0) return false;
    if(c[t]>=3) {c[t]-=3; bool ok=Shape(c,groups-1); c[t]+=3; if(ok)return true;}
    if(t<18 && t%9<=6 && c[t+1] && c[t+2]) {
        --c[t];--c[t+1];--c[t+2]; bool ok=Shape(c,groups-1); ++c[t];++c[t+1];++c[t+2]; if(ok)return true;
    }
    return false;
}
static bool Winning(const Player& p, int tile) {
    auto c=Count(p.hand); if(tile>=0) {if(c[tile]>=4)return false; ++c[tile];}
    int total=std::accumulate(c.begin(),c.end(),0);
    if(total!=14-int(p.melds.size())*3) return false;
    if(p.melds.empty()) {int pairs=0; for(int n:c)if(n%2==0)pairs+=n/2; if(pairs==7)return true;}
    for(int t=0;t<21;++t)if(c[t]>=2) {c[t]-=2; bool ok=Shape(c,4-int(p.melds.size()));c[t]+=2;if(ok)return true;}
    return false;
}
std::vector<int> Waits(const Player& p) {
    std::vector<int> result;
    Counts all=Count(p.hand);
    for(auto m:p.melds) all[m.tile]+= m.kind==Kind::Pong?3:4;
    for(int t=0;t<21;++t) if(all[t]<4 && Winning(p,t)) result.push_back(t);
    return result;
}
Win Evaluate(const Player& p, int tile, bool self, bool kong, bool rob, const Rules& rules) {
    Win best;
    if(tile<0 || tile>=21 || !Winning(p,self?-1:tile)) return best;
    auto c=Count(p.hand); if(!self)++c[tile];
    const Counts concealed=c;
    Counts full=c;for(auto m:p.melds)full[m.tile]+=m.kind==Kind::Pong?3:4;
    for(int n:full)if(n>4)return best;
    bool pure=true;int suit=-1;
    for(int t=0;t<21;++t)if(full[t]) {if(t>=18)pure=false;else if(suit<0)suit=t/9;else if(suit!=t/9)pure=false;}
    auto candidate=[&](bool seven,bool triplets,bool ka5) {
        Win w;w.valid=true;
        auto add=[&](const std::string& name,int n){w.patterns.push_back({name,n});w.raw*=n;};
        if(seven) {bool dragon=std::any_of(concealed.begin(),concealed.end(),[](int n){return n==4;});add(dragon?"龙七对":"七对",dragon?8:4);}
        else {
            if(triplets)add("碰碰胡",2);
            for(auto m:p.melds)if(m.kind==Kind::Pong && concealed[m.tile])add("明四归",2);
            for(int n:concealed)if(n==4)add("暗四归",4);
            if(p.melds.size()==4)add("手抓一",2);
        }
        if(pure)add("清一色",4);
        int d=0,pair=0; for(int t=18;t<21;++t){if(full[t]>=3)++d;else if(full[t]==2)++pair;}
        if(d==3)add("大三元",8);else if(d==2 && pair==1)add("小三元",4);
        if(ka5)add("卡五星",2);
        if(kong)add(self?"杠上开花":"杠上炮",2);
        if(rob)add("抢补杠",2);
        if(w.patterns.empty())w.patterns.push_back({"平胡",1});
        w.capped=std::min(w.raw,rules.cap);
        if(!best.valid || w.raw>best.raw)best=w;
    };
    if(p.melds.empty()) {int pairs=0;for(int n:c)if(n%2==0)pairs+=n/2;if(pairs==7)candidate(true,false,false);}
    std::function<void(Counts&,int,bool,bool)> walk;
    walk=[&](Counts& a,int groups,bool triplets,bool ka5) {
        int t=0;while(t<21 && a[t]==0)++t;
        if(t==21){if(groups==0)candidate(false,triplets,ka5);return;}
        if(groups<=0)return;
        if(a[t]>=3){a[t]-=3;walk(a,groups-1,triplets,ka5);a[t]+=3;}
        if(t<18 && t%9<=6 && a[t+1] && a[t+2]) {
            --a[t];--a[t+1];--a[t+2];
            walk(a,groups-1,false,ka5 || (tile<18 && tile%9==4 && t==tile-1));
            ++a[t];++a[t+1];++a[t+2];
        }
    };
    for(int t=0;t<21;++t)if(c[t]>=2){c[t]-=2;walk(c,4-int(p.melds.size()),true,false);c[t]+=2;}
    return best;
}
int Shanten(const std::vector<int>& hand,int open) {
    Counts c=Count(hand);uint64_t key=uint64_t(open)<<50;uint64_t mul=1;for(int n:c){key+=uint64_t(n)*mul;mul*=5;}
    static thread_local std::unordered_map<uint64_t,int> cache;
    auto found=cache.find(key);if(found!=cache.end())return found->second;
    int best=8;
    std::function<void(int,int,int,int)> dfs=[&](int start,int groups,int partial,int pair) {
        while(start<21 && !c[start])++start;
        if(start==21) {best=std::min(best,8-2*(groups+open)-std::min(partial,4-groups-open)-pair);return;}
        if(groups+open>4)return;
        int t=start;
        if(c[t]>=3){c[t]-=3;dfs(t,groups+1,partial,pair);c[t]+=3;}
        if(t<18 && t%9<=6 && c[t+1] && c[t+2]){--c[t];--c[t+1];--c[t+2];dfs(t,groups+1,partial,pair);++c[t];++c[t+1];++c[t+2];}
        if(c[t]>=2){c[t]-=2;if(!pair)dfs(t,groups,partial,1);dfs(t,groups,partial+1,pair);c[t]+=2;}
        if(t<18 && t%9<=7 && c[t+1]){--c[t];--c[t+1];dfs(t,groups,partial+1,pair);++c[t];++c[t+1];}
        if(t<18 && t%9<=6 && c[t+2]){--c[t];--c[t+2];dfs(t,groups,partial+1,pair);++c[t];++c[t+2];}
        --c[t];dfs(t,groups,partial,pair);++c[t];
    };
    dfs(0,0,0,0);
    if(!open) {int pairs=0;for(int n:c)pairs+=n/2;best=std::min(best,6-pairs);}
    if(cache.size()>=131072)cache.clear();cache.emplace(key,best);return best;
}
static void Remove(std::vector<int>& v,int t,int n=1) {for(int i=0;i<n;++i){auto it=std::find(v.begin(),v.end(),t);if(it!=v.end())v.erase(it);}}
void Match::Start(uint32_t s,int d,bool reset,int opening) {
    seed=s;dealer=d;nextDealer=d;current=d;source=-1;offered=-1;chain=0;afterKong=false;kongDiscard=false;pendingAdded=false;
    players={};delta={};payments.clear();log.clear();history.clear();winners.clear();winningHands={};wall.clear();
    if(reset)scores={};
    for(int t=0;t<21;++t)for(int i=0;i<4;++i)wall.push_back(t);
    // Explicit Fisher-Yates and rejection sampling: reproducible across C++ libraries.
    std::mt19937 rng(s);
    for(int i=83;i>0;--i){uint32_t bound=uint32_t(i+1), x,limit=UINT32_MAX-(UINT32_MAX%bound);do{x=rng();}while(x>=limit);std::swap(wall[i],wall[x%bound]);}
    if(opening>=0){
        opening%=84;std::rotate(wall.begin(),wall.end()-opening,wall.end());
        for(int batch=0;batch<3;++batch)for(int seat=0;seat<3;++seat)for(int n=0;n<4;++n){players[(d+seat)%3].hand.push_back(wall.back());wall.pop_back();}
        for(int seat=0;seat<3;++seat){players[(d+seat)%3].hand.push_back(wall.back());wall.pop_back();}
    }else for(int n=0;n<13;++n)for(int i=0;i<3;++i){players[i].hand.push_back(wall.back());wall.pop_back();}
    for(auto& p:players)std::sort(p.hand.begin(),p.hand.end());
    log.push_back("seed="+std::to_string(seed)+" dealer="+std::to_string(d));
    if(opening>=0)log.back()+=" opening="+std::to_string(opening);
    phase=Phase::Turn;Draw(d,false);
}
void Match::Draw(int actor,bool kong) {
    if(wall.empty()){Finish({},false,false);return;}
    current=actor;auto& p=players[actor];p.drawn=wall.back();wall.pop_back();p.hand.push_back(p.drawn);
    p.blocked=false;afterKong=kong;phase=Phase::Turn;
    ++revision;if(!simulation){message=std::to_string(actor)+"号摸牌";history.push_back({EventKind::Draw,actor,-1});}
}
std::vector<Action> Match::Legal(int actor,bool includeReady) const {
    std::vector<Action> out;if(actor<0 || actor>2 || phase==Phase::Finished)return out;
    const auto& p=players[actor];
    if(phase==Phase::Turn) {
        if(actor!=current)return out;
        if(p.drawn>=0 && Evaluate(p,p.drawn,true,afterKong,false,rules).valid)out.push_back({Kind::Hu,p.drawn});
        auto c=Count(p.hand);
        for(int t=0;t<21;++t)if(c[t]) {
            if(!p.ready || t==p.drawn)out.push_back({Kind::Discard,t});
            if(includeReady && !p.ready) {auto copy=p;Remove(copy.hand,t);if(!Waits(copy).empty())out.push_back({Kind::Ready,t});}
            if(wall.empty())continue;
            if(c[t]==4){auto copy=p;Remove(copy.hand,t,4);copy.melds.push_back({t,Kind::KongClosed,actor});if(!p.ready || Waits(copy)==p.lockedWaits)out.push_back({Kind::KongClosed,t});}
            for(size_t m=0;m<p.melds.size();++m)if(p.melds[m].tile==t && p.melds[m].kind==Kind::Pong) {
                auto copy=p;Remove(copy.hand,t);copy.melds[m].kind=Kind::KongAdded;
                if(!p.ready || Waits(copy)==p.lockedWaits)out.push_back({Kind::KongAdded,t});
            }
        }
    } else {
        if(actor==source || responseState[actor]!=0)return out;
        Win w=Evaluate(p,offered,false,kongDiscard && !pendingAdded,pendingAdded,rules);
        if(!p.blocked && w.valid && (w.capped>=2 || p.ready || players[source].ready))out.push_back({Kind::Hu,offered});
        out.push_back({Kind::Pass,-1});
        if(!pendingAdded && !wall.empty()) {
            auto c=Count(p.hand);
            if(!p.ready && c[offered]>=2)out.push_back({Kind::Pong,offered});
            if(c[offered]==3){auto copy=p;Remove(copy.hand,offered,3);copy.melds.push_back({offered,Kind::KongOpen,source});if(!p.ready || Waits(copy)==p.lockedWaits)out.push_back({Kind::KongOpen,offered});}
        }
    }
    return out;
}
bool Match::IsLegal(int actor,Action a) const {
    if(actor<0 || actor>2)return false;
    if(a.kind==Kind::Ready){if(phase!=Phase::Turn || current!=actor || players[actor].ready)return false;auto p=players[actor];if(std::find(p.hand.begin(),p.hand.end(),a.tile)==p.hand.end())return false;Remove(p.hand,a.tile);return !Waits(p).empty();}
    auto legal=Legal(actor,false);return std::find(legal.begin(),legal.end(),a)!=legal.end();
}
void Match::Ask() {
    responseState={};responseState[source]=1;phase=Phase::Responses;
    for(int a=0;a<3;++a)if(a!=source) {
        auto opts=Legal(a);
        if(opts.size()==1){responseState[a]=1;responses[a]={Kind::Pass,-1};}
    }
    Resolve();
}
bool Match::Submit(int actor,Action action) {
    if(!IsLegal(actor,action))return false;
    if(!simulation)log.push_back(std::to_string(actor)+":"+std::to_string(int(action.kind))+":"+std::to_string(action.tile));
    ++revision;if(!simulation)message=std::to_string(actor)+"号 "+ActionName(action.kind)+(action.tile>=0?" "+TileName(action.tile):"");
    if(phase==Phase::Responses) {
        if(action.kind!=Kind::Hu && IsLegal(actor,{Kind::Hu,offered}))players[actor].blocked=true;
        responseState[actor]=1;responses[actor]=action;Resolve();return true;
    }
    if(action.kind==Kind::Hu){Finish({actor},true,false);return true;}
    auto& p=players[actor];
    if(action.kind==Kind::KongClosed){PerformKong(actor,action.kind,action.tile);return true;}
    if(action.kind==Kind::KongAdded) {source=actor;offered=action.tile;pendingAdded=true;kongDiscard=false;if(!simulation)history.push_back({EventKind::KongAdded,actor,action.tile});Ask();return true;}
    Remove(p.hand,action.tile);std::sort(p.hand.begin(),p.hand.end());p.river.push_back(action.tile);p.drawn=-1;
    if(action.kind==Kind::Ready){p.ready=true;p.lockedWaits=Waits(p);}
    if(!simulation)history.push_back({action.kind==Kind::Ready?EventKind::Ready:EventKind::Discard,actor,action.tile});
    source=actor;offered=action.tile;kongDiscard=afterKong;pendingAdded=false;afterKong=false;Ask();return true;
}
void Match::Resolve() {
    for(int a=0;a<3;++a)if(!responseState[a])return;
    std::vector<int> hu;
    for(int n=1;n<=2;++n){int a=(source+n)%3;if(responses[a].kind==Kind::Hu)hu.push_back(a);}
    if(!hu.empty()){Finish(hu,false,pendingAdded);return;}
    if(pendingAdded){PerformKong(source,Kind::KongAdded,offered);return;}
    for(int n=1;n<=2;++n) {
        int a=(source+n)%3;auto r=responses[a];
        if(r.kind==Kind::KongOpen){players[source].river.pop_back();PerformKong(a,r.kind,offered);return;}
        if(r.kind==Kind::Pong) {
            players[source].river.pop_back();auto& p=players[a];Remove(p.hand,offered,2);p.melds.push_back({offered,Kind::Pong,source});p.drawn=-1;
            current=a;phase=Phase::Turn;chain=0;afterKong=false;kongDiscard=false;if(!simulation)history.push_back({EventKind::Pong,a,offered});return;
        }
    }
    chain=0;kongDiscard=false;Draw((source+1)%3,false);
}
void Match::Pay(int from,int to,int amount,const std::string& reason) {
    scores[from]-=amount;scores[to]+=amount;delta[from]-=amount;delta[to]+=amount;payments.push_back({from,to,amount,reason});
}
void Match::PerformKong(int a,Kind kind,int t) {
    auto& p=players[a];
    if(!simulation && kind!=Kind::KongAdded)history.push_back({kind==Kind::KongClosed?EventKind::KongClosed:EventKind::KongOpen,a,t});
    int factor=1<<chain;++chain;
    if(kind==Kind::KongAdded){Remove(p.hand,t);for(auto& m:p.melds)if(m.tile==t && m.kind==Kind::Pong){m.kind=kind;break;}}
    else {Remove(p.hand,t,kind==Kind::KongClosed?4:3);p.melds.push_back({t,kind,kind==Kind::KongClosed?a:source});}
    if(kind==Kind::KongOpen)Pay(source,a,rules.base*rules.directKong*factor,ActionName(kind)+" 连杠×"+std::to_string(factor));
    else for(int b=0;b<3;++b)if(b!=a)Pay(b,a,rules.base*(kind==Kind::KongClosed?rules.concealedKong:rules.addedKong)*factor,ActionName(kind)+" 连杠×"+std::to_string(factor));
    pendingAdded=false;kongDiscard=false;Draw(a,true);
}
void Match::Finish(const std::vector<int>& hu,bool self,bool rob) {
    winners=hu;nextDealer=hu.empty()?dealer:(hu.size()==2?source:hu[0]);
    if(rob){Remove(players[source].hand,offered);players[source].river.push_back(offered);if(players[source].drawn==offered)players[source].drawn=-1;}
    for(int a:hu) {
        winningHands[a]=Evaluate(players[a],self?players[a].drawn:offered,self,self?afterKong:(kongDiscard&&!rob),rob,rules);
        auto amount=[&](int b){return rules.base*winningHands[a].capped*((players[a].ready||players[b].ready)?rules.readyMultiplier:1);};
        if(self)for(int b=0;b<3;++b){if(b!=a)Pay(b,a,amount(b),"自摸");}
        else if(players[a].ready && !players[source].ready){int total=0;for(int b=0;b<3;++b)if(b!=a)total+=amount(b);Pay(source,a,total,"亮倒包胡");}
        else Pay(source,a,amount(source),rob?"抢补杠":"点炮");
    }
    phase=Phase::Finished;++revision;message=hu.empty()?"荒庄 · 杠分保留":"本局结束";
}
Observation Match::View(int a,bool includeReady) const {
    Observation v;v.self=a;v.current=current;v.source=source;v.tile=offered;v.wallRemaining=int(wall.size());v.phase=phase;v.own=players[a];v.legal=Legal(a,includeReady);
    v.rules=rules;v.scores=scores;v.dealer=dealer;v.chain=chain;v.afterKong=afterKong;v.kongDiscard=kongDiscard;v.pendingAdded=pendingAdded;
    if(!simulation){v.history=history;for(auto& e:v.history)if(e.kind==EventKind::KongClosed && e.actor!=a)e.tile=-1;}
    for(int b=0;b<3;++b){v.melds[b]=players[b].melds;v.rivers[b]=players[b].river;v.ready[b]=players[b].ready;v.handSizes[b]=int(players[b].hand.size());
        for(auto& m:v.melds[b])if(b!=a && !players[b].ready && m.kind==Kind::KongClosed)m.tile=-1;
        if(b==a)v.knownHands[b]=players[b].hand;
        else if(players[b].ready){v.knownHands[b]=players[b].hand;if(players[b].drawn>=0){auto it=std::find(v.knownHands[b].begin(),v.knownHands[b].end(),players[b].drawn);if(it!=v.knownHands[b].end())v.knownHands[b].erase(it);}std::sort(v.knownHands[b].begin(),v.knownHands[b].end());}
        if(b!=a && pendingAdded && b==source && std::find(v.knownHands[b].begin(),v.knownHands[b].end(),offered)==v.knownHands[b].end())v.knownHands[b].push_back(offered);
    }return v;
}
Match Match::Sampled(const Observation& v,const std::array<Player,3>& sampled,const std::vector<int>& sampledWall){
    Match m;m.simulation=true;m.rules=v.rules;m.players=sampled;m.scores=v.scores;m.wall=sampledWall;m.phase=v.phase;m.current=v.current;m.dealer=v.dealer;m.nextDealer=v.dealer;m.source=v.source;m.offered=v.tile;m.chain=v.chain;m.afterKong=v.afterKong;m.kongDiscard=v.kongDiscard;m.pendingAdded=v.pendingAdded;
    m.responseState={};if(m.source>=0)m.responseState[m.source]=1;return m;
}
Action DecideLegacy(const Observation& v) {
    for(auto a:v.legal)if(a.kind==Kind::Hu)return a;
    for(auto a:v.legal)if(a.kind==Kind::KongClosed || a.kind==Kind::KongAdded || a.kind==Kind::KongOpen)return a;
    if(v.phase==Phase::Responses) {
        for(auto a:v.legal)if(a.kind==Kind::Pong) {
            auto hand=v.own.hand;Remove(hand,a.tile,2);
            if(Shanten(hand,int(v.own.melds.size())+1)<Shanten(v.own.hand,int(v.own.melds.size())))return a;
        }
        return {Kind::Pass,-1};
    }
    Counts seen=Count(v.own.hand);
    for(int p=0;p<3;++p){for(int t:v.rivers[p])++seen[t];for(auto m:v.melds[p])if(m.tile>=0)seen[m.tile]+=m.kind==Kind::Pong?3:4;}
    double best=-1e12;Action result;
    for(auto a:v.legal)if(a.kind==Kind::Discard || a.kind==Kind::Ready) {
        auto hand=v.own.hand;Remove(hand,a.tile);
        int s=Shanten(hand,int(v.own.melds.size())), effective=0;
        for(int t=0;t<21;++t)if(seen[t]<4){hand.push_back(t);if(Shanten(hand,int(v.own.melds.size()))<s)effective+=4-seen[t];hand.pop_back();}
        int danger=0;
        for(int p=0;p<3;++p)if(p!=v.self && v.ready[p] && std::find(v.rivers[p].begin(),v.rivers[p].end(),a.tile)==v.rivers[p].end())danger+=12;
        double value=-s*100.0+effective*2.0-danger+(a.kind==Kind::Ready?1.0:0.0);
        if(value>best){best=value;result=a;}
    }
    return result;
}
Action Decide(const Observation& v){return DecideLegacy(v);}
bool Match::Invariant(std::string* error) const {
    auto fail=[&](const std::string& why){if(error)*error=why;return false;};Counts c{};
    for(int t:wall){if(t<0 || t>=21)return fail("invalid wall tile");++c[t];}
    for(int a=0;a<3;++a){const auto& p=players[a];for(int t:p.hand){if(t<0||t>=21)return fail("invalid hand tile");++c[t];}for(int t:p.river){if(t<0||t>=21)return fail("invalid river");++c[t];}for(auto m:p.melds){if(m.tile<0||m.tile>=21)return fail("invalid meld");c[m.tile]+=m.kind==Kind::Pong?3:4;}}
    for(int n:c)if(n!=4)return fail("tile conservation");
    if(std::accumulate(scores.begin(),scores.end(),0)!=0 || std::accumulate(delta.begin(),delta.end(),0)!=0)return fail("score conservation");
    std::array<int,3> ledger{};for(const auto& p:payments){if(p.from<0||p.from>2||p.to<0||p.to>2||p.from==p.to||p.amount<=0)return fail("invalid payment");ledger[p.from]-=p.amount;ledger[p.to]+=p.amount;}if(ledger!=delta)return fail("ledger mismatch");
    if(phase!=Phase::Finished)for(int a=0;a<3;++a){int expected=13-int(players[a].melds.size())*3;if(phase==Phase::Turn && current==a)++expected;if(phase==Phase::Responses && pendingAdded && source==a)++expected;if(int(players[a].hand.size())!=expected)return fail("hand size");}
    if(phase==Phase::Turn && Legal(current).empty())return fail("stuck turn");
    if(phase==Phase::Responses){bool available=false;for(int a=0;a<3;++a)available|=!Legal(a).empty();if(!available)return fail("stuck responses");}
    return true;
}
}
