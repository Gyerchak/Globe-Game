#pragma once
#include "../game/game.hpp"
#include <cstdint>
#include <string_view>

namespace globe {
// A server-owned turn queue. The journal stores only accepted orders.
// A client rebuilding the same journal never gets to supply world state.
class Match {
    Game state;
    unsigned waiting{};
    std::vector<int> journal;
    void chooseNext();

  public:
    static constexpr int pass = -1;
    static constexpr unsigned seats = 63;
    explicit Match(unsigned players);
    unsigned living() const;
    unsigned mask() const { return state.players; }
    int active() const { return state.over ? -1 : state.human; }
    int revision() const { return int(journal.size()); }
    bool submit(int seat, int expected, int code);
    Game view(int seat) const;
    std::string encode() const;
    static Match decode(std::string_view text);
};
} // namespace globe
