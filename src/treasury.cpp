#include "treasury.hpp"
#include <algorithm>
namespace globe {
namespace {
using std::to_string;
constexpr std::string_view rates[]{"Low", "Normal", "High"};
constexpr std::string_view programs[]{"Health", "Public works", "Defence"};
constexpr int cost[]{4, 5, 6};
int percent(int amount) {
    return std::clamp(amount, 0, 100);
}
std::string change(int amount) {
    return (amount > 0 ? "+" : "") + to_string(amount);
}
int target(const Planet::Country& country) {
    return 260 + std::min(150, country.population / 1000) + 2 * std::min(50, country.trade);
}
// Commit one third of the excess each month. Amounts above the additional
// 60-gold emergency buffer are put to work immediately, even after windfalls.
int invest(int& gold, int reserve) {
    int excess = std::max(0, gold - reserve);
    int assigned = std::max((excess + 2) / 3, excess - 60);
    gold -= assigned;
    return assigned;
}
} // namespace
void Treasury::month(Planet& p, Society& society, Provinces& provinces, Strategy& strategy,
                     int startBalance) {
    event.clear();
    if (p.countries.empty() || society.states.empty())
        return;
    auto& home = p.countries[0];
    auto& people = society.states[0];
    auto& gold = home.gold;
    // Net change already includes laws, trade, provincial collections, court,
    // military operations and petitions. Tax only the domestic base.
    receipts = gold - startBalance;
    int base = 2 + home.trade / 3 + std::max(0, provinces.revenue);
    int delta = (tax - 1) * std::min(12, (base + 3) / 4);
    adjustment = std::clamp(delta, -gold, 1000000 - gold);
    gold += adjustment;

    int districts = int(std::count_if(provinces.regions.begin(), provinces.regions.end(),
                                      [](const auto& region) { return region.owner == 0; }));
    int due = 1 + districts / 4 + home.population / 30000 + home.trade / 6;
    // The civil service can scale back to preserve a recovery margin after
    // shortages. Discretionary programmes may still spend accumulated reserves.
    upkeep = std::min({due, gold, std::max(0, receipts + adjustment - 2)});
    gold -= upkeep;
    outlay = 0;
    bool shortfall = false;
    for (int i = 0; i < 3; ++i) {
        funded[i] = spending[i] && gold >= cost[i] + 40;
        if (funded[i]) {
            gold -= cost[i];
            outlay += cost[i];
        } else if (spending[i])
            shortfall = true;
    }
    reserve = target(home) + 60 * (strategy.enemy >= 0);
    investment = invest(gold, reserve);
    balance = gold;
    net = balance - startBalance;

    // Existing public capital wears down by 5% monthly. Each higher level
    // needs progressively more stock, so a rich economy has bounded returns.
    capital = std::min(2000, capital - (capital + 19) / 20 + investment);
    benefit = 0;
    while (benefit < 8 && 25 * (benefit + 1) * (benefit + 1) <= capital)
        ++benefit;
    administration += benefit;
    if (administration >= 12) {
        administration -= 12;
        provinces.power[0] = std::min(200, provinces.power[0] + 1);
    }
    int pressure = tax == 2 ? (people.unrest < 35 ? 4 : 1) : tax == 0 ? -2 : 0;
    people.unrest = percent(people.unrest + pressure - 2 * funded[0]);
    people.wellbeing = percent(people.wellbeing + benefit / 2 + 5 * funded[0] - 3 * (tax - 1));
    for (auto& region : provinces.regions) {
        if (region.owner != 0)
            continue;
        region.health = percent(region.health + 8 * funded[0]);
        region.comfort = percent(region.comfort + benefit + 4 * funded[0]);
        region.prosperity = percent(region.prosperity + benefit + 6 * funded[1] - 5 * (tax - 1));
        region.control = percent(region.control + 2 * funded[1] - (tax == 2));
        region.safety = percent(region.safety + 6 * funded[2]);
    }
    if (funded[1])
        provinces.power[1] = std::min(200, provinces.power[1] + 1);
    if (funded[2]) {
        provinces.power[2] = std::min(200, provinces.power[2] + 1);
        for (int i = 0; i < strategy.slots(); ++i) {
            auto& unit = strategy.formation(i);
            if (unit.strength)
                unit.organization = percent(unit.organization + 5);
        }
    }
    if (shortfall && !paused)
        event = "Low reserves suspended part of the budget";
    if (!shortfall && paused)
        event = "Budget fully funded";
    paused = shortfall;

    // Rival treasuries honour the same reserve curve. Local relief is paid
    // only out of their own surplus; no change to monthly pact payments.
    for (int i = 1; i < int(p.countries.size()); ++i) {
        auto& rival = p.countries[i];
        int relief = invest(rival.gold, target(rival) + 60 * (strategy.enemy == i));
        if (relief > 0 && i < int(society.states.size())) {
            auto& local = society.states[i];
            local.unrest = std::max(0, local.unrest - std::min(2, relief / 8));
            local.wellbeing = percent(local.wellbeing + std::min(5, relief / 4));
        }
    }
}
std::string Treasury::act(Planet& p, Society&, Provinces&, Strategy&, int index) {
    if (index < 0 || index >= actionCount || p.countries.empty())
        return "Invalid treasury order";
    if (index == 0) {
        tax = (tax + 1) % 3;
        event = std::string(rates[tax]) + " taxes from next month";
    } else {
        spending[index - 1] = !spending[index - 1];
        event = std::string(programs[index - 1]) +
                (spending[index - 1] ? " scheduled next month" : " removed from budget");
    }
    return {};
}
std::string Treasury::label(int index) const {
    if (index < 0 || index >= actionCount)
        return {};
    if (!index)
        return "Taxes to " + std::string(rates[(tax + 1) % 3]);
    return (spending[index - 1] ? "Cut " : "Fund ") + std::string(programs[index - 1]);
}
std::string_view Treasury::hint(int index) {
    constexpr std::string_view tips[] = {"Higher taxes raise unrest and reduce prosperity.",
                                         "4g/month. Better health and 2 less unrest.",
                                         "5g/month. More control, prosperity and +1 DIP.",
                                         "6g/month. More safety, +1 MIL and +5 organisation."};
    return index >= 0 && index < actionCount ? tips[index] : "";
}
std::vector<std::string> Treasury::lines() const {
    std::string services;
    for (int i = 0; i < 3; ++i) {
        if (i)
            services += "  ";
        services += std::string(programs[i]) + (spending[i] ? (funded[i] ? " on" : " due") : " off");
    }
    return {"Taxes " + std::string(rates[tax]) + "  Reserve target " + to_string(reserve) + "g",
            "Before budget " + change(receipts) + "g  Tax " + change(adjustment) + "g",
            "Upkeep " + to_string(upkeep) + "g  Programmes " + to_string(outlay) + "g",
            "Invested " + to_string(investment) + "g  ADM progress " + to_string(administration) + "/12",
            "Public capital " + to_string(capital) + "  Prosperity +" + to_string(benefit),
            "Monthly net " + change(net) + "g  Closing " + to_string(balance) + "g",
            services};
}
} // namespace globe
