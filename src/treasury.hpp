#pragma once
#include "provinces.hpp"
#include "society.hpp"
#include "strategy.hpp"

namespace globe {
struct Treasury {
    static constexpr int actionCount = 4;
    int tax = 1;                    // Low, normal, high
    std::array<bool, 3> spending{}; // Health, infrastructure, defence
    int balance = 0, upkeep = 0, investment = 0, reserve = 260, net = 0;
    int receipts = 0, adjustment = 0, outlay = 0, capital = 0, benefit = 0;
    int administration = 0;
    std::array<bool, 3> funded{};
    bool paused = false;
    std::string event;
    void month(Planet&, Society&, Provinces&, Strategy&, int startBalance);
    std::string act(Planet&, Society&, Provinces&, Strategy&, int index);
    std::string label(int index) const;
    static std::string_view hint(int index);
    std::vector<std::string> lines() const;
    bool operator==(const Treasury&) const = default;
};
} // namespace globe
