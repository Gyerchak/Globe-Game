#pragma once
#include "planet.hpp"
#include <array>
namespace globe {
struct Provinces {
    static constexpr int actionCount = 6;
    struct Region {
        int owner = -1, control = 0, autonomy = 0, core = 0;
        int health = 0, comfort = 0, prosperity = 0, capacity = 0, safety = 0, influence = 0;
        int development = 0, patrol = 0, charter = 0, population = 0;
        bool operator==(const Region&) const = default;
    };
    std::vector<Region> regions;
    std::array<int, 3> power{48, 40, 36}, gain{3, 2, 2};
    int overextension = 0, revenue = 0;
    std::string event;
    void initialise(Planet&);
    void sync(Planet&);
    void month(Planet&, int legitimacy, int pact, int enemy);
    std::string act(Planet&, int index, int cell);
    static std::string_view label(int index);
    static std::string_view hint(int index);
    std::vector<std::string> lines(const Planet&, int cell) const;
    bool operator==(const Provinces&) const = default;

  private:
    // Region membership is fixed, even when the capital or borders move.
    std::vector<std::vector<int>> members;
    bool war = false;
    void survey(const Planet&, int id);
    void burden();
};
} // namespace globe
