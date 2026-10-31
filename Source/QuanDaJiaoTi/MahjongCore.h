#pragma once
#include <array>
#include <vector>
#include <string>
#include <cstdint>

// No engine or rendering dependencies. AI receives only Observation, never Match.
namespace mj {
using Counts = std::array<int,21>;
enum class Kind { Discard, Ready, Pong, KongOpen, KongAdded, KongClosed, Hu, Pass };
enum class Phase { Turn, Responses, Finished };
struct Action {
    Kind kind = Kind::Pass; int tile = -1;
    bool operator==(const Action& b) const { return kind == b.kind && tile == b.tile; }
};
struct Meld { int tile; Kind kind; int from; };
struct Player {
    std::vector<int> hand, river;
    std::vector<Meld> melds;
    bool ready = false, blocked = false;
    int drawn = -1;
    std::vector<int> lockedWaits;
};
struct Rules { int version=1, base=1, cap=8, readyMultiplier=2, directKong=2, addedKong=1, concealedKong=2; };
enum class EventKind { Draw, Discard, Ready, Pong, KongOpen, KongAdded, KongClosed };
struct PublicEvent { EventKind kind; int actor; int tile=-1; };
struct Pattern { std::string name; int multiplier; };
struct Win {
    bool valid=false;
    int raw=1, capped=1;
    std::vector<Pattern> patterns;
};
struct Payment {
    int from, to, amount;
    std::string reason;
};
struct Observation {
    int self=0, current=0, source=-1, tile=-1, wallRemaining=0;
    Phase phase=Phase::Turn;
    Player own;
    std::array<std::vector<Meld>,3> melds;
    std::array<std::vector<int>,3> rivers;
    std::array<bool,3> ready{};
    std::array<int,3> handSizes{};
    // Other ready hands exclude their uncommitted draw. Concealed kong kinds use tile=-1.
    std::array<std::vector<int>,3> knownHands;
    std::array<int,3> scores{};
    std::vector<PublicEvent> history;
    Rules rules;
    int dealer=0, chain=0;
    bool afterKong=false, kongDiscard=false, pendingAdded=false;
    std::vector<Action> legal;
};
Counts Count(const std::vector<int>& hand);
Win Evaluate(const Player& player, int winningTile, bool selfDraw, bool afterKong, bool robKong, const Rules& rules = {});
std::vector<int> Waits(const Player& player);
int Shanten(const std::vector<int>& hand, int meldCount);
Action Decide(const Observation& view);
Action DecideLegacy(const Observation& view);
std::string TileName(int tile);
std::string ActionName(Kind kind);

class Match {
public:
    Rules rules;
    std::array<Player,3> players;
    std::array<int,3> scores{};
    std::array<int,3> delta{};
    std::vector<int> wall;
    std::vector<Payment> payments;
    std::vector<std::string> log;
    std::vector<PublicEvent> history;
    bool simulation=false;
    std::vector<int> winners;
    std::array<Win,3> winningHands;
    Phase phase=Phase::Finished;
    int current=0, dealer=0, source=-1, offered=-1, nextDealer=0;
    int chain=0, revision=0;
    uint32_t seed=0;
    bool afterKong=false, kongDiscard=false, pendingAdded=false;
    std::string message;
    void Start(uint32_t newSeed, int newDealer, bool resetScores=false, int opening=-1);
    std::vector<Action> Legal(int actor,bool includeReady=true) const;
    bool IsLegal(int actor,Action action) const;
    bool Submit(int actor, Action action);
    Observation View(int actor,bool includeReady=true) const;
    static Match Sampled(const Observation& view,const std::array<Player,3>& sampled,const std::vector<int>& sampledWall);
    bool Invariant(std::string* error=nullptr) const;
private:
    std::array<int,3> responseState{};
    std::array<Action,3> responses;
    void Draw(int actor, bool kong);
    void Ask();
    void Resolve();
    void PerformKong(int actor, Kind kind, int tile);
    void Pay(int from, int to, int amount, const std::string& reason);
    void Finish(const std::vector<int>& hu, bool selfDraw, bool rob);
};
}
