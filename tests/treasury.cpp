#include "treasury.hpp"
#include <cassert>
#include <iostream>

using namespace globe;
int main() {
    Planet p(417);
    Society society;
    Provinces provinces;
    Strategy army;
    society.initialise(p);
    provinces.initialise(p);
    Treasury t;
    assert(!t.act(p, society, provinces, army, -1).empty());
    assert(!t.act(p, society, provinces, army, 4).empty());
    for (int i = 0; i < 4; ++i)
        assert(!t.label(i).empty() && !t.hint(i).empty());
    auto& home = p.countries[0];
    auto& district = provinces.regions[p.cells[home.capital].region];
    auto& people = society.states[0];
    home.trade = 30;
    home.population = 60000;
    auto settle = [&](int opening, int after) {
        home.gold = after;
        t.month(p, society, provinces, army, opening);
        assert(t.receipts + t.adjustment - t.upkeep - t.outlay - t.investment == t.net);
        assert(t.balance == home.gold && home.gold == opening + t.net);
    };
    people.unrest = 10;
    district.prosperity = 50;
    settle(100, 120);
    int baseline = home.gold;
    assert(baseline > 100 && baseline < 120);
    assert(t.act(p, society, provinces, army, 0).empty());
    settle(100, 120);
    assert(t.tax == 2 && home.gold > baseline && people.unrest > 10 && district.prosperity < 50);
    assert(t.act(p, society, provinces, army, 0).empty());
    int unrest = people.unrest;
    settle(100, 120);
    assert(t.tax == 0 && home.gold < baseline && people.unrest < unrest && district.prosperity == 50);
    for (int i = 0; i < 4; ++i)
        assert(t.act(p, society, provinces, army, i).empty());
    assert(t.tax == 1);
    army.army.strength = 24;
    army.army.organization = 55;
    int health = district.health;
    auto points = provinces.power;
    settle(100, 120);
    assert(t.outlay == 15 && home.gold == baseline - 15 && district.health > health);
    assert(army.army.organization == 60 && provinces.power[1] == points[1] + 1 &&
           provinces.power[2] == points[2] + 1);
    settle(40, 40);
    assert(t.paused && !t.event.empty() && t.outlay == 0 && t.balance == 40);
    settle(0, 0);
    assert(t.paused && t.outlay == 0 && !t.balance);
    p.countries[1].gold = 1000000;
    settle(500, 1000000);
    assert(t.investment > 0 && !t.paused && t.benefit == 8 && home.gold <= 630 && p.countries[1].gold <= 630);
    int previous = t.capital;
    settle(200, 220);
    assert(t.capital < previous && provinces.power[0] > points[0]);
    assert(t.lines().size() == 7);
    std::cout << "Treasury tests passed\n";
}
