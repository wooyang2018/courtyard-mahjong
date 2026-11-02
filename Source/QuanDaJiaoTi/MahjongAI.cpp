#include "MahjongAI.h"
#include <algorithm>
#include <cmath>
#include <numeric>
#include <random>
#include <sstream>
#include <thread>
#include <iomanip>
#include <condition_variable>
#include <mutex>
#include <functional>

namespace mj {
// Keep workers alive across batches: thread-local hand caches must survive between
// common-world comparisons. Recreating four threads per batch discards those caches.
class BatchExecutor {
    std::mutex mutex;
    std::condition_variable wake,finished;
    std::vector<std::thread> threads;
    std::function<void(int)> task;
    std::exception_ptr error;
    int generation=0,remaining=0;
    bool stop=false;
public:
    explicit BatchExecutor(int workers){for(int id=1;id<workers;++id)threads.emplace_back([this,id](){int seen=0;for(;;){std::unique_lock<std::mutex> lock(mutex);wake.wait(lock,[&](){return stop||generation!=seen;});if(stop)return;seen=generation;auto work=task;lock.unlock();try{work(id);}catch(...){lock.lock();error=std::current_exception();lock.unlock();}lock.lock();if(--remaining==0)finished.notify_one();}});}
    ~BatchExecutor(){{std::lock_guard<std::mutex> lock(mutex);stop=true;}wake.notify_all();for(auto& thread:threads)thread.join();}
    void Run(std::function<void(int)> work){if(threads.empty()){work(0);return;}{std::lock_guard<std::mutex> lock(mutex);task=work;error=nullptr;remaining=int(threads.size());++generation;}wake.notify_all();try{work(0);}catch(...){std::lock_guard<std::mutex> lock(mutex);error=std::current_exception();}std::unique_lock<std::mutex> lock(mutex);finished.wait(lock,[&](){return remaining==0;});if(error)std::rethrow_exception(error);}
};
static void Erase(std::vector<int>& h,int t,int n=1){while(n-->0){auto i=std::find(h.begin(),h.end(),t);if(i!=h.end())h.erase(i);}}
static bool Contains(const std::vector<Action>& actions,Action a){return std::find(actions.begin(),actions.end(),a)!=actions.end();}
static uint64_t Mix(uint64_t x){x+=0x9e3779b97f4a7c15ULL;x=(x^(x>>30))*0xbf58476d1ce4e5b9ULL;x=(x^(x>>27))*0x94d049bb133111ebULL;return x^(x>>31);}
struct Rng {uint64_t s;uint64_t next(){s=Mix(s);return s;}int index(int n){return int(next()%uint64_t(n));}double unit(){return double(next()>>11)*0x1.0p-53;}template<class T>void shuffle(std::vector<T>& a){for(int i=int(a.size())-1;i>0;--i)std::swap(a[i],a[index(i+1)]);}};
Counts VisibleCounts(const Observation& v){
    Counts c=Count(v.own.hand);
    for(int a=0;a<3;++a){for(int t:v.rivers[a])if(t>=0&&t<21)++c[t];for(auto m:v.melds[a])if(m.tile>=0&&m.tile<21)c[m.tile]+=m.kind==Kind::Pong?3:4;if(a!=v.self)for(int t:v.knownHands[a])if(t>=0&&t<21)++c[t];}
    return c;
}
static Player PublicReady(const Observation& v,int a){
    Player p;p.hand=v.knownHands[a];p.melds=v.melds[a];p.ready=true;
    if(p.hand.size()%3==2 && v.pendingAdded && v.source==a)Erase(p.hand,v.tile);
    return p;
}
HandAnalysis AnalyseHand(const Observation& v,const Player& p){
    HandAnalysis out;out.shanten=Shanten(p.hand,int(p.melds.size()));auto visible=VisibleCounts(v);auto hand=p.hand;
    for(int t=0;t<21;++t){out.remaining[t]=std::max(0,4-visible[t]);if(!out.remaining[t])continue;hand.push_back(t);if(Shanten(hand,int(p.melds.size()))<out.shanten){out.effective[t]=out.remaining[t];out.effectiveTiles+=out.effective[t];}hand.pop_back();}
    out.waits=Waits(p);
    for(int t:out.waits){Player drawn=p;drawn.hand.push_back(t);auto self=Evaluate(drawn,t,true,v.afterKong,false,v.rules);auto ron=Evaluate(p,t,false,v.kongDiscard,v.pendingAdded,v.rules);
        for(int a=0;a<3;++a)if(a!=v.self){out.selfDrawNet[t]+=v.rules.base*self.capped*((p.ready||v.ready[a])?v.rules.readyMultiplier:1);
            if(!p.blocked&&ron.valid&&(ron.capped>=2||p.ready||v.ready[a]))out.discardNet[a][t]=v.rules.base*ron.capped*((p.ready||v.ready[a])?v.rules.readyMultiplier:1)*((p.ready&&!v.ready[a])?2:1);
        }
    }return out;
}
// A resolved winning discard after the last draw implies a passed win. A currently
// offered discard is unresolved and is NOT evidence of a pass. Never read the other player's flag.
static bool InferredBlocked(const Observation& v,int a,const Player& p){
    for(int i=int(v.history.size())-1;i>=0;--i){const auto& e=v.history[i];
        if(e.actor==a && (e.kind==EventKind::Draw || e.kind==EventKind::Pong || e.kind==EventKind::KongAdded || e.kind==EventKind::KongClosed || e.kind==EventKind::KongOpen))break;
        if((e.kind!=EventKind::Discard && e.kind!=EventKind::Ready)||e.actor==a)continue;
        if(v.phase==Phase::Responses && i==int(v.history.size())-1 && e.actor==v.source && e.tile==v.tile)continue;
        auto w=Evaluate(p,e.tile,false,false,false,v.rules);
        if(w.valid && (p.ready||w.capped>=2||e.kind==EventKind::Ready))return true;
    }return false;
}
double ImmediateLoss(const Observation& v,int tile,bool declaring,bool rob){
    double loss=0;
    for(int a=0;a<3;++a)if(a!=v.self&&v.ready[a]){
        Player p=PublicReady(v,a);if(InferredBlocked(v,a,p))continue;
        auto w=Evaluate(p,tile,false,v.afterKong&&!rob,rob,v.rules);if(!w.valid)continue;
        int unit=v.rules.base*w.capped*v.rules.readyMultiplier;
        loss+=unit*((v.own.ready||declaring)?1:2);
    }return loss;
}
static double Connectivity(const std::vector<int>& h){
    auto c=Count(h);double value=0;
    for(int t=0;t<21;++t)if(c[t]){
        if(c[t]>=2)value+=2.2;if(c[t]>=3)value+=1.4;
        if(t<18){if(t%9<8&&c[t+1])value+=1.4;if(t%9<7&&c[t+2])value+=0.7;}
    }return value;
}
static double WaitingValue(const Observation& v,const Player& p,int* liveOut=nullptr){
    auto seen=VisibleCounts(v);double value=0;int live=0;
    for(int t:Waits(p)){int n=std::max(0,4-seen[t]);auto w=Evaluate(p,t,false,false,false,v.rules);if(!w.valid)continue;live+=n;value+=n*(w.capped>=2?1.6:1.0)*std::sqrt(double(w.capped));}
    if(liveOut)*liveOut=live;return value;
}
static double DiscardValue(const Observation& v,const Player& before,int tile,bool declaring=false){
    Player p=before;Erase(p.hand,tile);int s=Shanten(p.hand,int(p.melds.size()));
    double value=-80.0*s+Connectivity(p.hand)*0.7;
    if(s==0)value+=WaitingValue(v,p)*1.8;
    // No genbutsu assumption: a tile in someone's own river can still complete their hand.
    value-=ImmediateLoss(v,tile,declaring)*18.0;
    return value;
}
double FastDiscardScore(const Observation& v,int tile){return DiscardValue(v,v.own,tile);}
Action DecideFast(const Observation& v){
    if(v.legal.empty())return {};
    for(auto a:v.legal)if(a.kind==Kind::Hu)return a;
    Action best={Kind::Pass,-1};double value=-1e20;
    for(auto a:v.legal)if(a.kind==Kind::Discard){double q=DiscardValue(v,v.own,a.tile);if(q>value){best=a;value=q;}}
    bool threat=false;for(int a=0;a<3;++a)if(a!=v.self&&v.ready[a])threat=true;
    for(auto a:v.legal){
        if(a.kind==Kind::Pong){Player p=v.own;Erase(p.hand,a.tile,2);p.melds.push_back({a.tile,Kind::Pong,v.source});double q=-1e20;for(int t:p.hand)q=std::max(q,DiscardValue(v,p,t));double pass=-80.0*Shanten(v.own.hand,int(v.own.melds.size()))+Connectivity(v.own.hand)*0.7;
            if(q>pass+0.5 && (!threat||q>pass+40))return a;
        }
        if(a.kind==Kind::KongOpen||a.kind==Kind::KongAdded||a.kind==Kind::KongClosed){
            Player p=v.own;int gain=v.rules.base*(a.kind==Kind::KongOpen?v.rules.directKong:a.kind==Kind::KongAdded?2*v.rules.addedKong:2*v.rules.concealedKong)*(1<<v.chain);
            if(a.kind==Kind::KongAdded){if(ImmediateLoss(v,a.tile,false,true)>gain)continue;Erase(p.hand,a.tile);for(auto& m:p.melds)if(m.tile==a.tile&&m.kind==Kind::Pong)m.kind=Kind::KongAdded;}
            else{Erase(p.hand,a.tile,a.kind==Kind::KongClosed?4:3);p.melds.push_back({a.tile,a.kind,v.self});}
            int s=Shanten(p.hand,int(p.melds.size()));double q=-80.0*s+Connectivity(p.hand)*.7+gain*3;
            if(s==0)q+=WaitingValue(v,p)*1.8;
            if(v.phase==Phase::Responses){double pass=-80.0*Shanten(v.own.hand,int(v.own.melds.size()))+Connectivity(v.own.hand)*.7;if(q>pass+1 && !threat)return a;}
            else if(q>value+1 && (!threat||gain>=8)){best=a;value=q;}
        }
    }
    if(best.kind==Kind::Discard&&!v.own.ready){Player p=v.own;Erase(p.hand,best.tile);if(Shanten(p.hand,int(p.melds.size()))==0){int live=0;double wait=WaitingValue(v,p,&live);if(live>=(threat?8:2) && wait>=(threat?10:2) && ImmediateLoss(v,best.tile,true)==0)best.kind=Kind::Ready;}}
    return best;
}
static double WorldLikelihood(const Observation& v,const std::array<Player,3>& p){
    double weight=1;
    for(int a=0;a<3;++a)if(a!=v.self&&!v.ready[a]){
        const auto c=Count(p[a].hand);
        int ownDiscards=0, recentCompatible=0;
        for(const auto& e:v.history)if(e.actor==a && (e.kind==EventKind::Discard||e.kind==EventKind::Ready)){++ownDiscards;if(e.tile>=0){if(c[e.tile])++recentCompatible;if(e.tile<18){if(e.tile%9>0&&c[e.tile-1])++recentCompatible;if(e.tile%9<8&&c[e.tile+1])++recentCompatible;}}}
        int s=Shanten(p[a].hand,int(p[a].melds.size()));double expected=std::max(0.0,3.0-ownDiscards*.32-p[a].melds.size()*.35);
        // A robust, deliberately soft behaviour model, not an exact posterior. Uniform
        // support remains for unusual human play; no observed discard is declared impossible.
        weight*=.12+.88*std::exp(-.65*std::max(0.0,s-expected)-.025*recentCompatible);
    }return weight;
}
bool SampleWorld(const Observation& v,uint64_t seed,Match& result,double* likelihood){
    Rng rng{seed};auto seen=VisibleCounts(v);Counts remaining{};for(int t=0;t<21;++t){if(seen[t]<0||seen[t]>4)return false;remaining[t]=4-seen[t];}
    auto players=std::array<Player,3>{};players[v.self]=v.own;
    for(int a=0;a<3;++a)if(a!=v.self){players[a].hand=v.knownHands[a];players[a].melds=v.melds[a];players[a].river=v.rivers[a];players[a].ready=v.ready[a];
        for(auto& m:players[a].melds)if(m.tile<0){std::vector<int> possible;for(int t=0;t<21;++t)if(remaining[t]==4)possible.push_back(t);if(possible.empty())return false;m.tile=possible[rng.index(int(possible.size()))];remaining[m.tile]-=4;}
    }
    std::vector<int> pool;for(int t=0;t<21;++t)for(int n=0;n<remaining[t];++n)pool.push_back(t);rng.shuffle(pool);
    for(int a=0;a<3;++a)if(a!=v.self){int need=v.handSizes[a]-int(players[a].hand.size());if(need<0||need>int(pool.size()))return false;
        auto committed=players[a].hand;
        if(v.ready[a] && committed.size()%3==2 && v.pendingAdded && a==v.source){Erase(committed,v.tile);players[a].drawn=v.tile;}
        for(int n=0;n<need;++n){players[a].hand.push_back(pool.back());if(v.ready[a]&&n==need-1)players[a].drawn=pool.back();pool.pop_back();}
        if(v.ready[a]){Player locked;locked.hand=committed;locked.melds=players[a].melds;players[a].lockedWaits=Waits(locked);if(players[a].lockedWaits.empty())return false;}
        players[a].blocked=InferredBlocked(v,a,players[a]);
    }
    if(int(pool.size())!=v.wallRemaining)return false;
    if(likelihood)*likelihood=WorldLikelihood(v,players);
    result=Match::Sampled(v,players,pool);return true;
}
static bool TerminalRollout(Match game,int actor,Action action,const std::atomic<bool>* cancel,double& net){
    if(!game.Submit(actor,action))return false;
    for(int step=0;game.phase!=Phase::Finished && step<600;++step){
        if(cancel&&cancel->load(std::memory_order_relaxed))return false;
        bool moved=false;for(int a=0;a<3;++a){auto view=game.View(a,false);if(view.legal.empty())continue;Action next=DecideFast(view);if(!game.Submit(a,next))return false;moved=true;break;}if(!moved)return false;
    }
    if(game.phase!=Phase::Finished)return false;net=game.delta[actor];return true;
}
SearchResult DecideSearch(const Observation& v,uint64_t seed,const SearchOptions& options,const std::atomic<bool>* cancel){
    SearchResult out;out.seed=seed;out.action=DecideFast(v);
    if(!Contains(v.legal,out.action)&&!v.legal.empty())out.action=v.legal.front();
    if(v.legal.empty()){out.fallback=true;out.reason="no legal action";return out;}
    if(cancel&&cancel->load()){out.cancelled=true;out.reason="cancelled";return out;}
    const int count=int(v.legal.size()), minimum=std::max(count,options.minSimulations), maximum=std::max(minimum,options.maxSimulations);
    std::vector<std::vector<double>> values(count);std::vector<int> active(count);std::iota(active.begin(),active.end(),0);
    int worldIndex=0;bool failed=false;
    const int workers=std::max(1,std::min(options.workers,std::max(1,options.batchWorlds)));
    BatchExecutor executor(workers);
    while(out.simulations+int(active.size())<=maximum){
        if(cancel&&cancel->load()){out.cancelled=true;out.reason="cancelled";return out;}
        int worlds=std::max(1,std::min(options.batchWorlds,(maximum-out.simulations)/int(active.size())));
        std::vector<std::vector<double>> batch(worlds,std::vector<double>(count,0));std::vector<int> rejected(worlds,0);std::vector<unsigned char> valid(worlds,0);
        auto run=[&](int worker,int workers){for(int j=worker;j<worlds;j+=workers){if(cancel&&cancel->load())return;Match sample;bool ok=false;
            for(int attempt=0;attempt<4096;++attempt){if(cancel&&cancel->load())return;uint64_t s=Mix(seed^Mix(uint64_t(worldIndex+j)*4099+uint64_t(attempt)));double weight=0;
                if(!SampleWorld(v,s,sample,&weight)){++rejected[j];continue;}Rng accept{Mix(s)};if(accept.unit()>weight){++rejected[j];continue;}ok=true;break;}
            if(!ok)continue;
            bool complete=true;for(int i:active){if(!TerminalRollout(sample,v.self,v.legal[i],cancel,batch[j][i])){complete=false;break;}}valid[j]=complete?1:0;
        }};
        executor.Run([&](int worker){run(worker,workers);});
        worldIndex+=worlds;
        for(int j=0;j<worlds;++j){out.rejectedWorlds+=rejected[j];if(!valid[j]){if(cancel&&cancel->load()){out.cancelled=true;out.reason="cancelled";return out;}failed=true;continue;}++out.worlds;for(int i:active){values[i].push_back(batch[j][i]);++out.simulations;}}
        if(failed){out.fallback=true;out.reason="inconsistent observation or simulation failure";return out;}
        if(out.simulations<minimum)continue;
        auto mean=[&](int i){return std::accumulate(values[i].begin(),values[i].end(),0.0)/values[i].size();};
        int best=active[0];for(int i:active)if(mean(i)>mean(best))best=i;
        // Surviving candidates have identical world indices even after elimination.
        // Drop only clearly inferior actions; spend subsequent batches on close choices.
        bool separated=true;
        std::vector<int> survivors;
        for(int i:active){if(i==best){survivors.push_back(i);continue;}double sum=0,sq=0;size_t n=values[best].size();for(size_t k=0;k<n;++k){double d=values[best][k]-values[i][k];sum+=d;sq+=d*d;}double avg=sum/n;double se=n>1?std::sqrt(std::max(0.0,(sq-sum*sum/n)/(n-1))/n):1e9;if(avg<=3.3*se+.01){separated=false;survivors.push_back(i);}}
        if(separated){out.reason="paired estimates separated";break;}
        active=std::move(survivors);
    }
    double best=-1e100;out.candidates.reserve(count);
    for(int i=0;i<count;++i){auto& x=values[i];if(x.empty())continue;double sum=std::accumulate(x.begin(),x.end(),0.0),sq=0;for(double q:x)sq+=q*q;double avg=sum/x.size();double se=x.size()>1?std::sqrt(std::max(0.0,(sq-sum*sum/x.size())/(x.size()-1))/x.size()):0;out.candidates.push_back({v.legal[i],int(x.size()),avg,se});if(std::find(active.begin(),active.end(),i)!=active.end()&&avg>best){best=avg;out.action=v.legal[i];}}
    out.completed=!out.candidates.empty()&&out.simulations>=minimum;
    if(!out.completed){out.fallback=true;out.reason="budget cannot fit minimum common-world comparisons";out.action=DecideFast(v);if(!Contains(v.legal,out.action))out.action=v.legal.front();}
    else if(out.reason.empty())out.reason="simulation budget exhausted";return out;
}
std::string DescribeSearch(const SearchResult& r){
    std::ostringstream s;s<<AiVersion<<" seed="<<r.seed<<" simulations="<<r.simulations<<" worlds="<<r.worlds<<" rejected="<<r.rejectedWorlds<<" completed="<<r.completed<<" cancelled="<<r.cancelled<<" fallback="<<r.fallback<<" reason="<<r.reason<<"\n"<<std::setprecision(10);
    for(auto c:r.candidates)s<<int(c.action.kind)<<":"<<c.action.tile<<" n="<<c.samples<<" mean="<<c.mean<<" se="<<c.standardError<<"\n";
    return s.str();
}
}
