#include "match.hpp"
#include <bit>
#include <sstream>
#include <stdexcept>
namespace globe {
Match::Match(unsigned players) {
    if (players > seats || std::popcount(players) < 2)
        throw std::invalid_argument("Invalid crew");
    state.players = players;
    waiting = players;
    chooseNext();
}
unsigned Match::living() const {
    unsigned mask = 0;
    for (const auto& p : state.ports)
        if (p.owner >= 0)
            mask |= 1u << p.owner;
    return mask & state.players;
}
void Match::chooseNext() {
    // Rotate the starting power each year. Unclaimed powers act at year end.
    int first = (state.year - Game::startYear) % std::popcount(mask());
    unsigned order = mask();
    while (first-- > 0)
        order &= order - 1;
    int start = std::countr_zero(order);
    for (int i = 0; i < 6; i++) {
        int id = (start + i) % 6;
        if (waiting & (1u << id)) {
            state.human = id;
            state.actions = Game::maxActions;
            return;
        }
    }
    throw std::logic_error("No living player");
}
bool Match::submit(int seat, int expected, int code) {
    if (state.over || seat != active() || expected != revision())
        return false;
    if (code == pass) {
        waiting &= ~(1u << seat);
        waiting &= living();
        if (!waiting) {
            state.endTurn();
            waiting = living();
        }
        if (!state.over)
            chooseNext();
    } else {
        if (code < 10 || code > int(state.ports.size()) * 10 + 7 || code % 10 > 7)
            return false;
        int port = code / 10 - 1;
        if (!state.act(port, Order(code % 10)))
            return false;
        if (!state.over &&
            !std::string_view(state.log.front()).substr(6).starts_with(state.nations[seat].name))
            state.log.front().insert(6, state.nations[seat].name + " / ");
    }
    journal.push_back(code);
    return true;
}
Game Match::view(int seat) const {
    if (seat < 0 || seat >= 6 || !(mask() & (1u << seat)))
        throw std::invalid_argument("Invalid player");
    Game copy = state;
    copy.human = seat;
    if (active() != seat)
        copy.actions = 0;
    return copy;
}
std::string Match::encode() const {
    auto text = std::to_string(mask()) + " " + std::to_string(revision());
    for (int code : journal)
        text += " " + std::to_string(code);
    return text;
}
Match Match::decode(std::string_view text) {
    std::istringstream input{std::string(text)};
    unsigned mask;
    int n;
    constexpr int maxOrders = 6 * (Game::lastYear - Game::startYear + 1) * (Game::maxActions + 1);
    if (!(input >> mask >> n) || n < 0 || n > maxOrders)
        throw std::runtime_error("Invalid match header");
    Match result(mask);
    for (int i = 0; i < n; ++i) {
        int code;
        if (!(input >> code) || !result.submit(result.active(), i, code))
            throw std::runtime_error("Invalid match order");
    }
    if (result.encode() != text)
        throw std::runtime_error("Invalid match record");
    return result;
}
} // namespace globe
