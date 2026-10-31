#include "MahjongAI.h"
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
using namespace mj;
int main(int argc,char** argv){try{
    if(argc!=2)throw std::runtime_error("usage: ReplaySearch receipt.txt");
    std::ifstream input(std::filesystem::u8path(argv[1]));if(!input)throw std::runtime_error("cannot open receipt");
    Match game;SearchOptions budget;std::string line;bool prefix=false,started=false;int actor=-1;
    while(std::getline(input,line)){if(!line.empty()&&line.back()=='\r')line.pop_back();
        if(line.starts_with("rules=")){auto values=line.substr(6);std::replace(values.begin(),values.end(),',',' ');std::istringstream s(values);s>>game.rules.version>>game.rules.base>>game.rules.cap>>game.rules.readyMultiplier>>game.rules.directKong>>game.rules.addedKong>>game.rules.concealedKong;}
        else if(line=="Replay prefix:")prefix=true;
        else if(line=="Search receipt:")prefix=false;
        else if(prefix&&line.starts_with("seed=")){std::istringstream s(line);std::string seed,dealer,opening;s>>seed>>dealer>>opening;game.Start(uint32_t(std::stoul(seed.substr(5))),std::stoi(dealer.substr(7)),true,opening.empty()?-1:std::stoi(opening.substr(8)));started=true;}
        else if(line.starts_with("budget=")){auto values=line.substr(7);std::replace(values.begin(),values.end(),',',' ');std::istringstream s(values);s>>budget.minSimulations>>budget.maxSimulations>>budget.batchWorlds>>budget.workers;}
        else if(prefix&&started){std::replace(line.begin(),line.end(),':',' ');std::istringstream s(line);int a,kind,tile;if(s>>a>>kind>>tile)if(!game.Submit(a,{Kind(kind),tile}))throw std::runtime_error("replay action rejected");}
        else if(line.starts_with("generation=")){auto at=line.find("actor=");if(at!=std::string::npos)actor=std::stoi(line.substr(at+6));}
        else if(line.starts_with(AiVersion))break;
    }
    if(!started||actor<0||!line.starts_with(AiVersion))throw std::runtime_error("missing replay prefix or algorithm version mismatch");
    if(line.find("cancelled=1")!=std::string::npos)throw std::runtime_error("cancelled receipt restores state, but scheduling-dependent cancellation is not a completed-search comparison");
    auto at=line.find(" seed=");if(at==std::string::npos)throw std::runtime_error("missing search seed");uint64_t seed=std::stoull(line.substr(at+6));std::string expected=line+"\n";
    while(std::getline(input,line)){if(!line.empty()&&line.back()=='\r')line.pop_back();expected+=line+"\n";}
    auto result=DecideSearch(game.View(actor),seed,budget);std::string actual=DescribeSearch(result);
    if(actual!=expected){std::cerr<<"MISMATCH\nExpected:\n"<<expected<<"Actual:\n"<<actual;return 1;}
    std::cout<<"PASS exact replay actor="<<actor<<" simulations="<<result.simulations<<" seed="<<seed<<"\n";return 0;
}catch(const std::exception& error){std::cerr<<error.what()<<"\n";return 1;}}
