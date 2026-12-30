#pragma once
#include "provinces.hpp"
#include "society.hpp"
#include "strategy.hpp"

namespace globe {
struct Academy {
    static constexpr int actionCount = 3;
    std::array<int, 3> level{};
    int project = -1, progress = 0;
    std::string event;
    void initialise(int year);
    std::string act(Planet&, Strategy&, Provinces&, int choice, int year);
    void month(Planet&, Strategy&, Society&, Provinces&, int year);
    std::string label(int choice) const;
    std::string hint(int choice) const;
    std::vector<std::string> lines(const Planet&, const Strategy&, const Provinces&, int year) const;
    bool operator==(const Academy&) const = default;
};
} // namespace globe
