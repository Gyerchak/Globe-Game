#include "provinces.hpp"
#include <algorithm>
#include <cstdlib>

namespace globe {
namespace {
using std::to_string;
int percent(int value) {
    return std::clamp(value, 0, 100);
}
} // namespace
void Provinces::initialise(Planet& p) {
    *this = Provinces{};
    regions.resize(p.centers.size());
    members.resize(regions.size());
    for (int cell = 0; cell < Planet::size; ++cell) {
        auto& c = p.cells[cell];
        if (c.land())
            members[c.region].push_back(cell);
    }
    for (int id = 0; id < int(regions.size()); ++id) {
        auto& r = regions[id];
        r.owner = p.cells[p.centers[id]].owner;
        if (r.owner == 0) {
            r.core = 100;
            r.control = 80;
            r.autonomy = 20;
            survey(p, id);
        }
    }
}
void Provinces::burden() {
    int outstanding = 0;
    for (auto& r : regions)
        if (r.owner == 0 && r.core < 100)
            outstanding += 100 - r.core;
    overextension = (outstanding + 4) / 5;
}
void Provinces::sync(Planet& p) {
    for (int id = 0; id < int(regions.size()); ++id) {
        auto& r = regions[id];
        int owner = p.cells[p.centers[id]].owner;
        if (owner == r.owner)
            continue;
        bool annexed = r.owner > 0;
        r = Region{};
        r.owner = owner;
        if (owner == 0) {
            r.control = annexed ? 15 : 35;
            r.autonomy = annexed ? 60 : 40;
            survey(p, id);
        }
    }
    burden();
}
void Provinces::survey(const Planet& p, int id) {
    auto& r = regions[id];
    int roads = 0, markets = 0, schools = 0, farms = 0, storms = 0, water = 0, towns = 0;
    int capacity = 0, population = 0;
    for (int cell : members[id]) {
        auto& c = p.cells[cell];
        roads += c.road;
        markets += c.market;
        schools += c.school;
        farms += c.farm;
        towns += c.settled;
        storms += c.weather == Planet::Weather::Storm;
        water += c.river > 0;
        population += c.population;
        // Match the climate-sensitive carrying capacity in Planet::economy.
        int places =
            c.soil * 4 + 30 + 480 * c.settled + 360 * c.farm + 140 * c.market + 80 * c.road + 3 * c.knowledge;
        if (c.weather == Planet::Weather::Storm || c.temperature < -12 || c.temperature > 40)
            places = places * 3 / 4;
        capacity += places;
    }
    r.capacity = capacity;
    r.population = population;
    int pressure = int(std::min<std::int64_t>(150, std::int64_t(population) * 100 / std::max(1, capacity)));
    int exposure = storms * 40 / std::max(1, int(members[id].size()));
    r.health = percent(67 + std::min(16, water + 5 * farms) + 4 * r.development - pressure / 4 - exposure);
    r.safety = percent(18 + r.control / 2 + std::min(12, roads) + 25 * (r.patrol > 0) - 15 * war);
    r.comfort =
        percent((r.health + r.safety) / 3 + 4 * r.development + std::min(20, 6 * schools + 5 * markets));
    r.influence = percent(std::min(28, roads * 2) + 15 * markets + 20 * r.charter + 4 * towns);
    r.prosperity = percent((r.health + r.safety + r.comfort) / 4 + r.influence / 4 + 3 * r.development);
}
void Provinces::month(Planet& p, int legitimacy, int pact, int enemy) {
    event.clear();
    sync(p);
    if (p.countries.empty())
        return;
    auto& home = p.countries[0];
    war = enemy >= 0;
    int strain = std::min(100, overextension);
    gain = {std::max(1, 2 + percent(legitimacy) / 30 - strain / 35), 2 + (pact >= 0) + (home.trade >= 15),
            2 + war};
    for (int i = 0; i < 3; ++i)
        power[i] = std::min(200, power[i] + gain[i]);
    std::int64_t tax = 0;
    int customs = 0;
    for (int id = 0; id < int(regions.size()); ++id) {
        auto& r = regions[id];
        if (r.owner != 0)
            continue;
        if (r.core > 0 && r.core < 100) {
            r.core = std::min(100, r.core + 4 + percent(legitimacy) / 25 + r.control / 25);
            if (r.core == 100)
                event = "Province " + to_string(id + 1) + " integrated";
        }
        int target = 40 + r.core / 4 + r.autonomy / 3 + percent(legitimacy) / 4 - strain / 3 - 10 * war +
                     20 * (r.patrol > 0);
        r.control += std::clamp(percent(target) - r.control, -3, 3);
        survey(p, id);
        // Taxable output depends on people actually living under effective rule.
        tax += std::int64_t(r.population) * r.prosperity * r.control * (100 - r.autonomy) / 1000000;
        if (r.charter)
            customs += r.influence * r.control / 100;
        if (r.patrol)
            --r.patrol;
    }
    burden();
    int dues = std::min(12, int(tax / 4000)) +
               std::min(10, (customs * (1 + std::min(4, home.trade / 10) + (pact >= 0)) + 99) / 100);
    int next = std::clamp(home.gold + dues - std::min(20, (overextension + 19) / 20), 0, 1000000);
    revenue = next - home.gold;
    home.gold = next;
}
std::string Provinces::act(Planet& p, int index, int cell) {
    if (index < 0 || index >= actionCount)
        return "Unknown province order";
    if (cell < 0 || cell >= Planet::size || p.cells[cell].owner != 0)
        return "Select your own province";
    int id = p.cells[cell].region;
    auto& r = regions[id];
    auto& c = p.cells[cell];
    if (r.owner != 0)
        return "Province ownership changed";
    switch (index) {
    case 0:
        if (r.core)
            return r.core == 100 ? "Already integrated" : "Registration in progress";
        if (power[0] < 32)
            return "Need 32 ADM";
        power[0] -= 32;
        r.core = 1;
        break;
    case 1:
        if (r.autonomy >= 80)
            return "Autonomy at maximum";
        r.autonomy += 20;
        r.control = percent(r.control + 15);
        break;
    case 2:
        if (r.core != 100 || r.autonomy == 0)
            return "Choose an autonomous core";
        if (power[0] < 15)
            return "Need 15 ADM";
        power[0] -= 15;
        r.autonomy -= 20;
        r.control = percent(r.control - 15);
        break;
    case 3:
        if (!c.settled)
            return "Select a town to develop";
        if (r.development >= 5)
            return "Province fully developed";
        if (power[0] < 20 || p.countries[0].gold < 12)
            return "Need 20 ADM and 12 gold";
        power[0] -= 20;
        p.countries[0].gold -= 12;
        ++r.development;
        c.knowledge = percent(c.knowledge + 8);
        break;
    case 4:
        if (!c.market)
            return "Select a market town";
        if (r.charter >= 3)
            return "Charter at maximum";
        if (power[1] < 25)
            return "Need 25 DIP";
        power[1] -= 25;
        ++r.charter;
        break;
    case 5:
        if (r.patrol)
            return "Patrol already active";
        if (power[2] < 20)
            return "Need 20 MIL";
        power[2] -= 20;
        r.patrol = 12;
        r.control = percent(r.control + 10);
        break;
    }
    survey(p, id);
    burden();
    return {};
}
std::string_view Provinces::label(int index) {
    static constexpr std::string_view labels[] = {"Register province", "Grant autonomy", "Centralise",
                                                  "Develop town",      "Trade charter",  "Patrol roads"};
    return index >= 0 && index < actionCount ? labels[index] : "";
}
std::string_view Provinces::hint(int index) {
    static constexpr std::string_view hints[] = {
        "32 ADM to integrate and reduce overextension.",   "+20 autonomy and +15 control. Less tax.",
        "15 ADM. -20 autonomy and -15 control in a core.", "20 ADM + 12g. +8 knowledge and better health.",
        "25 DIP at market. Raise influence and customs.",  "20 MIL. +10 control and safer roads for a year."};
    return index >= 0 && index < actionCount ? hints[index] : "";
}
std::vector<std::string> Provinces::lines(const Planet& p, int cell) const {
    auto points = [&](int i) { return to_string(power[i]) + "(+" + to_string(gain[i]) + ")"; };
    std::vector<std::string> out{"ADM " + points(0) + "  DIP " + points(1) + "  MIL " + points(2),
                                 "Overextension " + to_string(overextension) + "%  Net " +
                                     (revenue >= 0 ? "+" : "") + to_string(revenue) + "g/mo"};
    if (cell < 0 || cell >= Planet::size || p.cells[cell].owner != 0) {
        out.push_back("Select your own province");
        return out;
    }
    int id = p.cells[cell].region;
    auto& r = regions[id];
    out.push_back("Province " + to_string(id + 1) + "  Core " + to_string(r.core) + "%  Dev " +
                  to_string(r.development) + "/5");
    out.push_back("Control " + to_string(r.control) + "  Autonomy " + to_string(r.autonomy) + "%");
    out.push_back("Health " + to_string(r.health) + "  Comfort " + to_string(r.comfort) + "  Safety " +
                  to_string(r.safety));
    out.push_back("Population " + to_string(r.population) + " / " + to_string(r.capacity));
    out.push_back("Prosperity " + to_string(r.prosperity) + "  Influence " + to_string(r.influence));
    out.push_back("Charter " + to_string(r.charter) + "/3  Patrol " + to_string(r.patrol) + " mo");
    return out;
}
} // namespace globe
