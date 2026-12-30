#include "strategy.hpp"
#include <iostream>
#include <stdexcept>
namespace {
using namespace globe;
using C = Strategy::Command;
int tile(int x) {
    return Planet::index(x, 100);
}
void check(bool ok, const char* message) {
    if (!ok)
        throw std::runtime_error(message);
}
struct Front {
    Planet p{1, 0, std::vector<std::uint8_t>(Planet::size)};
    Strategy s;
    Front() {
        p.countries = {{"Lark", tile(0), 1000}, {"Moth", tile(52), 1000}};
        for (int x = 0; x <= 52; ++x) {
            auto& c = p.cells[tile(x)];
            c.biome = Planet::Biome::Grassland;
            c.weather = Planet::Weather::Clear;
            c.owner = x < 29 ? 0 : 1;
            c.settled = c.road = true;
            c.population = 500;
            c.region = x;
            p.centers.push_back(tile(x));
        }
        p.totals();
        s.grand = s.active = true;
        s.era = s.inventions = 2;
        s.materiel = 24;
        s.works = 2;
    }
    void order(C cmd, int x = 0) {
        auto error = s.act(p, cmd, tile(x));
        if (!error.empty())
            throw std::runtime_error(error);
    }
    void tick(int months = 1) {
        // Freeze terrain, trade and weather. Advance the strategy subsystem only.
        for (int i = 0; i < months; ++i)
            s.month(p);
    }
    void recruit(int x) {
        for (int i = 0; i < 3; ++i)
            order(C::Recruit, x);
    }
};
void intercept() {
    Front f;
    f.recruit(0);
    f.order(C::Next);
    f.recruit(15);
    f.order(C::Next);
    f.recruit(28);
    f.order(C::Entrench);
    f.order(C::War, 52);
    f.tick();
    check(f.s.rival.cell == tile(36) && f.s.wings[1].digging == 10, "First approach");
    f.tick();
    check(!f.s.rival.strength && f.s.score == 15 && f.s.wings[1].strength == 62 && f.s.army.strength == 72 &&
              f.s.wings[0].strength == 72,
          "Skipped flank interception");
}
void campaign() {
    Front f;
    f.recruit(0);
    f.order(C::Next);
    f.recruit(0);
    f.order(C::Next);
    f.recruit(15);
    f.order(C::Refit);
    f.order(C::Refit);
    f.order(C::War, 52);
    check(!f.s.act(f.p, C::Reparations, tile(44)).empty(), "Premature tribute");
    f.order(C::Plan, 44);
    check(!f.s.act(f.p, C::Execute, tile(44)).empty(), "Instant planning");
    f.tick();
    check(f.s.wings[1].planning == 25, "No planning");
    f.order(C::Execute);
    f.tick();
    check(f.s.score == 18 && f.s.wings[1].assault && !f.s.rival.strength, "Assault missed battle");
    check(!f.s.act(f.p, C::Concession, tile(44)).empty(), "Premature trade rights");
    check(!f.s.act(f.p, C::Annex, tile(35)).empty(), "Marching army annexed");
    f.tick();
    check(f.s.wings[1].cell == tile(44) && f.s.score == 21 && !f.s.wings[1].assault &&
              f.s.wings[1].target == -1 && !f.s.wings[1].planning,
          "Plan never completed");
    auto payments = f;
    auto trade = f;
    f.order(C::Annex, 44);
    check(f.p.cells[tile(44)].owner == 0 && f.p.cells[tile(52)].owner == 1 && f.s.truce == 12 &&
              f.s.enemy < 0 && !f.s.score,
          "Wrong region annexed");
    check(!f.s.act(f.p, C::War, tile(52)).empty(), "Ignored truce");
    payments.order(C::Reparations);
    auto& debtor = payments.p.countries[1];
    int cash = debtor.gold;
    payments.tick(25);
    check(debtor.gold == cash - 72 && payments.s.debtor == -1 && !payments.s.reparations,
          "Tribute did not pay exactly 24 installments");
    trade.order(C::Concession);
    check(trade.s.pact == 1 && trade.s.enemy < 0 && !trade.s.score && trade.s.truce == 12, "Trade rights");
    trade.tick(12);
    check(!trade.s.act(trade.p, C::War, tile(52)).empty(), "Pact bypass");
    trade.order(C::Pact, 52);
    trade.order(C::War, 52);
}
void legacy() {
    Front f;
    f.s = {};
    for (int i = int(C::Next); i < int(C::Count); ++i)
        check(!f.s.act(f.p, C(i), tile(0)).empty(), "Legacy campaign accepted modern order");
    check(f.s == Strategy{}, "Legacy campaign activated");
}
void supplies() {
    Front f;
    f.recruit(0);
    auto& cell = f.p.cells[tile(0)];
    cell.owner = -1;
    cell.road = false;
    f.tick();
    check(f.s.army.supply == 67, "Unclaimed tile received pact logistics");
    f.s.pact = 1;
    cell.owner = 1;
    f.tick();
    check(f.s.army.supply == 82, "Pact did not improve logistics");
}
void forecast() {
    Front f;
    f.recruit(0);
    f.s.army.model = 2;
    f.s.materiel = 1;
    f.s.works = 0;
    f.s.foodPrice = 130;
    f.s.discontent = 15;
    auto& place = f.p.cells[tile(0)];
    int expected = f.s.supplyProfile(f.s.army, false).at(place);
    check(expected == 61, "Price, road or equipment penalty incorrect");
    auto moving = f.s.supplyProfile(f.s.army, true);
    check(moving.at(place) == 37, "March demand missing");
    f.tick();
    check(f.s.army.supply == expected && f.s.materiel == 0, "Supply forecast differs from actual issues");
    check(moving.at(f.p.cells[tile(29)]) == 6, "Foreign supply penalty");
}
void occupation() {
    Front f;
    f.recruit(28);
    f.order(C::Next);
    f.recruit(28);
    f.order(C::War, 52);
    f.order(C::March, 29);
    f.order(C::Next);
    f.order(C::Next);
    f.order(C::March, 29);
    f.tick();
    check(f.s.score == 3, "Same tile scored twice");
}
} // namespace
int main() {
    legacy();
    forecast();
    intercept();
    campaign();
    std::cout << "Legacy, interception, plan, annex, tribute, concession passed\n";
    int failures = 0;
    for (auto test : {supplies, occupation}) {
        try {
            test();
        } catch (const std::runtime_error& error) {
            std::cerr << error.what() << '\n';
            ++failures;
        }
    }
    return failures;
}
