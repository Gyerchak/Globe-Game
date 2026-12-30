#include "society.hpp"
#include <algorithm>
#include <cstdlib>

namespace globe {
namespace {
using State = Society::State;
using std::to_string;
constexpr std::array<std::string_view, 4> groups{"Farmers", "Artisans", "Traders", "Teachers"};
constexpr std::array<std::string_view, 4> statutes{"Farm aid", "Excise", "Open borders", "Public schools"};
// Each row is a law's effect on the four constituencies.
constexpr int platform[4][4] = {{15, 6, -9, -4}, {-7, 10, -16, 3}, {-10, -6, 16, 10}, {-6, 7, -4, 20}};
int percent(int n) {
    return std::clamp(n, 0, 100);
}
void council(State& s) {
    int seats = 0, trust = 0, count = 0, votes = 0;
    for (int i = 0; i < 4; ++i) {
        if (s.cabinet[i]) {
            seats += s.clout[i];
            trust += s.clout[i] * s.approval[i];
            ++count;
        }
        if (s.bill >= 0) {
            int stance = platform[s.bill][i] * (s.laws[s.bill] ? -1 : 1);
            votes += s.clout[i] * percent(30 + s.approval[i] / 3 + stance * 2 + 10 * s.cabinet[i]);
        }
    }
    // Broad cabinets pay a coordination cost, even with unanimous support.
    s.legitimacy = percent(seats / 2 + trust / 150 - std::max(0, count - 2) * 13 + s.support - s.unrest / 4);
    s.votes = votes / 100;
}
struct Market {
    std::int64_t food = 0, tools = 0, people = 0, education = 0, access = 0;
    int low = -1, high = -1, push = 10000, pull = -10000;
    bool aid = false, schools = false;
};
void produce(Planet::Cell& c, int id, State& s, Market& m, bool advance) {
    using R = Planet::Resource;
    int n = c.population;
    bool crop = c.resource == R::Grain || c.resource == R::Fish;
    bool metal = c.resource == R::Iron || c.resource == R::Copper;
    bool raw = metal || c.resource == R::Timber || c.resource == R::Salt;
    if (advance && m.schools && c.settled)
        c.knowledge = std::min(100, c.knowledge + 1);
    int access = 30 + 20 * c.road + 30 * c.market + 10 * c.settled + 10 * (c.river > 0);
    int teachers = n * (c.knowledge / 12 + 10 * c.school + 3 * m.schools) / 100;
    int traders = n * (2 + 3 * c.road + 16 * c.market + 3 * s.laws[2]) / 100;
    int artisans = n * (8 + 13 * c.settled + 12 * raw + c.knowledge / 10 - 4 * c.farm) / 100;
    int farmers = n - artisans - traders - teachers;
    s.jobs[0] += farmers;
    s.jobs[1] += artisans;
    s.jobs[2] += traders;
    s.jobs[3] += teachers;
    int yield = 76 + c.soil + 56 * c.farm + 40 * crop + 24 * m.aid + c.knowledge / 4;
    if (c.weather == Planet::Weather::Storm || c.temperature < -12 || c.temperature > 40)
        yield = yield * 3 / 4;
    m.food += farmers * yield;
    m.tools += artisans * (95 + access / 2 + 46 * raw + 35 * metal + c.knowledge);
    m.education += n * c.knowledge;
    m.people += n;
    m.access += n * access;
    if (!c.settled || (!c.road && !c.market && id != s.grant))
        return;
    int appeal = access / 2 + c.soil / 3 + c.knowledge / 3 + 18 * c.farm + 12 * c.school +
                 48 * (id == s.grant) - n / 16 - 20 * (c.weather == Planet::Weather::Storm);
    if (appeal > m.pull) {
        m.pull = appeal;
        m.high = id;
    }
    if (appeal < m.push) {
        m.push = appeal;
        m.low = id;
    }
}
void balance(State& s, Market& m, Planet::Country& country, bool advance) {
    auto people = std::max<std::int64_t>(1, m.people);
    int connection = int(m.access / people);
    int links = std::min(40, country.trade) + connection / 5;
    // Deliveries damp local shortages and gluts. Both prices use 100 as parity.
    auto price = [&](std::int64_t supply, int need) {
        auto demand = people * need;
        int spot = int(std::clamp<std::int64_t>(100 * demand / std::max<std::int64_t>(1, supply), 45, 220));
        return 100 + (spot - 100) * (100 - links) / 100;
    };
    s.grainPrice = price(m.food, 100);
    s.toolsPrice = price(m.tools, 20) + 15 * s.laws[1];
    s.wellbeing = percent(53 + connection / 7 + int(m.education / people) / 7 + (100 - s.grainPrice) / 3 +
                          (100 - s.toolsPrice) / 5 + 4 * m.schools - s.unrest / 8);
    constexpr int weight[] = {1, 3, 6, 8};
    std::int64_t total = 0;
    for (int i = 0; i < 4; ++i)
        total += std::int64_t(s.jobs[i]) * weight[i] + 1;
    int left = 100;
    int wage[] = {(s.grainPrice - 100) / 4, (s.toolsPrice - 100) / 4, links / 3 - 6,
                  int(m.education / people) / 6 - 5};
    for (int i = 0; i < 4; ++i) {
        s.clout[i] = int((std::int64_t(s.jobs[i]) * weight[i] + 1) * 100 / total);
        left -= s.clout[i];
        int mood = 22 + s.wellbeing / 2 + wage[i];
        for (int law = 0; law < 4; ++law)
            if (s.laws[law])
                mood += platform[law][i];
        s.approval[i] = percent(mood);
    }
    *std::max_element(s.clout.begin(), s.clout.end()) += left;
    council(s);
    if (!advance)
        return;
    int dissent = 0;
    for (int i = 0; i < 4; ++i)
        dissent += s.clout[i] * std::max(0, 50 - s.approval[i]);
    int tension = percent(dissent / 50 + std::max(0, 55 - s.wellbeing) + std::max(0, 40 - s.legitimacy));
    s.unrest += std::clamp(tension - s.unrest, -3, 5);
    int income = std::min(5, s.jobs[2] / 250) + 4 * s.laws[1] - 3 * m.aid - 4 * m.schools - s.unrest / 15;
    int next = std::clamp(country.gold + income, 0, 1000000);
    s.revenue = next - country.gold;
    country.gold = next;
}
void legislate(State& s, bool ai, std::string& event, int budget) {
    if (ai && s.bill < 0) {
        if (s.laws[1] != (budget < 60) && (budget < 60 || budget > 240))
            s.bill = 1;
        else if (s.grainPrice > 110 && !s.laws[0] && budget > 80)
            s.bill = 0;
        else if (!s.laws[3] && budget > 130)
            s.bill = 3;
        else if (!s.laws[2] && s.wellbeing > 48)
            s.bill = 2;
        if (s.bill >= 0) {
            for (int i = 0; i < 4; ++i)
                s.cabinet[i] = (platform[s.bill][i] > 0) != s.laws[s.bill];
            council(s);
        }
    }
    if (s.bill < 0)
        return;
    s.progress += std::clamp((s.votes + s.legitimacy - 58) / 4, 3, 22);
    if (s.progress >= 100) {
        bool& active = s.laws[s.bill];
        active = !active;
        if (!ai)
            event = std::string(statutes[s.bill]) + (active ? " enacted" : " repealed");
        s.unrest = percent(s.unrest + std::max(0, 50 - s.votes) / 2);
        s.bill = -1;
        s.progress = s.votes = 0;
    }
}
} // namespace
void Society::initialise(Planet& p) {
    states.assign(p.countries.size(), State{});
    movement.clear();
    movement.reserve(states.size());
    event.clear();
    assess(p, false, -1, -1);
}
void Society::month(Planet& p, int pact, int enemy) {
    event.clear();
    movement.clear();
    p.migrants = 0;
    assess(p, true, pact, enemy);
}
void Society::assess(Planet& p, bool advance, int pact, int enemy) {
    int count = int(p.countries.size());
    states.resize(count);
    std::vector<Market> markets(count);
    for (int i = 0; i < count; ++i) {
        auto& s = states[i];
        s.jobs.fill(0);
        s.arrivals = s.departures = 0;
        if (s.grant >= 0 && p.cells[s.grant].owner != i)
            s.grant = -1, s.months = 0;
        auto& m = markets[i];
        int cash = p.countries[i].gold;
        m.aid = s.laws[0] && cash >= 3;
        m.schools = s.laws[3] && cash >= 4 + 3 * m.aid;
    }
    for (int id = 0; id < Planet::size; ++id) {
        auto& c = p.cells[id];
        if (c.owner >= 0 && c.population > 0)
            produce(c, id, states[c.owner], markets[c.owner], advance);
    }
    for (int i = 0; i < count; ++i)
        balance(states[i], markets[i], p.countries[i], advance);
    if (!advance)
        return;

    // Jobs and prices represent the census before each month's moves. One
    // cohort per country compares its local offer with foreign ports of entry.
    for (int i = 0; i < count; ++i) {
        auto& origin = markets[i];
        if (origin.low < 0)
            continue;
        auto& from = p.cells[origin.low];
        auto& home = states[i];
        int best = i, appeal = origin.pull;
        for (int j = 0; j < count; ++j) {
            if (j == i || markets[j].high < 0)
                continue;
            bool partner = (i == 0 && j == pact) || (j == 0 && i == pact);
            if ((i == 0 && j == enemy) || (j == 0 && i == enemy))
                continue;
            auto& target = states[j];
            if (!partner && !target.laws[2])
                continue;
            int offer = markets[j].pull + target.wellbeing - home.wellbeing +
                        (home.unrest - target.unrest) / 2 + (partner ? 8 : -16);
            if (offer > appeal) {
                appeal = offer;
                best = j;
            }
        }
        auto& to = p.cells[markets[best].high];
        int move = std::min({(appeal - origin.push) / 4, from.population / 18, 3000 - to.population,
                             3 + 4 * from.road + 5 * to.market + 4 * to.road});
        if (move <= 0 || &from == &to)
            continue;
        from.population -= move;
        to.population += move;
        if (from.knowledge > to.knowledge)
            ++to.knowledge;
        p.migrants += move;
        movement.push_back({origin.low, markets[best].high, move, i != best});
        if (best != i) {
            p.countries[i].population -= move;
            p.countries[best].population += move;
            home.departures += move;
            states[best].arrivals += move;
        }
    }
    for (int i = 0; i < count; ++i) {
        auto& s = states[i];
        if (s.months && --s.months == 0)
            s.grant = -1;
        legislate(s, i != 0, event, p.countries[i].gold);
    }
}
std::string Society::act(Planet& p, int index, int cell) {
    if (states.empty() || p.countries.empty())
        return "Choose a world with a government";
    if (index < 0 || index >= actionCount)
        return "Unknown society action";
    auto& s = states[0];
    if (index < 4) {
        if (s.cabinet[index] && std::count(s.cabinet.begin(), s.cabinet.end(), true) == 1)
            return "Keep a group in government";
        s.cabinet[index] = !s.cabinet[index];
    } else if (index < 8) {
        if (s.bill >= 0 && s.bill != index - 4)
            return "Withdraw the current bill first";
        s.bill = s.bill < 0 ? index - 4 : -1;
        s.progress = 0;
    } else {
        if (cell < 0 || cell >= Planet::size || p.cells[cell].owner != 0 || !p.cells[cell].settled)
            return "Choose one of your towns";
        if (s.months && s.grant == cell)
            return "Grant already active here";
        if (p.countries[0].gold < 18)
            return "Need 18 gold";
        p.countries[0].gold -= 18;
        s.grant = cell;
        s.months = 12;
    }
    council(s);
    return {};
}
std::string Society::label(int index) const {
    if (states.empty() || index < 0 || index >= actionCount)
        return {};
    auto& s = states[0];
    if (index < 4)
        return (s.cabinet[index] ? "Remove " : "Invite ") + std::string(groups[index]);
    if (index < 8)
        return (index - 4 == s.bill ? "Drop "
                : s.laws[index - 4] ? "Repeal "
                                    : "Pass ") +
               std::string(statutes[index - 4]);
    return s.months ? "Move grant (18g)" : "Town grant (18g)";
}
std::string_view Society::hint(int index) {
    static constexpr std::string_view tips[] = {"Farmers back aid and oppose open borders.",
                                                "Artisans back excise and public schools.",
                                                "Traders back open borders and oppose excise.",
                                                "Teachers back schools and open borders.",
                                                "3g/month for larger harvests. Traders oppose.",
                                                "+4g/month. Tools cost 15 more. Traders oppose.",
                                                "Admit foreign workers. Farmers and artisans oppose.",
                                                "4g/month for +1 town knowledge. Farmers oppose.",
                                                "Draw migrants to selected town for 12 months."};
    return index >= 0 && index < actionCount ? tips[index] : "";
}
std::vector<std::string> Society::lines() const {
    if (states.empty())
        return {"No government"};
    auto& s = states[0];
    std::vector<std::string> result{"Grain " + to_string(s.grainPrice) + "  Tools " +
                                        to_string(s.toolsPrice) + "  Budget " + (s.revenue >= 0 ? "+" : "") +
                                        to_string(s.revenue) + "g/mo",
                                    "Wellbeing " + to_string(s.wellbeing) + "  Unrest " +
                                        to_string(s.unrest) + "  Legitimacy " + to_string(s.legitimacy),
                                    "Abroad +" + to_string(s.arrivals) + " / -" + to_string(s.departures) +
                                        "  Grant " + to_string(s.months) + " mo",
                                    "* Cabinet    People / Clout / Approval"};
    for (int i = 0; i < 4; ++i)
        result.push_back((s.cabinet[i] ? "* " : "  ") + std::string(groups[i]) + "  " + to_string(s.jobs[i]) +
                         " / " + to_string(s.clout[i]) + "% / " + to_string(s.approval[i]) + "%");
    result.push_back(s.bill < 0 ? "No bill under debate"
                                : std::string(statutes[s.bill]) + "  Votes " + to_string(s.votes) +
                                      "%  Bill " + to_string(s.progress) + "%");
    return result;
}
} // namespace globe
