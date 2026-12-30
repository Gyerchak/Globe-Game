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
void march(const Planet& p, Army& force, int tech, int opponent, int pace = 0) {
    int left = (tech >= 2 ? 24 : 16) + pace;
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
    constexpr std::string_view names[]{
        "Recruit", "Train", "March",  "Research", "Pact",     "War",    "Peace",   "Annex",   "Next corps",
        "Refit",   "Plan",  "Launch", "Arsenal",  "Doctrine", "Dig in", "Disband", "Tribute", "Trade rights"};
    return command >= Command::Recruit && command < Command::Count ? names[int(command)] : "Unknown";
}
std::string_view Strategy::invention() const {
    constexpr std::string_view names[]{"Cartography", "Logistics", "Medicine", "Complete"};
    return names[inventions];
}
std::string_view Strategy::modelName(int id) {
    constexpr std::string_view names[]{"Line infantry", "Field guns", "Armoured"};
    return names[id];
}
std::string_view Strategy::doctrineName() const {
    constexpr std::string_view names[]{"Defence in depth", "Fire support", "Rapid advance"};
    return names[doctrine];
}
int Strategy::cost(Command command) const {
    const auto& unit = formation(selectedForce);
    switch (command) {
    case Command::Recruit:
        return 12;
    case Command::Train:
        return 8 + unit.training * 4;
    case Command::March:
        return 2;
    case Command::Research:
        return 12 + inventions * 4;
    case Command::Works:
        return 30 + works * 12;
    case Command::Doctrine:
        return 10;
    case Command::Refit:
        return 8;
    case Command::Pact:
        return pact < 0 ? 6 : 0;
    default:
        return 0;
    }
}
std::string Strategy::reason(const Planet& p, Command command, int i) const {
    const auto& unit = formation(selectedForce);
    if (p.countries.empty() || i < 0 || i >= Planet::size || command < Command::Recruit ||
        command >= Command::Count || (!grand && command > Command::Annex))
        return "Invalid order";
    const auto& c = p.cells[i];
    if (p.countries.front().gold < cost(command))
        return "Not enough gold";
    switch (command) {
    case Command::Recruit:
        if (c.owner != 0 || !c.settled || c.population < 48)
            return "Choose your town with at least 48 people";
        if (unit.cell >= 0 && (unit.cell != i || !unit.path.empty()))
            return "Reinforce at your army's town";
        if (unit.strength >= 120)
            return "Army is at full strength";
        break;
    case Command::Train:
        if (!unit.strength || !unit.path.empty())
            return "Train a stationary army";
        if (unit.training >= 3)
            return "Training complete";
        break;
    case Command::March:
        if (!unit.strength)
            return "Recruit an army first";
        if (!c.land() || i == unit.cell || (!unit.path.empty() && unit.path.back() == i))
            return "Choose another land destination";
        if (c.owner > 0 && c.owner != enemy && c.owner != pact && c.owner != ally)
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
        if (c.owner <= 0 || c.owner == pact || c.owner == ally)
            return "Choose a realm outside your pact and marriage alliance";
        if (!strength())
            return "Recruit an army first";
        break;
    case Command::Peace:
        if (enemy < 0)
            return "Already at peace";
        if (warMonths < 3 && score < 10)
            return "Rival refuses talks before month three";
        break;
    case Command::Next:
        if (slots() < 2)
            return "A second corps becomes available in 1836";
        break;
    case Command::Refit:
        if (!era)
            return "Industrial production begins in 1836";
        if (!unit.strength || !unit.path.empty())
            return "Halt a corps to change its equipment";
        if (materiel < 12)
            return "Refitting needs 12 equipment from arsenals";
        break;
    case Command::Plan:
        if (!era)
            return "Battle plans become available in 1836";
        if (!unit.strength || !unit.path.empty())
            return "Plan from a stationary corps";
        if (enemy < 0 || c.owner != enemy || unit.cell == i)
            return "Select a different enemy objective";
        break;
    case Command::Execute:
        if (unit.target < 0 || unit.assault || enemy < 0)
            return "Prepare an offensive first";
        if (unit.planning < 25)
            return "Build at least 25% planning first";
        break;
    case Command::Works:
        if (!era)
            return "Industrial production begins in 1836";
        if (!c.market || c.owner != 0)
            return "Select a home market to supply the arsenal";
        if (works >= 6)
            return "All six production lines are open";
        break;
    case Command::Doctrine:
        if (!era)
            return "Industrial doctrines begin in 1836";
        break;
    case Command::Entrench:
        if (!unit.strength || !p.cells[unit.cell].land())
            return "Choose a corps on land";
        break;
    case Command::StandDown:
        if (!unit.strength || p.cells[unit.cell].owner != 0 || !p.cells[unit.cell].settled)
            return "Return to a home town to disband";
        break;
    case Command::Reparations:
    case Command::Concession:
        if (enemy < 0 || score < (command == Command::Reparations ? 15 : 20))
            return command == Command::Reparations ? "Earn 15 war score for two years of payments"
                                                   : "Earn 20 war score for forced trade access";
        if (command == Command::Concession && pact >= 0)
            return "End your existing pact first";
        break;
    case Command::Count:
        return "Invalid order";
    case Command::Annex:
        if (enemy < 0 || score < 10)
            return "Win at least 10 war score";
        if (c.owner != enemy || unit.cell < 0 || !unit.path.empty() || p.cells[unit.cell].region != c.region)
            return "Station your army in the selected enemy province";
        if (p.cells[p.countries[enemy].capital].region == c.region)
            return "Capital provinces cannot be annexed";
        break;
    }
    return {};
}
std::string Strategy::act(Planet& p, Command command, int i) {
    auto& unit = formation(selectedForce);
    auto error = reason(p, command, i);
    if (!error.empty())
        return error;
    active = true;
    p.countries[0].gold -= cost(command);
    auto& c = p.cells[i];
    switch (command) {
    case Command::Recruit: {
        int count = std::min(24, 120 - unit.strength);
        c.population -= count;
        unit.cell = i;
        unit.strength += count;
        p.totals();
        event = std::to_string(count) + " recruits joined the army";
        break;
    }
    case Command::Train:
        ++unit.training;
        event = "Training improved to " + std::to_string(unit.training);
        break;
    case Command::March:
        unit.target = -1;
        unit.fortify = unit.assault = false;
        unit.digging = unit.planning = 0;
        unit.path = route(p, unit.cell, i, inventions);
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
    case Command::Next:
        selectedForce = (selectedForce + 1) % slots();
        event = "Corps " + std::to_string(selectedForce + 1) + " selected";
        break;
    case Command::Refit:
        materiel -= 12;
        unit.model = (unit.model + 1) % slots();
        unit.organization = 45;
        event = std::string(modelName(unit.model)) + " equipped";
        break;
    case Command::Plan:
        unit.target = i;
        unit.assault = unit.fortify = false;
        unit.planning = 0;
        event = "Offensive planned. Prepare for one month.";
        break;
    case Command::Execute:
        unit.path = route(p, unit.cell, unit.target, inventions);
        unit.assault = true;
        unit.digging = 0;
        event = "Offensive launched";
        break;
    case Command::Works:
        ++works;
        event = "New equipment line opened";
        break;
    case Command::Doctrine:
        doctrine = (doctrine + 1) % 3;
        event = std::string(doctrineName());
        break;
    case Command::Entrench:
        unit.path.clear();
        unit.fortify = true;
        unit.assault = false;
        unit.target = -1;
        unit.planning = 0;
        event = "Holding position";
        break;
    case Command::StandDown:
        p.cells[unit.cell].population += unit.strength;
        unit = {};
        p.totals();
        event = "Troops returned to town";
        break;
    case Command::Reparations:
    case Command::Concession: {
        int defeated = enemy;
        score = 0;
        peace(p, false);
        if (command == Command::Reparations) {
            debtor = defeated;
            reparations = 24;
            event = "Two years of tribute secured";
        } else {
            pact = defeated;
            event = "Trade rights secured";
        }
        break;
    }
    case Command::Count:
        break;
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
        int region = p.cells[formation(selectedForce).cell].region;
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
    for (int i = 0; i < slots(); ++i) {
        auto& unit = formation(i);
        unit.path.clear();
        unit.target = -1;
        unit.planning = 0;
        unit.assault = false;
    }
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
    operations(p);
}
void Strategy::operations(Planet& p) {
    auto& home = p.countries[0];
    if (reparations > 0) {
        pay(p.countries[debtor], home, 3);
        if (!--reparations)
            debtor = -1;
    }
    if (grand && era) {
        // Price is an index with 100 at par. Unfunded lines go idle.
        int costPerLine = std::max(1, toolsPrice / 70);
        int lines = std::min({works, home.gold / costPerLine, (240 - materiel + 3) / 4});
        home.gold -= lines * costPerLine;
        output = std::min(240 - materiel, lines * 4);
        materiel += output;
    }
    for (int i = 0; i < slots(); ++i) {
        auto& unit = formation(i);
        if (!unit.strength)
            continue;
        bool marching = !unit.path.empty();
        int pace = grand && era ? 6 * (doctrine == 2) + 6 * (unit.model == 2) - 3 * (unit.model == 1) : 0;
        march(p, unit, inventions, rival.cell, pace);
        supply(p, unit, 0, inventions);
        if (!unit.strength) {
            event = "Army lost to attrition";
            continue;
        }
        if (marching && unit.path.empty())
            event = "Army reached its destination";
        if (grand) {
            const auto& here = p.cells[unit.cell];
            int need = unit.model * (1 + marching + unit.strength / 50);
            int issued = std::min(need, materiel);
            materiel -= issued;
            bool friendly = here.owner > 0 && (here.owner == pact || here.owner == ally);
            int base = here.owner == 0 ? 98 : friendly ? 82 : 67;
            unit.supply =
                std::clamp(base + 12 * here.road + 15 * here.market - 10 * !here.land() -
                               12 * (need - issued) - std::max(0, foodPrice - 100) / 3 - discontent / 5,
                           0, 100);
            unit.organization = std::clamp(unit.organization + unit.supply / 5 - 8 - 13 * marching, 10, 100);
            if (unit.fortify)
                unit.digging = std::min(30, unit.digging + 6 + 4 * (doctrine == 0));
            if (unit.target >= 0 && !unit.assault)
                unit.planning = std::min(100, unit.planning + 25 + 5 * unit.training);
            if (unit.supply < 25 && --unit.strength == 0) {
                unit = {};
                event = "A corps ran out of supplies";
            }
        }
    }
    if (enemy < 0)
        return;
    ++warMonths;
    if (rival.strength) {
        // Redirect the invasion if the player moved their capital.
        if (rival.cell == home.capital)
            rival.path.clear();
        else if (rival.path.empty() || rival.path.back() != home.capital)
            rival.path = route(p, rival.cell, home.capital, 0);
        // Stop at the first intercept along the enemy route, even for a flank corps.
        int stop = army.cell;
        if (slots() > 1) {
            auto intercept = [&](int location) {
                for (int n = 0; n < slots(); ++n)
                    if (contact(location, formation(n).cell)) {
                        stop = formation(n).cell;
                        return true;
                    }
                return false;
            };
            if (!intercept(rival.cell))
                for (int id : rival.path)
                    if (intercept(id))
                        break;
        }
        march(p, rival, 0, stop);
        supply(p, rival, enemy, 0);
    }
    int lead = -1, power = 0;
    for (int i = 0; i < slots(); ++i) {
        const auto& unit = formation(i);
        if (!contact(unit.cell, rival.cell))
            continue;
        auto& here = p.cells[unit.cell];
        int value = unit.strength + unit.training * 8 + 6 * (here.owner == 0) +
                    5 * (here.biome == Planet::Biome::Alpine);
        if (grand) {
            // Mechanised units need supply and open terrain. Plans trade time for impact.
            int guns = unit.model == 2   ? (here.forest > 60 || here.river ? 10 : 30)
                       : unit.model == 1 ? 18
                                         : 0;
            value += commandBonus + unit.digging + (guns + 7 * (doctrine == 1 && era)) * unit.supply / 100;
            value = value * (100 + unit.organization + (unit.assault ? unit.planning / 2 : 0)) / 200;
        }
        if (lead < 0)
            lead = i;
        power += value;
    }
    if (lead >= 0) {
        auto& here = p.cells[rival.cell];
        int resistance = rival.strength + rival.training * 8 + 6 * (here.owner == enemy) +
                         5 * (here.biome == Planet::Biome::Alpine) + era * 8;
        auto& first = formation(lead);
        bool won = power > resistance;
        Army& victor = won ? first : rival;
        Army& loser = won ? rival : first;
        victor.strength = std::max(1, victor.strength - loser.strength / 3);
        loser = {};
        if (grand && won)
            first.organization = std::max(10, first.organization - 22);
        score += won ? 15 : -15;
        event = won ? "Battle won" : "Army defeated";
    }
    for (int i = 0; i < slots(); ++i) {
        auto& unit = formation(i);
        // Occupation rewards ground held, once per tile even when corps stack.
        bool counted = false;
        for (int j = 0; j < i; ++j)
            counted |= formation(j).cell == unit.cell;
        if (!counted && unit.cell >= 0 && p.cells[unit.cell].owner == enemy)
            score += unit.cell == p.countries[enemy].capital ? 6 : 3;
        if (unit.assault && unit.path.empty()) {
            unit.target = -1;
            unit.assault = false;
            unit.planning = 0;
        }
    }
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
