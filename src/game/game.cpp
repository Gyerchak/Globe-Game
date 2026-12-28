#include "game.hpp"
#include <algorithm>
#include <array>
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <string_view>

namespace globe {
using std::to_string;
namespace {
constexpr int Baltic = 0, Lusitania = 1, Crescent = 2, Malabar = 3, Ming = 4, Andes = 5;
constexpr int fleetMax = 15;
constexpr int noRoute = 4;

struct Goods {
    std::array<std::string_view, 16> local;
    size_t used = 0;
    std::vector<std::string_view> extra;

    bool contains(std::string_view good) const {
        const auto end = local.begin() + used;
        return std::find(local.begin(), end, good) != end || std::ranges::find(extra, good) != extra.end();
    }

    void add(std::string_view good) {
        if (contains(good))
            return;
        if (used < local.size())
            local[used++] = good;
        else
            extra.push_back(good);
    }

    int size() const { return int(used + extra.size()); }
};

struct PortScore {
    Goods goods;
    int points = 0;

    void add(const Port& port) {
        goods.add(port.good);
        points += 6 + 3 * port.market + port.fort;
    }

    template <size_t N> int total(const Nation& nation, const int (&agreements)[N]) const {
        return points ? points + goods.size() * 3 + 5 * nation.tech + nation.fleet +
                            8 * std::ranges::count(agreements, 1)
                      : 0;
    }
};

int portIncome(const Port& port, int faction) {
    return 2 + port.population / 3 + port.market * (faction == Malabar ? 5 : 3);
}

int totalIncome(int ports, int pacts) {
    return ports ? ports + 5 + 4 * pacts : 0;
}

int settlePrice(int faction, int route, int holdings) {
    return (faction == Andes ? 35 : 45) + 10 * (route == noRoute ? 0 : route) + 2 * holdings;
}

int attackPrice(int defense) {
    return 45 + 5 * defense;
}
} // namespace

Game::Game(int faction) : human(faction) {
    // The index of a port is also its on-disk ID.
    ports = {{"Gdansk", 18.65, 54.35, "Grain"}, // 0
             {"Riga", 24.1, 56.95, "Timber"},
             {"Tallinn", 24.75, 59.44, "Furs"},
             {"Stockholm", 18.06, 59.33, "Iron"},
             {"Copenhagen", 12.57, 55.68, "Fish"},
             {"Lubeck", 10.69, 53.87, "Salt"},
             {"Bergen", 5.32, 60.39, "Fish"},
             {"Amsterdam", 4.9, 52.37, "Cloth"},
             {"London", -0.12, 51.51, "Wool"},
             {"Dublin", -6.26, 53.35, "Wool"},
             {"Reykjavik", -21.94, 64.15, "Fish"}, // 10
             {"Brest", -4.49, 48.39, "Salt"},
             {"Bordeaux", -0.58, 44.84, "Wine"},
             {"Lisbon", -9.14, 38.72, "Wine"},
             {"Cadiz", -6.29, 36.53, "Salt"},
             {"Barcelona", 2.17, 41.39, "Cloth"},
             {"Genoa", 8.94, 44.41, "Silk"},
             {"Venice", 12.33, 45.44, "Glass"},
             {"Naples", 14.27, 40.85, "Wine"},
             {"Athens", 23.72, 37.98, "Oil"},
             {"Istanbul", 28.98, 41.01, "Silk"}, // 20
             {"Odesa", 30.72, 46.48, "Grain"},
             {"Beirut", 35.5, 33.89, "Timber"},
             {"Alexandria", 29.92, 31.2, "Grain"},
             {"Tunis", 10.18, 36.81, "Oil"},
             {"Algiers", 3.06, 36.75, "Wool"},
             {"Tangier", -5.81, 35.76, "Cloth"},
             {"Funchal", -16.91, 32.65, "Sugar"},
             {"Dakar", -17.45, 14.69, "Salt"},
             {"Praia", -23.51, 14.92, "Fish"},
             {"Accra", -0.19, 5.55, "Gold"}, // 30
             {"Lagos", 3.39, 6.45, "Oil"},
             {"Luanda", 13.23, -8.84, "Iron"},
             {"Walvis Bay", 14.5, -22.96, "Fish"},
             {"Cape Town", 18.42, -33.92, "Wine"},
             {"Maputo", 32.58, -25.97, "Gold"},
             {"Sofala", 34.68, -20.17, "Gold"},
             {"Mahajanga", 46.32, -15.72, "Timber"},
             {"Zanzibar", 39.19, -6.16, "Spices"},
             {"Mombasa", 39.67, -4.05, "Iron"},
             {"Mogadishu", 45.34, 2.04, "Cloth"}, // 40
             {"Aden", 45.03, 12.79, "Coffee"},
             {"Jeddah", 39.17, 21.49, "Coffee"},
             {"Muscat", 58.41, 23.59, "Salt"},
             {"Basra", 47.81, 30.51, "Grain"},
             {"Karachi", 67.01, 24.86, "Fish"},
             {"Surat", 72.83, 21.17, "Cloth"},
             {"Goa", 73.83, 15.49, "Iron"},
             {"Kochi", 76.27, 9.97, "Spices"},
             {"Colombo", 79.86, 6.93, "Spices"},
             {"Chennai", 80.27, 13.08, "Cloth"}, // 50
             {"Chittagong", 91.81, 22.36, "Grain"},
             {"Yangon", 96.16, 16.84, "Timber"},
             {"Malacca", 102.25, 2.19, "Spices"},
             {"Aceh", 95.32, 5.55, "Gold"},
             {"Jakarta", 106.85, -6.18, "Sugar"},
             {"Makassar", 119.41, -5.15, "Spices"},
             {"Brunei", 114.94, 4.89, "Timber"},
             {"Manila", 120.98, 14.6, "Sugar"},
             {"Hoi An", 108.33, 15.88, "Silk"},
             {"Guangzhou", 113.26, 23.13, "Silk"}, // 60
             {"Quanzhou", 118.59, 24.87, "Tea"},
             {"Ningbo", 121.55, 29.87, "Silk"},
             {"Qingdao", 120.38, 36.07, "Salt"},
             {"Busan", 129.08, 35.18, "Fish"},
             {"Nagasaki", 129.87, 32.75, "Silver"},
             {"Osaka", 135.5, 34.69, "Iron"},
             {"Hakodate", 140.73, 41.77, "Furs"},
             {"Darwin", 130.84, -12.46, "Fish"},
             {"Perth", 115.86, -31.95, "Wool"},
             {"Sydney", 151.21, -33.87, "Wool"}, // 70
             {"Auckland", 174.76, -36.85, "Timber"},
             {"Suva", 178.44, -18.14, "Sugar"},
             {"Honolulu", -157.86, 21.31, "Fish"},
             {"Vancouver", -123.12, 49.28, "Furs"},
             {"San Francisco", -122.42, 37.77, "Gold"},
             {"Acapulco", -99.89, 16.85, "Silver"},
             {"Panama", -79.52, 8.98, "Gold"},
             {"Guayaquil", -79.88, -2.17, "Cacao"},
             {"Callao", -77.15, -12.06, "Silver"},
             {"Arica", -70.32, -18.48, "Salt"}, // 80
             {"Valparaiso", -71.62, -33.05, "Wine"},
             {"Punta Arenas", -70.91, -53.16, "Fish"},
             {"Buenos Aires", -58.38, -34.6, "Grain"},
             {"Rio", -43.17, -22.91, "Sugar"},
             {"Recife", -34.88, -8.05, "Sugar"},
             {"Belem", -48.49, -1.46, "Timber"},
             {"Cayenne", -52.33, 4.94, "Cacao"},
             {"Cartagena", -75.48, 10.39, "Gold"},
             {"Veracruz", -96.14, 19.18, "Silver"},
             {"Havana", -82.37, 23.11, "Sugar"}, // 90
             {"San Juan", -66.11, 18.47, "Cacao"},
             {"Charleston", -79.93, 32.78, "Grain"},
             {"New York", -74, 40.71, "Furs"},
             {"Boston", -71.06, 42.36, "Timber"},
             {"Halifax", -63.58, 44.65, "Fish"},
             {"St John's", -52.71, 47.56, "Fish"},
             {"Nuuk", -51.72, 64.18, "Furs"},
             {"Ponta Delgada", -25.67, 37.74, "Sugar"}};
    auto lane = [this](int level, std::initializer_list<int> stops) {
        for (auto it = stops.begin() + 1; it != stops.end(); ++it)
            links.push_back({it[-1], *it, level});
    };
    lane(0, {0, 1, 2, 3, 4, 5, 0, 3});
    lane(0, {0, 4, 6, 7, 8, 9, 11, 12, 13, 14, 26, 25, 24, 23, 22, 20, 19, 18, 16, 15, 14});
    lane(0, {4, 7, 11, 8, 6});
    lane(0, {25, 15});
    lane(0, {24, 18, 17, 19, 23});
    lane(0, {21, 20});
    lane(0, {13, 26, 27, 13});
    lane(0, {14, 27});
    lane(1, {6, 10, 9});
    lane(1, {13, 98, 27, 28, 29, 27});
    lane(0, {28, 30, 31, 32, 33, 34, 35, 36, 38, 39, 40, 41, 42, 23});
    lane(1, {35, 37, 38});
    lane(0, {41, 43, 44, 45, 46, 47, 48, 49, 50, 51, 52, 53, 54,
             55, 56, 57, 58, 59, 60, 61, 62, 63, 64, 65, 66, 67});
    lane(0, {43, 45});
    lane(0, {46, 48, 50});
    lane(1, {43, 48, 41});
    lane(1, {40, 48, 37});
    lane(1, {49, 54, 52});
    lane(0, {53, 55, 57, 59, 53});
    lane(1, {61, 58, 56});
    lane(1, {62, 65});
    lane(1, {56, 68, 69, 55});
    lane(1, {68, 70, 69});
    lane(2, {37, 69});
    lane(1, {70, 71, 72});
    lane(2, {56, 72, 73, 75});
    lane(3, {66, 73, 76, 58});
    lane(3, {67, 74});
    lane(3, {71, 81});
    lane(0, {74, 75, 76, 77, 78, 79, 80, 81, 82, 83, 84, 85, 86, 87, 88, 77});
    lane(0, {78, 80});
    lane(1, {77, 79, 81});
    lane(1, {77, 89, 76});
    lane(0, {89, 90, 91, 88, 90, 92, 93, 94, 95, 96});
    lane(1, {87, 91, 92});
    lane(2, {10, 97, 96, 9});
    lane(2, {96, 98, 91, 29, 85});
    lane(3, {84, 32});
    lane(3, {34, 83});
    nations = {{"Baltic League", "Markets cost 10 less", 0}, {"Lusitania", "Research costs 25 less", 13},
               {"Crescent", "+2 fleet strength", 23},        {"Malabar", "+2 income per market level", 48},
               {"Ming", "+2 defense at every port", 61},     {"Andes", "Settling costs 10 less", 79}};
    if (human < 0 || human >= int(nations.size()))
        throw std::invalid_argument("Unknown faction");
    for (int i = 0; i < int(nations.size()); ++i) {
        auto& p = ports[nations[i].home];
        p.owner = i;
        p.population = 5;
        p.fort = 1;
    }
    note("Choose a linked port to settle.");
}
int Game::route(int f, int p) const {
    if (ports[p].owner == f)
        return 0;
    int best = noRoute;
    for (auto l : links)
        if ((l.a == p && ports[l.b].owner == f) || (l.b == p && ports[l.a].owner == f))
            best = std::min(best, l.tech);
    return best;
}
void Game::routes(int f, std::vector<int>& levels) const {
    levels.assign(ports.size(), noRoute);
    for (auto [a, b, tech] : links) {
        const bool ownA = ports[a].owner == f, ownB = ports[b].owner == f;
        if (ownA && !ownB)
            levels[b] = std::min(levels[b], tech);
        if (ownB && !ownA)
            levels[a] = std::min(levels[a], tech);
    }
    for (size_t p = 0; p < ports.size(); ++p)
        if (ports[p].owner == f)
            levels[p] = 0;
}
bool Game::reachable(int p) const {
    if (p < 0 || p >= int(ports.size()))
        return false;
    const int tech = nations[human].tech;
    if (ports[p].owner == human)
        return tech >= 0;
    if (tech >= noRoute)
        return true;
    return std::ranges::any_of(links, [&](const Link& link) {
        return link.tech <= tech && ((link.a == p && ports[link.b].owner == human) ||
                                     (link.b == p && ports[link.a].owner == human));
    });
}
bool Game::pact(int a, int b) const {
    return agreements[a][b] == 1;
}
int Game::count(int f) const {
    return std::ranges::count(ports, f, &Port::owner);
}
int Game::contractDue() const {
    return std::min(lastYear, startYear + (year - startYear) / 4 * 4 + 3);
}
Contract Game::contract(int f) const {
    // Reference ports define the goods, any port exporting the same cargo works.
    constexpr int local[][2] = {{0, 1}, {13, 14}, {23, 22}, {48, 47}, {61, 60}, {79, 78}};
    constexpr int pairs[][2] = {{3, 0},   {48, 13}, {14, 60}, {41, 1},  {79, 23}, {61, 27},
                                {22, 46}, {77, 50}, {3, 70},  {78, 79}, {28, 41}, {13, 54}};
    int cycle = (year - startYear) / 4;
    auto cargo = cycle == 0 ? local[f] : pairs[(cycle - 1 + f * 2) % std::size(pairs)];
    auto supplier = [&](int origin) {
        int partner = -1, independent = -1;
        for (int i = 0; i < int(ports.size()); i++) {
            if (ports[i].good != ports[origin].good)
                continue;
            int owner = ports[i].owner;
            if (owner == f)
                return i;
            if (owner >= 0 && pact(f, owner))
                partner = i;
            else if (partner < 0 && route(f, i) <= nations[f].tech)
                independent = i;
        }
        if (partner >= 0)
            return partner;
        return independent >= 0 ? independent : origin;
    };
    int a = supplier(cargo[0]), b = supplier(cargo[1]);
    auto access = [&](int i) {
        int owner = ports[i].owner;
        return owner == f || (owner >= 0 && pact(f, owner));
    };
    return {a, b, contractDue(), access(a), access(b)};
}
int Game::income(int f) const {
    int total = 0;
    for (auto& p : ports)
        if (p.owner == f)
            total += portIncome(p, f);
    return totalIncome(total, std::ranges::count(agreements[f], 1));
}
int Game::score(int f) const {
    PortScore result;
    for (auto& p : ports)
        if (p.owner == f)
            result.add(p);
    return result.total(nations[f], agreements[f]);
}
int Game::power(int f) const {
    return nations[f].fleet + (f == Crescent ? 2 : 0);
}
int Game::defense(int p) const {
    auto& t = ports[p];
    return t.owner < 0 ? 0 : power(t.owner) / 2 + 2 * t.fort + t.population / 5 + (t.owner == Ming ? 2 : 0);
}
int Game::price(int f, int p, Order id) const {
    switch (id) {
    case Order::Settle:
        return settlePrice(f, route(f, p), count(f));
    case Order::Attack:
        return attackPrice(defense(p));
    case Order::Market:
        return (f == Baltic ? 15 : 25) + 15 * ports[p].market;
    case Order::Fort:
        return 20 + 15 * ports[p].fort;
    case Order::Fleet:
        return nations[f].fleet == fleetMax - 1 ? 15 : 30;
    case Order::Pact:
        return offers[ports[p].owner][f] ? 0 : 35;
    case Order::Break:
        return 0;
    case Order::Research:
        return (f == Lusitania ? 35 : 60) + 35 * nations[f].tech;
    }
    throw std::invalid_argument("Unknown order");
}
std::vector<Action> Game::orders(int p) const {
    if (over)
        return {};
    std::vector<Action> list;
    list.reserve(4);
    const auto& n = nations[human];
    auto add = [&](Order id, std::string label, std::string reason = "") {
        int cost = price(human, p, id);
        if (reason.empty() && !actions)
            reason = "End turn first";
        if (reason.empty() && n.gold < cost)
            reason = "Need " + to_string(cost - n.gold) + " more gold";
        bool enabled = reason.empty();
        list.push_back(
            {id, std::move(label), cost ? to_string(cost) + "g" : "Free", std::move(reason), enabled});
    };
    if (p >= 0 && p < int(ports.size())) {
        const auto& t = ports[p];
        int f = t.owner, r = route(human, p);
        std::string blocked;
        if (r == noRoute)
            blocked = "No adjacent holding";
        else if (r > n.tech)
            blocked = "Needs navigation " + to_string(r);
        if (f < 0)
            add(Order::Settle, "Settle", blocked);
        else if (f == human) {
            add(Order::Market, "Build market", t.market == 3 ? "Market maxed" : "");
            add(Order::Fort, "Fortify", t.fort == 3 ? "Fort maxed" : "");
            add(Order::Fleet, n.fleet == fleetMax - 1 ? "Recruit +1 ship" : "Recruit +2 ships",
                n.fleet == fleetMax ? "Fleet full" : "");
        } else {
            if (pact(human, f))
                blocked = "Break pact first";
            else if (agreements[human][f] < 0)
                blocked = "Truce this year";
            else if (blocked.empty() && n.fleet < 2)
                blocked = "Need 2 ships";
            else if (blocked.empty() && power(human) <= defense(p))
                blocked = "Need strength " + to_string(defense(p) + 1);
            add(Order::Attack, "Attack (-2 ships)", blocked);
            if (pact(human, f))
                add(Order::Break, "Break pact");
            else if (players & (1u << f)) {
                if (offers[human][f])
                    add(Order::Break, "Withdraw offer");
                else
                    add(Order::Pact, offers[f][human] ? "Accept pact" : "Offer trade pact",
                        agreements[human][f] < 0 ? "Truce this year" : "");
            } else
                add(Order::Pact, "Trade pact (+4/yr)", agreements[human][f] < 0 ? "Truce this year" : "");
        }
    }
    add(Order::Research, n.tech == 3 ? "Navigation" : "Navigation " + to_string(n.tech + 1),
        n.tech == 3 ? "Fully researched" : "");
    return list;
}
void Game::note(std::string msg) {
    log.insert(log.begin(), to_string(year) + "  " + msg);
    if (log.size() > 8)
        log.pop_back();
}
bool Game::act(int p, Order id) {
    for (auto& o : orders(p))
        if (o.id == id && o.enabled) {
            --actions;
            history.push_back((id == Order::Research ? 0 : p + 1) * 10 + int(id));
            execute(human, p, id, price(human, p, id));
            finish();
            return true;
        }
    return false;
}
void Game::execute(int f, int p, Order id, int cost) {
    auto& n = nations[f];
    n.gold -= cost;
    if (id == Order::Research) {
        ++n.tech;
        if (f == human)
            note("Navigation " + to_string(n.tech) + " unlocked");
        return;
    }
    auto& t = ports[p];
    int other = t.owner;
    switch (id) {
    case Order::Settle:
        t.owner = f;
        t.population = 2;
        if (f == human)
            note("Settled " + t.name);
        break;
    case Order::Market:
        ++t.market;
        if (f == human)
            note(t.name + " market " + to_string(t.market));
        break;
    case Order::Fort:
        ++t.fort;
        if (f == human)
            note(t.name + " fort " + to_string(t.fort));
        break;
    case Order::Fleet:
        n.fleet = std::min(n.fleet + 2, fleetMax);
        if (f == human)
            note("Fleet now " + to_string(n.fleet));
        break;
    case Order::Attack:
        t.owner = f;
        t.fort = std::max(0, t.fort - 1);
        n.fleet = std::max(0, n.fleet - 2);
        if (f == human || other == human)
            note(n.name + " took " + t.name);
        if (count(other) == 0) {
            for (int i = 0; i < int(nations.size()); ++i)
                agreements[i][other] = agreements[other][i] = 0;
            note(nations[other].name + " eliminated");
        }
        break;
    case Order::Pact:
    case Order::Break:
        if (players & (1u << other)) {
            if (id == Order::Pact && !offers[other][f]) {
                offers[f][other] = true;
                note(n.name + " offered a pact to " + nations[other].name);
                break;
            }
            if (id == Order::Break && offers[f][other]) {
                offers[f][other] = false;
                note(n.name + " withdrew its offer");
                break;
            }
            offers[other][f] = offers[f][other] = false;
        }
        agreements[other][f] = agreements[f][other] = id == Order::Pact ? 1 : -1;
        if (f == human)
            note((id == Order::Pact ? "Trading with " : "Pact ended: ") + nations[other].name);
        break;
    case Order::Research:
        break;
    }
}
void Game::ai(int f) {
    auto& n = nations[f];
    std::vector<int> levels;
    for (int k = 0; k < maxActions && !over; ++k) {
        int holdings = 0;
        Goods goods;
        for (const auto& port : ports)
            if (port.owner == f) {
                ++holdings;
                goods.add(port.good);
            }
        if (!holdings)
            return;

        routes(f, levels);
        int best = -1, target = -1, cost = 0;
        Order choice = Order::Fleet;
        auto consider = [&](int p, Order id, int value, int price) {
            if (value > best && n.gold >= price) {
                best = value;
                target = p;
                choice = id;
                cost = price;
            }
        };
        bool frontier = false;
        const int fleetPower = power(f);
        for (int p = 0; p < int(ports.size()); ++p) {
            int other = ports[p].owner;
            if (other == f)
                continue;
            int r = levels[p];
            if (r > n.tech)
                continue;
            if (other < 0) {
                bool novel = !goods.contains(ports[p].good);
                consider(p, Order::Settle, 60 + 10 * novel - 2 * r + (p + f + year) % 5,
                         settlePrice(f, r, holdings));
            } else if (!agreements[f][other]) {
                frontier = true;
                const int strength = defense(p);
                if (fleetPower > strength && n.fleet >= 5)
                    consider(p, Order::Attack, 62 + ports[p].market * 4 - strength, attackPrice(strength));
            }
        }
        // Rotate investments, saving the second action if there is no priority.
        int phase = (year - startYear + f) % 6;
        if (n.tech < 3 && (phase == 3 || best < 0))
            consider(-1, Order::Research, phase == 3 ? 77 : 45, price(f, -1, Order::Research));
        for (int p = 0; p < int(ports.size()); ++p) {
            auto& t = ports[p];
            if (t.owner != f)
                continue;
            if (n.fleet < fleetMax && (phase == 1 || frontier))
                consider(p, Order::Fleet,
                         frontier && n.fleet < 5 ? 80
                         : phase == 1            ? 50
                                                 : 20,
                         price(f, p, Order::Fleet));
            if (k == 0 && phase == 4 && t.fort < 3)
                consider(p, Order::Fort, 56 - t.fort, price(f, p, Order::Fort));
            if (k == 0 && t.market < 3 && (phase == 0 || (phase == 2 && year < 1510)))
                consider(p, Order::Market, 75 - t.market, price(f, p, Order::Market));
        }
        if (best < 0)
            break;
        execute(f, target, choice, cost);
        finish();
    }
}
void Game::finish() {
    std::array<PortScore, factionCount> scores;
    bool humanAlive = false;
    for (const auto& port : ports) {
        if (port.owner >= 0 && port.owner < int(nations.size()))
            scores[port.owner].add(port);
        humanAlive |=
            players ? (port.owner >= 0 && (players & (1u << port.owner))) != 0 : port.owner == human;
    }

    int leader = 0;
    int leadingScore = scores[0].total(nations[0], agreements[0]);
    for (int i = 1; i < int(nations.size()); ++i) {
        int points = scores[i].total(nations[i], agreements[i]);
        if (points > leadingScore) {
            leadingScore = points;
            leader = i;
        }
    }
    if (leadingScore >= goal || !humanAlive || year > lastYear) {
        over = true;
        winner = leader;
        actions = 0;
        year = std::min(year, lastYear);
        note(nations[leader].name + " wins!");
    }
}
void Game::endTurn() {
    if (over)
        return;
    history.push_back(-1);
    for (int i = 0; i < int(nations.size()); ++i)
        if (i != human && !(players & (1u << i)) && !over)
            ai(i);
    if (over)
        return;
    std::array<int, factionCount> incomes{};
    for (const auto& port : ports)
        if (port.owner >= 0 && port.owner < int(nations.size()))
            incomes[port.owner] += portIncome(port, port.owner);
    const bool due = year == contractDue();
    for (int i = 0; i < int(nations.size()); ++i) {
        nations[i].gold += totalIncome(incomes[i], std::ranges::count(agreements[i], 1));
        if (due && contract(i).ready() && count(i)) {
            nations[i].gold += 20;
            if (i == human)
                note("Contract filled   +20 gold");
        }
        for (auto& relation : agreements[i])
            if (relation < 0)
                relation = 0;
    }
    ++year;
    if (year % 3 == 0)
        for (auto& t : ports)
            if (t.owner >= 0 && t.population < 12)
                ++t.population;
    actions = maxActions;
    finish();
}
namespace {
std::string encode(int human, const std::vector<int>& history) {
    // Replaying the journal validates every order and restores the complete log.
    std::string data = "GLOBE1 " + to_string(human) + " " + to_string(history.size()) + "\n";
    for (int order : history)
        data += to_string(order) + "\n";
    unsigned long long sum = 0;
    for (char c : data)
        sum = sum * 131 + static_cast<unsigned char>(c);
    return data + to_string(sum) + "\n";
}
} // namespace
bool Game::save(const std::filesystem::path& path) const {
    if (players)
        return false;
    auto tmp = path;
    tmp += ".tmp";
    std::ofstream out(tmp, std::ios::binary | std::ios::trunc);
    if (!out)
        return false;
    out << encode(human, history);
    out.close();
    if (!out)
        return false;
    std::error_code ec;
    std::filesystem::rename(tmp, path, ec);
    return !ec;
}
bool Game::load(const std::filesystem::path& path) {
    std::ifstream in(path, std::ios::binary);
    std::array<char, 2048> bytes{};
    if (!in || in.read(bytes.data(), bytes.size()) || !in.eof())
        return false;
    std::string data(bytes.data(), in.gcount());
    std::istringstream input(data);
    std::string magic;
    int f, size;
    if (!(input >> magic >> f >> size) || magic != "GLOBE1" || f < 0 || f >= int(nations.size()) ||
        size < 0 || size > (lastYear - startYear + 1) * (maxActions + 1))
        return false;
    Game restored(f);
    for (int i = 0; i < size; ++i) {
        int code;
        if (!(input >> code) || restored.over)
            return false;
        if (code == -1)
            restored.endTurn();
        else if (code < 0 || code > int(ports.size()) * 10 + 7 ||
                 !restored.act(code / 10 - 1, Order(code % 10)))
            return false;
    }
    if (encode(f, restored.history) != data)
        return false;
    *this = std::move(restored);
    return true;
}
} // namespace globe
