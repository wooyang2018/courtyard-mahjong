#pragma once
#include "MahjongCore.h"
#include <atomic>

namespace mj {
inline constexpr const char* AiVersion="ev-mc-v3";
struct SearchOptions {
    int minSimulations=4096, maxSimulations=65536, batchWorlds=16, workers=4;
};
struct Estimate {
    Action action;
    int samples=0;
    double mean=0, standardError=0;
};
struct SearchResult {
    Action action;
    uint64_t seed=0;
    int simulations=0, worlds=0, rejectedWorlds=0;
    bool completed=false, cancelled=false, fallback=false;
    std::string reason;
    std::vector<Estimate> candidates;
};
Counts VisibleCounts(const Observation& view);
struct HandAnalysis {
    int shanten=8,effectiveTiles=0;
    Counts remaining{},effective{},selfDrawNet{};
    std::array<Counts,3> discardNet{};
    std::vector<int> waits;
};
// remaining is the exact public-information upper bound, not knowledge of the wall.
HandAnalysis AnalyseHand(const Observation& view,const Player& hand);
double ImmediateLoss(const Observation& view,int tile,bool declaringReady=false,bool rob=false);
Action DecideFast(const Observation& view);
// Diagnostic: the actual discard-ranking score used by DecideFast, before ready gates.
double FastDiscardScore(const Observation& view,int tile);
// These APIs receive no reference to the real Match or its seed.
bool SampleWorld(const Observation& view,uint64_t seed,Match& result,double* likelihood=nullptr);
SearchResult DecideSearch(const Observation& view,uint64_t seed,const SearchOptions& options={},const std::atomic<bool>* cancel=nullptr);
std::string DescribeSearch(const SearchResult& result);
}
