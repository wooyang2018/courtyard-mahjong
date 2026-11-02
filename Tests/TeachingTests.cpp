#include "MahjongTeaching.h"
#include <algorithm>
#include <iostream>
#include <stdexcept>
void check(bool x,const char* why){if(!x)throw std::runtime_error(why);}
int main(){try{
    mj::Match m;m.Start(42,0,true,14);auto v=m.View(0);
    auto a=*std::find_if(v.legal.begin(),v.legal.end(),[](auto x){return x.kind==mj::Kind::Discard;});
    auto plain=mj::ExplainDecision(v,a);
    check(plain.find("\xe2\x88\x92")==std::string::npos,"unsupported mathematical minus in lesson");
    check(plain.find("各有效牌种的 max(0,4-该牌已知张数) 之和")!=std::string::npos,"missing readable effective-tile formula");check(plain.find("未获得有效采样")!=std::string::npos,"missing honest no-sample label");
    check(plain.find("不代表安全")!=std::string::npos,"zero risk needs caveat");
    check(plain.find("当时手牌")!=std::string::npos,"missing acting player's snapshot");
    mj::SearchResult s;s.action=a;s.completed=true;s.simulations=10;s.candidates.push_back({a,10,2,.5});
    auto sampled=mj::ExplainDecision(v,a,&s);check(sampled.find("2.00 +/- 0.98 (n=10)")!=std::string::npos,"wrong mean or approximate CI");
    std::reverse(m.wall.begin(),m.wall.end());std::swap(m.players[1].hand,m.players[2].hand);
    check(mj::ExplainDecision(m.View(0),a)==plain,"explanation read hidden state");
    auto only=v;only.legal={a};check(mj::ExplainDecision(only,a).find("唯一合法行动")!=std::string::npos,"forced decision mislabeled");
    auto waiting=v;waiting.own.hand={0,1,2,3,4,5,6,7,8,9,10,11,18,18};waiting.legal={{mj::Kind::Discard,18}};
    auto ordinary=mj::ExplainDecision(waiting,waiting.legal.front());waiting.afterKong=true;
    check(mj::ExplainDecision(waiting,waiting.legal.front())==ordinary,"future ordinary self draw incorrectly retained kong bloom");
    std::cout<<"PASS teaching reports: metrics, honest uncertainty, forced action, hidden-state isolation\n";
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
