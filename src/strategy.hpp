#pragma once
#include "planet.hpp"

namespace globe {
struct Strategy {
    enum class Command { Recruit, Train, March, Research, Pact, War, Peace, Annex };
    struct Army {
        int cell = -1, strength = 0, training = 0;
        std::vector<int> path; // untraveled cells, destination last
        bool operator==(const Army&) const = default;
    };
    Army army, rival;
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
    void peace(Planet&, bool annex);
};
} // namespace globe
