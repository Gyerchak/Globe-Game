#pragma once
#include "dynasty.hpp"
#include "society.hpp"
#include "strategy.hpp"

namespace globe {
struct Dispatch {
    std::string title, description, event;
    std::array<std::string, 2> options, hints;
    int remaining = 0;

    void month(Planet&, Dynasty&, Society&, Strategy&);
    std::string act(Planet&, Dynasty&, Society&, Strategy&, int index);
    bool operator==(const Dispatch&) const = default;

  private:
    struct Effect {
        int gold, crown = 0, unrest = 0, knowledge = 0, materiel = 0;
        std::string hint() const;
        bool operator==(const Effect&) const = default;
    };
    std::array<Effect, 2> effects{};
    std::uint32_t sequence = 0;
    int untilNext = 5;
};
} // namespace globe
