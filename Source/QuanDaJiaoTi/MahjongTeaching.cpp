#include "MahjongTeaching.h"
#include <algorithm>
#include <iomanip>
#include <sstream>
namespace mj {
std::string ExplainDecision(const Observation& v,Action chosen,const SearchResult* result){
    std::ostringstream s;s<<"教学视角：使用行动者自己的手牌与公共信息，讲解会透露其牌理。\n\n";
    s<<"采取："<<ActionName(chosen.kind);if(chosen.tile>=0)s<<" "<<TileName(chosen.tile);s<<"\n当时手牌：";for(int t:v.own.hand)s<<TileName(t)<<" ";
    s<<"\n已副露 "<<v.own.melds.size()<<" 组；牌墙余 "<<v.wallRemaining<<" 张。\n";
    if(v.legal.size()==1)s<<"唯一合法行动：本步没有其他可选动作，不需要搜索。\n";
    else if(result&&!result->fallback&&!result->cancelled)s<<"选择依据：比较终局净得分采样；实际有效模拟 "<<result->simulations<<" 次。不是确定的最优解。\n";
    else s<<"选择依据：实时快速牌理策略（或搜索超时回退），不是对终局收益的最优证明。\n";
    if(chosen.kind==Kind::Hu)s<<"胡牌立即结算；快速策略优先选择合法胡牌。\n";
    if(chosen.kind==Kind::Pong)s<<"碰后必须再弃一张，需比较副露后的牌形与放弃响应的机会。\n";
    if(chosen.kind==Kind::Ready)s<<"亮倒增加支付倍数，也锁住手牌；下表对该弃牌按亮倒条件计算公开威胁损失。\n";
    s<<"\n候选动作对比（已选动作置顶）\n动作 | 向听 | 进张上限 | 公开威胁 | 快速Q | MC净收益\n";
    auto actions=v.legal;std::stable_sort(actions.begin(),actions.end(),[&](Action a,Action b){return a==chosen&&b!=chosen;});
    for(auto a:actions){
        s<<(a==chosen?"已选 ":"   ")<<ActionName(a.kind);if(a.tile>=0)s<<TileName(a.tile);s<<" | ";
        if(a.kind==Kind::Discard||a.kind==Kind::Ready){
            Player p=v.own;auto it=std::find(p.hand.begin(),p.hand.end(),a.tile);if(it!=p.hand.end())p.hand.erase(it);p.drawn=-1;p.ready=p.ready||a.kind==Kind::Ready;
            auto next=v;next.afterKong=false;next.kongDiscard=false;next.pendingAdded=false;auto h=AnalyseHand(next,p);s<<h.shanten<<" | "<<h.effectiveTiles<<" | "<<ImmediateLoss(v,a.tile,a.kind==Kind::Ready)<<" | "<<std::fixed<<std::setprecision(2)<<FastDiscardScore(v,a.tile)<<" | ";
        }else s<<"不适用 | 不适用 | 不适用 | 不适用 | ";
        auto e=result?std::find_if(result->candidates.begin(),result->candidates.end(),[&](const Estimate& x){return x.action==a;}):std::vector<Estimate>::const_iterator{};
        if(result&&e!=result->candidates.end()&&e->samples>0)s<<std::fixed<<std::setprecision(2)<<e->mean<<" +/- "<<1.96*e->standardError<<" (n="<<e->samples<<")";
        else s<<"未获得有效采样";
        s<<"\n";
    }
    if(chosen.kind==Kind::Discard||chosen.kind==Kind::Ready){
        Player p=v.own;auto it=std::find(p.hand.begin(),p.hand.end(),chosen.tile);if(it!=p.hand.end())p.hand.erase(it);p.drawn=-1;p.ready=p.ready||chosen.kind==Kind::Ready;auto next=v;next.afterKong=false;next.kongDiscard=false;next.pendingAdded=false;auto h=AnalyseHand(next,p);
        s<<"\n本次弃牌后的有效进张（牌种*未见张数上限）：\n";for(int t=0;t<21;++t)if(h.effective[t])s<<TileName(t)<<"*"<<h.effective[t]<<"  ";
        if(!h.effectiveTiles)s<<"当前没有仍有未见张数的降向听进张。";
        if(!h.waits.empty()){s<<"\n结构听口与普通摸牌自摸基础净收入（固定当前亮倒状态，不含未来杠钱）：\n";for(int t:h.waits)s<<TileName(t)<<"：+"<<h.selfDrawNet[t]<<"分  ";}
    }
    s<<"\n\n如何读数\n向听 0=听牌，-1=已经成胡；数值越小越接近胡牌。普通型与七对共同参与计算。\n进张上限=各有效牌种的 max(0,4-该牌已知张数) 之和，只统计摸到后能降低向听的牌。这些牌可能在别人暗手中，并不等于牌墙实际剩余张数。\n公开亮倒威胁是按公开手牌和可推断过胡条件计算的立即支付风险，不是点炮概率；0 不代表安全，未亮倒对手的暗手仍未知。\nMC 数值=从当前决策到终局的净分增量均值，包含未来胡牌与杠钱、不含此前已结的杠钱；+/- 为 1.96*标准误的近似边际区间，并非严格配对差值区间，也不是胜率。\n未完成搜索时没有MC结论。快速策略使用向听、连张结构、听口价值及公开威胁；本面板的进张数是辅助解释指标，并非它唯一的排序公式。";
    s<<"\n快速弃牌分 Q = -80*向听 + 0.7*连张结构 + (听牌时的1.8*听口价值) -18*公开威胁支付。Q 是启发式分，不是收益单位，不能与 MC 分直接相加。表中 Q 从实际策略函数读取，亮倒与碰杠还有单独门槛。\n连张结构：对子+2.2、刻子额外+1.4；相邻数牌+1.4、隔一张+0.7（按实际枚举口径累计）。听口价值=各听口的 [未见张数*番型权重*sqrt(封顶倍率)] 之和，倍率至少2时权重1.6，否则1。";
    return s.str();
}
}
