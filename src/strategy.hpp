#pragma once
#include "planet.hpp"
#include <array>
#include <algorithm>

namespace globe {
struct Strategy {
    enum class Command {
        Recruit,
        Train,
        March,
        Research,
        Pact,
        War,
        Peace,
        Annex,
        Next,
        Refit,
        Plan,
        Execute,
        Works,
        Doctrine,
        Entrench,
        StandDown,
        Reparations,
        Concession,
        Count
    };
    struct Army {
        int cell = -1, strength = 0, training = 0;
        int model = 0, organization = 75, supply = 100, digging = 0;
        int target = -1, planning = 0;
        bool assault = false, fortify = false;
        std::vector<int> path; // untraveled cells, destination last
        bool operator==(const Army&) const = default;
    };
    Army army, rival;
    std::array<Army, 2> wings{};
    // Only the new campaign enables the extra orders. Old journal paths remain stable.
    bool grand = false;
    int era = 0, selectedForce = 0, works = 0, materiel = 0, doctrine = 0, output = 0;
    int foodPrice = 100, toolsPrice = 100, commandBonus = 0, ally = -1, discontent = 0;
    int reparations = 0, debtor = -1;
    struct SupplyProfile {
        int pact = -1, ally = -1, penalty = 0;
        int at(const Planet::Cell& here) const {
            bool partner = here.owner > 0 && (here.owner == pact || here.owner == ally);
            int base = here.owner == 0 ? 98 : partner ? 82 : 67;
            return std::clamp(base + 12 * here.road + 15 * here.market - 10 * !here.land() - penalty, 0, 100);
        }
        bool operator==(const SupplyProfile&) const = default;
    };
    static int equipmentNeed(const Army& unit, bool marching) {
        return unit.model * (1 + marching + unit.strength / 50);
    }
    SupplyProfile supplyProfile(const Army& unit, bool marching) const {
        int missing = std::max(0, equipmentNeed(unit, marching) - materiel);
        return {pact, ally, 12 * missing + std::max(0, foodPrice - 100) / 3 + discontent / 5};
    }
    const Army& formation(int i) const { return i == 0 ? army : wings[i - 1]; }
    Army& formation(int i) { return i == 0 ? army : wings[i - 1]; }
    int slots() const { return grand ? 1 + era : 1; }
    int strength() const { return army.strength + wings[0].strength + wings[1].strength; }
    static std::string_view modelName(int);
    std::string_view doctrineName() const;
    bool active = false;
    int pact = -1, enemy = -1, score = 0, truce = 0;
    int research = 0, inventions = 0;
    bool studying = false;
    std::string event;
    static std::string_view name(Command);
    std::string_view invention() const;
    int cost(Command) const;
    std::string reason(const Planet&, Command, int selected) const;
    std::string act(Planet&, Command, int selected);
    void month(Planet&);
    bool operator==(const Strategy&) const = default;

  private:
    int warMonths = 0;
    void operations(Planet&);
    void peace(Planet&, bool annex);
};
} // namespace globe
