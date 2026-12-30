#include "match.hpp"
#include <bit>
#include <charconv>
#include <algorithm>
#include <stdexcept>
namespace globe {
Match::Match(unsigned players, int year) {
    if (players > seats || std::popcount(players) < 2)
        throw std::invalid_argument("Invalid crew");
    if (year) {
        if (year != 1444 && year != 1836 && year != 1936)
            throw std::invalid_argument("Invalid opening");
        campaign.emplace(false, 417, 126, 50, 50, 50, std::vector<std::uint8_t>{}, year);
    }
    state.players = players;
    waiting = players;
    chooseNext();
}
unsigned Match::living() const {
    if (campaign)
        return mask();
    unsigned mask = 0;
    for (const auto& p : state.ports)
        if (p.owner >= 0)
            mask |= 1u << p.owner;
    return mask & state.players;
}
void Match::chooseNext() {
    // Rotate initiative each campaign month or maritime year.
    int round = campaign ? int(campaign->planet.ticks / Planet::month) : state.year - Game::startYear;
    int first = round % std::popcount(mask());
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
int Match::actionsLeft(int seat) const {
    if (seat < 0 || seat >= 6 || !(waitingMask() & (1u << seat)))
        return 0;
    return campaign ? maxActions - used[seat] : seat == active() ? state.actions : Game::maxActions;
}
int Match::order(int action, int cell) {
    if (action < 0 || action > 143 || cell < 0 || cell >= Planet::size)
        return -2;
    return action * Planet::size + cell;
}
bool Match::govern(int seat, int code) {
    if (code == pass) {
        waiting &= ~(1u << seat);
        if (!waiting) {
            campaign->step(Planet::month);
            used.fill(0);
            waiting = mask();
            chooseNext();
            return true;
        }
    } else {
        if (code < 0 || !actionsLeft(seat) ||
            !campaign->issue(code / Planet::size, code % Planet::size).empty())
            return false;
        ++used[seat];
    }
    // A seat at its action limit must still cast its pass vote. A seat that
    // has already passed stays out of the rotation until the next month.
    do {
        state.human = (state.human + 1) % 6;
    } while (!(waiting & (1u << state.human)));
    return true;
}
bool Match::submit(int seat, int expected, int code) {
    if (state.over || seat != active() || expected != revision())
        return false;
    if (campaign) {
        if (!govern(seat, code))
            return false;
        state.over = revision() + 1 >= maxOrders || campaign->planet.ticks >= campaign->limit;
    } else if (code == pass) {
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
    if (campaign)
        throw std::logic_error("Use world() for a council");
    if (seat < 0 || seat >= 6 || !(mask() & (1u << seat)))
        throw std::invalid_argument("Invalid player");
    Game copy = state;
    copy.human = seat;
    if (active() != seat)
        copy.actions = 0;
    return copy;
}
std::string Match::encode() const {
    std::string text;
    if (campaign)
        text = "C1 " + std::to_string(opening()) + " ";
    text += std::to_string(mask()) + " " + std::to_string(revision());
    for (int code : journal)
        text += " " + std::to_string(code);
    return text;
}
namespace {
struct Record {
    int year = 0;
    unsigned players;
    std::vector<int> codes;
    explicit Record(std::string_view text) {
        if (text.size() > 512 * 1024 || text.empty() || text.back() == ' ')
            throw std::runtime_error("Invalid match length");
        auto number = [&]() {
            auto token = text.substr(0, text.find(' '));
            if (token.empty() || (token.size() > 1 && token.front() == '0') ||
                (token.front() == '-' && token != "-1"))
                throw std::runtime_error("Invalid match number");
            int value;
            auto [end, ec] = std::from_chars(token.data(), token.data() + token.size(), value);
            if (ec != std::errc{} || end != token.data() + token.size())
                throw std::runtime_error("Invalid match number");
            text.remove_prefix(token.size() + (text.size() > token.size()));
            return value;
        };
        if (text.starts_with("C1 ")) {
            text.remove_prefix(3);
            year = number();
            if (!year)
                throw std::runtime_error("Missing campaign date");
        }
        players = number();
        int n = number();
        constexpr int maritime = 6 * (Game::lastYear - Game::startYear + 1) * (Game::maxActions + 1);
        if (n < 0 || n > (year ? Match::maxOrders : maritime))
            throw std::runtime_error("Invalid match header");
        codes.reserve(n);
        for (int i = 0; i < n; ++i)
            codes.push_back(number());
        if (!text.empty())
            throw std::runtime_error("Invalid match record");
    }
    void apply(Match& target) const {
        for (int i = target.revision(); i < int(codes.size()); ++i)
            if (!target.submit(target.active(), i, codes[i]))
                throw std::runtime_error("Invalid match order");
    }
};
} // namespace
Match Match::decode(std::string_view text) {
    Record record(text);
    Match result(record.players, record.year);
    record.apply(result);
    return result;
}
bool Match::update(std::string_view text) {
    Record record(text);
    if (record.players != mask() || record.year != opening() || record.codes.size() < journal.size() ||
        !std::equal(journal.begin(), journal.end(), record.codes.begin()))
        throw std::runtime_error("Match journal diverged");
    if (record.codes.size() == journal.size())
        return false;
    // submit validates a single order atomically. The usual one-order broadcast
    // can go straight to the replica without cloning the planet.
    if (record.codes.size() == journal.size() + 1) {
        record.apply(*this);
        return true;
    }
    // Replay only new orders. An invalid suffix cannot partially advance
    // the visible campaign, even if it includes several monthly votes.
    auto next = *this;
    record.apply(next);
    *this = std::move(next);
    return true;
}
} // namespace globe
