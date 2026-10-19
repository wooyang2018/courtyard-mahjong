#include "MahjongAI.h"
#include <algorithm>
#include <atomic>
#include <chrono>
#include <fstream>
#include <iostream>
#include <mutex>
#include <set>
#include <sstream>
#include <thread>
using namespace mj;
// One search player against two frozen legacy players, same public observation API.
// Every seed runs three seat rotations. CSV is durable and supports exact resumption.
int main(int argc,char** argv){
    if(argc<5){std::cerr<<"usage: AIBenchmark firstSeed seedCount workers output.csv [min max]\n";return 2;}
    const int first=std::stoi(argv[1]),count=std::stoi(argv[2]),workers=std::stoi(argv[3]);const std::string path=argv[4];SearchOptions options;options.workers=1;
    if(argc>5)options.minSimulations=std::stoi(argv[5]);if(argc>6)options.maxSimulations=std::stoi(argv[6]);
    std::set<std::pair<int,int>> done;std::ifstream old(path);std::string line;std::getline(old,line);while(std::getline(old,line)){std::replace(line.begin(),line.end(),',',' ');std::istringstream s(line);int seed,seat;if(s>>seed>>seat)done.emplace(seed,seat);}
    bool exists=bool(std::ifstream(path));std::ofstream out(path,std::ios::app),audit(path+".searches",std::ios::app);if(!exists)out<<"seed,seat,net,hu,deal_in,package_loss,seconds,decisions,simulations,fallbacks,draw\n";
    std::mutex output;std::atomic<int> next=0,failed=0,finished=int(done.size());
    std::cout<<"version="<<AiVersion<<" min="<<options.minSimulations<<" max="<<options.maxSimulations<<" seeds="<<first<<".."<<first+count-1<<" target="<<count*3<<std::endl;
    auto run=[&](){for(;;){int task=next++;if(task>=count*3)return;int seed=first+task/3,seat=task%3;if(done.count({seed,seat}))continue;try{
        Match game;game.Start(seed,seed%3,true);auto start=std::chrono::steady_clock::now();int decisions=0,simulations=0,fallbacks=0,steps=0;
        while(game.phase!=Phase::Finished){if(++steps>600)throw std::runtime_error("step limit");bool moved=false;for(int a=0;a<3;++a){auto v=game.View(a);if(v.legal.empty())continue;Action action;
            if(a==seat){uint64_t searchSeed=uint64_t(seed)*0x9e3779b97f4a7c15ULL+uint64_t(seat)*1000003+uint64_t(decisions)*7919;auto r=DecideSearch(v,searchSeed,options);++decisions;simulations+=r.simulations;fallbacks+=r.fallback?1:0;action=r.action;
                {std::lock_guard<std::mutex> lock(output);audit<<"game="<<seed<<" seat="<<seat<<" decision="<<decisions<<"\n"<<DescribeSearch(r);audit.flush();}
            }else action=DecideLegacy(v);
            if(!game.Submit(a,action))throw std::runtime_error("illegal action");std::string error;if(!game.Invariant(&error))throw std::runtime_error(error);moved=true;break;
        }if(!moved)throw std::runtime_error("stuck");}
        int hu=std::find(game.winners.begin(),game.winners.end(),seat)!=game.winners.end(),deal=0,package=0;
        for(const auto& p:game.payments)if(p.from==seat){if(p.reason=="点炮"||p.reason=="抢补杠"||p.reason=="亮倒包胡")deal=1;if(p.reason=="亮倒包胡")package+=p.amount;}
        double seconds=std::chrono::duration<double>(std::chrono::steady_clock::now()-start).count();
        std::lock_guard<std::mutex> lock(output);out<<seed<<","<<seat<<","<<game.delta[seat]<<","<<hu<<","<<deal<<","<<package<<","<<seconds<<","<<decisions<<","<<simulations<<","<<fallbacks<<","<<game.winners.empty()<<"\n";out.flush();std::cout<<"completed="<<++finished<<" seed="<<seed<<" seat="<<seat<<" net="<<game.delta[seat]<<" seconds="<<seconds<<" fallbacks="<<fallbacks<<std::endl;
    }catch(const std::exception& e){++failed;std::lock_guard<std::mutex> lock(output);std::cerr<<"FAILED seed="<<seed<<" seat="<<seat<<" "<<e.what()<<std::endl;}}};
    std::vector<std::thread> pool;for(int w=0;w<std::max(1,workers);++w)pool.emplace_back(run);for(auto& t:pool)t.join();return failed?1:0;
}
