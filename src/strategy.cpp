#include "strategy.hpp"
#include <algorithm>
#include <functional>
#include <cstdlib>
#include <queue>
#include <tuple>

namespace globe {
namespace {
using Army = Strategy::Army;
using Cell = Planet::Cell;
constexpr int w = Planet::w;

// Same odd-row hexes as the province and road generators.
template <class F> void neighbors(int i, F visit) {
    int x = i % w, y = i / w;
    visit(Planet::index(x - 1, y));
    visit(Planet::index(x + 1, y));
    for (int j : {y - 1, y + 1}) {
        if (j < 0 || j >= Planet::h)
            continue;
        visit(Planet::index(x + (y & 1) - 1, j));
        visit(Planet::index(x + (y & 1), j));
    }
}
bool contact(int a, int b) {
    if (a < 0 || b < 0)
        return false;
    bool near = a == b;
    neighbors(a, [&](int i) { near |= i == b; });
    return near;
}
int effort(const Cell& c, int tech) {
    if (!c.land())
        return tech > 0 ? 2 : 4;
    if (c.road)
        return 1;
    return 2 + (c.river > 0) + (c.forest >= 60) + 2 * (c.biome == Planet::Biome::Alpine);
}
std::vector<int> route(const Planet& p, int start, int end, int tech) {
    // The greater of the row and wrapped column gaps is a lower bound even
    // on a continuous road. Cell id resolves ties identically on every host.
    auto estimate = [&](int i) {
        int dx = std::abs(i % w - end % w);
        return std::max(std::min(dx, w - dx), std::abs(i / w - end / w));
    };
    using Step = std::tuple<int, int, int>;
    std::priority_queue<Step, std::vector<Step>, std::greater<Step>> queue;
    std::vector<int> cost(Planet::size, 10 * Planet::size), prev(Planet::size, -1);
    cost[start] = 0;
    queue.emplace(estimate(start), start, 0);
    while (!queue.empty()) {
        auto [priority, i, traveled] = queue.top();
        queue.pop();
        if (traveled != cost[i])
            continue;
        if (i == end)
            break;
        neighbors(i, [&](int j) {
            int next = traveled + effort(p.cells[j], tech);
            if (next < cost[j]) {
                cost[j] = next;
                prev[j] = i;
                queue.emplace(next + estimate(j), j, next);
            }
        });
    }
    std::vector<int> path;
    for (int i = end; i != start; i = prev[i])
        path.push_back(i);
    std::reverse(path.begin(), path.end());
    return path;
}
void march(const Planet& p, Army& force, int tech, int opponent) {
    int left = tech >= 2 ? 24 : 16;
    std::size_t done = 0;
    while (done < force.path.size() && !contact(force.cell, opponent)) {
        int next = force.path[done];
        auto& c = p.cells[next];
        int step = effort(c, tech) + (c.weather == Planet::Weather::Storm);
        if (left < step)
            break;
        left -= step;
        force.cell = next;
        ++done;
    }
    force.path.erase(force.path.begin(), force.path.begin() + done);
}
void supply(Planet& p, Army& force, int country, int tech) {
    if (!force.strength)
        return;
    auto& gold = p.countries[country].gold;
    auto& c = p.cells[force.cell];
    int due = 1 + force.strength / 50 + !c.land();
    int loss = (gold < due ? 4 : 0) + (c.weather == Planet::Weather::Storm ? 2 : 0);
    gold = std::max(0, gold - due);
    if (tech >= 3)
        loss /= 2;
    force.strength = std::max(0, force.strength - loss);
    if (!force.strength)
        force = {};
}
void pay(Planet::Country& from, Planet::Country& to, int amount) {
    int paid = std::min({from.gold, 1000000 - to.gold, amount});
    from.gold -= paid;
    to.gold += paid;
}
} // namespace

std::string_view Strategy::name(Command command) {
    constexpr std::string_view names[]{"Recruit", "Train", "March", "Research",
                                       "Pact",    "War",   "Peace", "Annex"};
    return command >= Command::Recruit && command <= Command::Annex ? names[int(command)] : "Unknown";
}
std::string_view Strategy::invention() const {
    constexpr std::string_view names[]{"Cartography", "Logistics", "Medicine", "Complete"};
    return names[inventions];
}
int Strategy::cost(Command command) const {
    switch (command) {
    case Command::Recruit:
        return 12;
    case Command::Train:
        return 8 + army.training * 4;
    case Command::March:
        return 2;
    case Command::Research:
        return 12 + inventions * 4;
    case Command::Pact:
        return pact < 0 ? 6 : 0;
    default:
        return 0;
    }
}
std::string Strategy::reason(const Planet& p, Command command, int i) const {
    if (p.countries.empty() || i < 0 || i >= Planet::size || command < Command::Recruit ||
        command > Command::Annex)
        return "Invalid order";
    const auto& c = p.cells[i];
    if (p.countries.front().gold < cost(command))
        return "Not enough gold";
    switch (command) {
    case Command::Recruit:
        if (c.owner != 0 || !c.settled || c.population < 48)
            return "Choose your town with at least 48 people";
        if (army.cell >= 0 && (army.cell != i || !army.path.empty()))
            return "Reinforce at your army's town";
        if (army.strength >= 120)
            return "Army is at full strength";
        break;
    case Command::Train:
        if (!army.strength || !army.path.empty())
            return "Train a stationary army";
        if (army.training >= 3)
            return "Training complete";
        break;
    case Command::March:
        if (!army.strength)
            return "Recruit an army first";
        if (!c.land() || i == army.cell || (!army.path.empty() && army.path.back() == i))
            return "Choose another land destination";
        if (c.owner > 0 && c.owner != enemy && c.owner != pact)
            return "Obtain a pact or declare war first";
        break;
    case Command::Research:
        if (studying || inventions == 3)
            return studying ? "Research in progress" : "All inventions discovered";
        break;
    case Command::Pact:
        if (pact >= 0)
            break;
        if (c.owner <= 0 || c.owner == enemy)
            return "Choose a country at peace with you";
        if (truce)
            return "Relations recover after the truce";
        break;
    case Command::War:
        if (enemy >= 0 || truce)
            return enemy >= 0 ? "Already at war" : "Wait until the truce ends";
        if (c.owner <= 0 || c.owner == pact)
            return "Choose a foreign country outside your pact";
        if (!army.strength)
            return "Recruit an army first";
        break;
    case Command::Peace:
        if (enemy < 0)
            return "Already at peace";
        if (warMonths < 3 && score < 10)
            return "Rival refuses talks before month three";
        break;
    case Command::Annex:
        if (enemy < 0 || score < 10)
            return "Win at least 10 war score";
        if (c.owner != enemy || army.cell < 0 || !army.path.empty() || p.cells[army.cell].region != c.region)
            return "Station your army in the selected enemy province";
        if (p.cells[p.countries[enemy].capital].region == c.region)
            return "Capital provinces cannot be annexed";
        break;
    }
    return {};
}
std::string Strategy::act(Planet& p, Command command, int i) {
    auto error = reason(p, command, i);
    if (!error.empty())
        return error;
    active = true;
    p.countries[0].gold -= cost(command);
    auto& c = p.cells[i];
    switch (command) {
    case Command::Recruit: {
        int count = std::min(24, 120 - army.strength);
        c.population -= count;
        army.cell = i;
        army.strength += count;
        p.totals();
        event = std::to_string(count) + " recruits joined the army";
        break;
    }
    case Command::Train:
        ++army.training;
        event = "Training improved to " + std::to_string(army.training);
        break;
    case Command::March:
        army.path = route(p, army.cell, i, inventions);
        event = "March ordered";
        break;
    case Command::Research:
        studying = true;
        event = "Studying " + std::string(invention());
        break;
    case Command::Pact:
        if (pact >= 0) {
            event = "Ended pact with " + p.countries[pact].name;
            pact = -1;
        } else {
            pact = c.owner;
            event = p.countries[pact].name + " accepted a trade pact";
        }
        break;
    case Command::War: {
        enemy = c.owner;
        auto& state = p.countries[enemy];
        rival.cell = state.capital;
        rival.strength = 30 + std::min(18, state.trade / 4);
        rival.training = p.cells[rival.cell].knowledge / 40;
        rival.path = route(p, rival.cell, p.countries[0].capital, 0);
        event = "At war with " + state.name;
        break;
    }
    case Command::Peace:
    case Command::Annex:
        peace(p, command == Command::Annex);
        break;
    }
    return {};
}
void Strategy::peace(Planet& p, bool annex) {
    auto& other = p.countries[enemy];
    if (annex) {
        int region = p.cells[army.cell].region;
        for (auto& c : p.cells)
            if (c.region == region)
                c.owner = 0;
        p.totals();
        event = other.name + " ceded province " + std::to_string(region + 1);
    } else {
        int before = p.countries[0].gold;
        if (score > 0)
            pay(other, p.countries[0], score);
        else
            pay(p.countries[0], other, -score);
        int delta = p.countries[0].gold - before;
        event = "Peace with " + other.name + (delta >= 0 ? " +" : " ") + std::to_string(delta) + " gold";
    }
    rival = {};
    army.path.clear();
    enemy = -1;
    warMonths = score = 0;
    truce = 12;
}
void Strategy::month(Planet& p) {
    if (!active)
        return;
    if (truce)
        --truce;
    auto& home = p.countries[0];
    auto& capital = p.cells[home.capital];
    if (pact >= 0) {
        auto& partner = p.countries[pact];
        int revenue = 2 + std::min(6, std::min(home.trade, partner.trade) / 10);
        home.gold = std::min(1000000, home.gold + revenue);
        partner.gold = std::min(1000000, partner.gold + revenue);
        auto& foreign = p.cells[partner.capital];
        if (foreign.knowledge > capital.knowledge)
            ++capital.knowledge;
        else if (foreign.knowledge < capital.knowledge)
            ++foreign.knowledge;
    }
    if (studying) {
        research += 5 + capital.knowledge / 10 + 3 * capital.school;
        if (research >= 100) {
            event = "Discovered " + std::string(invention());
            capital.knowledge = std::min(100, capital.knowledge + 5);
            ++inventions;
            research = 0;
            studying = false;
        }
    }
    bool marching = !army.path.empty();
    int troops = army.strength;
    march(p, army, inventions, rival.cell);
    supply(p, army, 0, inventions);
    if (troops && !army.strength)
        event = "Army lost to attrition";
    else if (marching && army.path.empty())
        event = "Army reached its destination";
    if (enemy < 0)
        return;
    ++warMonths;
    if (rival.strength) {
        // Redirect the invasion if the player moved their capital.
        if (rival.cell == home.capital)
            rival.path.clear();
        else if (rival.path.empty() || rival.path.back() != home.capital)
            rival.path = route(p, rival.cell, home.capital, 0);
        march(p, rival, 0, army.cell);
        supply(p, rival, enemy, 0);
    }
    if (contact(army.cell, rival.cell)) {
        auto power = [&](const Army& a, int owner) {
            const auto& c = p.cells[a.cell];
            return a.strength + a.training * 8 + (c.owner == owner ? 6 : 0) +
                   (c.biome == Planet::Biome::Alpine ? 5 : 0);
        };
        bool won = power(army, 0) > power(rival, enemy);
        Army& victor = won ? army : rival;
        Army& loser = won ? rival : army;
        victor.strength = std::max(1, victor.strength - loser.strength / 3);
        loser = {};
        score += won ? 15 : -15;
        event = won ? "Battle won" : "Army defeated";
    }
    if (army.cell >= 0 && p.cells[army.cell].owner == enemy)
        score += army.cell == p.countries[enemy].capital ? 6 : 3;
    if (rival.cell >= 0 && p.cells[rival.cell].owner == 0)
        score -= rival.cell == home.capital ? 6 : 3;
    score = std::clamp(score, -60, 60);
    if (score <= -30) {
        peace(p, false);
    } else if (warMonths % 6 == 0) {
        auto& other = p.countries[enemy];
        if (!rival.strength && other.gold >= 12) {
            rival.cell = other.capital;
            rival.strength = 24;
            other.gold -= 12;
        } else if (rival.strength && rival.training < 3 && other.gold >= 8) {
            ++rival.training;
            other.gold -= 8;
        }
    }
}
} // namespace globe
