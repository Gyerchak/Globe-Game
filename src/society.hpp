#pragma once
#include "planet.hpp"
#include <array>

namespace globe {
struct Society {
    static constexpr int actionCount = 9;
    struct State {
        // Farmers, artisans, traders, teachers. Clout sums to 100.
        std::array<int, 4> jobs{}, clout{}, approval{};
        std::array<bool, 4> cabinet{true, true, false, false};
        std::array<bool, 4> laws{}; // Farm aid, excise, open borders, public schools
        int wellbeing = 50, legitimacy = 50, grainPrice = 100, toolsPrice = 100, unrest = 0;
        int arrivals = 0, departures = 0, revenue = 0, bill = -1, progress = 0, support = 0;
        int grant = -1, months = 0, votes = 0;
        bool operator==(const State&) const = default;
    };
    struct Movement {
        int from, to, count;
        bool international;
        bool operator==(const Movement&) const = default;
    };
    // Only the latest monthly transfers, replayed from the unmodified rules.
    std::vector<Movement> movement;
    std::vector<State> states;
    std::string event;
    void initialise(Planet&);
    void month(Planet&, int pact = -1, int enemy = -1);
    std::string act(Planet&, int index, int cell);
    std::string label(int index) const;
    static std::string_view hint(int index);
    std::vector<std::string> lines() const;
    bool operator==(const Society&) const = default;

  private:
    void assess(Planet&, bool advance, int pact, int enemy);
};
} // namespace globe
