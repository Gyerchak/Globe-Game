#pragma once
#include <filesystem>
#include <string>
#include <vector>

namespace globe {
struct Port {
    std::string name;
    double lon, lat; // degrees, east and north positive
    std::string good;
    int owner = -1, population = 1, market = 0, fort = 0; // thousands, levels 0..3
};
struct Contract {
    int first, second, due;
    bool supplied, matched;
    bool ready() const { return supplied && matched; }
};
struct Link {
    int a, b, tech;
}; // undirected, minimum navigation level
struct Nation {
    std::string name, perk;
    int home, gold = 100, fleet = 3, tech = 0;
};
enum class Order { Settle, Attack, Market, Fort, Fleet, Pact, Break, Research };
struct Action {
    Order id;
    std::string label, cost, reason;
    bool enabled;
};
class Game {
  public:
    static constexpr int startYear = 1500, lastYear = 1550, goal = 160, maxActions = 2;
    std::vector<Port> ports;
    std::vector<Link> links;
    std::vector<Nation> nations;
    int human, year = startYear, actions = maxActions, winner = -1;
    bool over = false;
    std::vector<std::string> log; // newest first, 8 entries
    explicit Game(int faction = 0);
    int income(int faction) const;
    Contract contract(int faction) const;
    int score(int faction) const;
    int count(int faction) const;
    int defense(int port) const;
    int power(int faction) const;
    bool pact(int a, int b) const;
    bool reachable(int port) const;             // own or linked from human territory
    std::vector<Action> orders(int port) const; // -1 for global only; globals always last
    bool act(int port, Order id);
    void endTurn();
    bool save(const std::filesystem::path& path) const;
    bool load(const std::filesystem::path& path);

  private:
    friend class Match;
    // Zero retains the original solo turn and save rules.
    unsigned players = 0;
    std::vector<int> history;
    static constexpr int factionCount = 6;
    int agreements[factionCount][factionCount]{};
    bool offers[factionCount][factionCount]{};
    int route(int faction, int port) const;
    void routes(int faction, std::vector<int>& levels) const;
    int contractDue() const;
    int price(int faction, int port, Order id) const;
    void execute(int faction, int port, Order id, int cost);
    void ai(int faction);
    void finish();
    void note(std::string msg);
};
} // namespace globe
