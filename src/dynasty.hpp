#pragma once
#include "planet.hpp"
#include <array>

namespace globe {
struct Dynasty {
    struct Person {
        std::string name;
        int age = 0;
        // Two copies per locus. Stewardship, diplomacy, martial, complexion, hair, eyes, jaw, curls.
        std::array<std::array<std::uint8_t, 2>, 8> genes{};
        std::array<int, 3> lessons{};
        int expression(int locus) const { return genes[locus][0] + genes[locus][1]; }
        int skill(int field) const;
        std::string_view trait() const;
        bool operator==(const Person&) const = default;
    };
    struct Effects {
        int income, support, command;
    };
    struct Court {
        std::string house;
        Person ruler, spouse, heir, alternate, partner;
        int generation = 1, ally = -1, legitimacy = 70;
        int focus = 0, marriageYears = 0, retirement = 0;
        std::string_view focusName() const;
        Effects effects() const;
        bool operator==(const Court&) const = default;
    };
    std::vector<Court> courts;
    std::string event;
    static constexpr int count = 4;
    static std::string_view name(int index);
    static int cost(int index);
    void initialise(Planet&);
    void month(Planet&);
    std::string reason(const Planet&, int index, int country) const;
    std::string act(Planet&, int index, int country);
    bool operator==(const Dynasty&) const = default;

  private:
    std::uint32_t state = 0;
    int months = 0;
    int draw(int n);
    Person founder(int age);
    Person child(const Person&, const Person&, int age);
    void successors(Court&, int age);
};
} // namespace globe
