#include "MahjongCore.h"
#include <algorithm>
#include <fstream>
#include <iostream>
#include <stdexcept>

int main(){try{
    mj::Player small;small.melds={{9,mj::Kind::Pong,1},{12,mj::Kind::Pong,1},{18,mj::Kind::Pong,1}};
    small.hand={1,1,1,2};if(mj::Waits(small)!=std::vector<int>{0,2,3})throw std::runtime_error("2223 pattern");
    small.hand={1,1,2,2};if(mj::Waits(small)!=std::vector<int>{1,2})throw std::runtime_error("2233 pattern");
    small.hand={1,2,3,4};if(mj::Waits(small)!=std::vector<int>{1,4})throw std::runtime_error("2345 pattern");
    std::ifstream input("Tests/bin/hand-training-cases.txt");
    if(!input)throw std::runtime_error("Run build-hand-training.py --check first");
    int id,section,count,checks=0,questions=0;
    while(input>>id>>section>>count){
        mj::Player player;int tile;
        for(int i=0;i<count;++i){input>>tile;player.hand.push_back(tile);}
        int opened;input>>opened;
        for(int i=0;i<opened;++i){input>>tile;player.melds.push_back({tile,mj::Kind::Pong,1});}
        int draw,outcomes;input>>draw>>outcomes;
        auto waits=mj::Waits(player);
        for(int i=0;i<outcomes;++i){
            int expected;input>>expected;
            bool actual;
            if(section==0)actual=mj::Evaluate(player,player.hand.back(),true,false,false).valid;
            else actual=std::find(waits.begin(),waits.end(),i)!=waits.end();
            if(actual!=bool(expected))throw std::runtime_error("Answer mismatch at question "+std::to_string(id));
            ++checks;
        }
        if(section==1 && (draw<0||draw>=21))throw std::runtime_error("Invalid draw");
        ++questions;
    }
    if(questions!=72)throw std::runtime_error("Expected exactly 72 exercises");
    std::cout<<"PASS "<<questions<<" exercises, "<<checks<<" C++ rule-engine comparisons\n";
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
