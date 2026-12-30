#pragma once
#include "../game/game.hpp"
#include "../sandbox.hpp"
#include <array>
#include <cstdint>
#include <optional>
#include <string_view>

namespace globe {
// A server-owned turn queue. The journal stores only accepted orders.
// A client rebuilding the same journal never gets to supply world state.
class Match {
    Game state;
    unsigned waiting{};
    std::vector<int> journal;
    std::optional<Sandbox> campaign;
    std::array<int, 6> used{};
    void chooseNext();
    bool govern(int seat, int code);

  public:
    static constexpr int pass = -1;
    static constexpr unsigned seats = 63;
    static constexpr int maxOrders = 75000, maxActions = 2;
    explicit Match(unsigned players, int opening = 0);
    unsigned living() const;
    unsigned mask() const { return state.players; }
    int active() const { return state.over ? -1 : state.human; }
    int revision() const { return int(journal.size()); }
    bool cooperative() const { return campaign.has_value(); }
    int opening() const { return campaign ? campaign->opening : 0; }
    const Sandbox& world() const { return campaign.value(); }
    // A client owns its replica. Pan, selection, and overlay state stay local.
    Sandbox& localMap() { return campaign.value(); }
    unsigned waitingMask() const { return state.over ? 0 : waiting; }
    int actionsLeft(int seat) const;
    static int order(int action, int cell);
    bool submit(int seat, int expected, int code);
    Game view(int seat) const;
    std::string encode() const;
    static Match decode(std::string_view text);
    // Strict extension of this room. Identical records return false.
    // Malformed or divergent records throw without publishing their suffix.
    bool update(std::string_view text);
};
} // namespace globe
