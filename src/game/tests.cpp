#ifdef NDEBUG
#undef NDEBUG
#endif
#include "game.hpp"
#include <algorithm>
#include <cassert>
#include <fstream>
#include <iostream>
#include <set>
using namespace globe;
static void campaign(int f) {
    Game game(f);
    while (!game.over) {
        for (int k = 0; k < 2; ++k) {
            int best = 0, p = -1;
            Order choice = Order::Fleet;
            for (int i = 0; i < int(game.ports.size()); ++i)
                for (auto& o : game.orders(i)) {
                    if (!o.enabled)
                        continue;
                    int value = 0;
                    switch (o.id) {
                    case Order::Settle:
                        value = 100 - std::stoi(o.cost) / 5;
                        if (std::ranges::none_of(game.ports, [&](auto& t) {
                                return t.owner == f && t.good == game.ports[i].good;
                            }))
                            value += 10;
                        break;
                    case Order::Market:
                        value = 38 - game.ports[i].market;
                        if (game.year < 1515 && (k == 0 || game.year > 1508))
                            value = 110 - game.ports[i].market;
                        break;
                    case Order::Fort:
                        value = 20 - game.ports[i].fort;
                        break;
                    case Order::Research:
                        if (game.count(f) > 2)
                            value = 97;
                        break;
                    case Order::Pact:
                        if (game.year < 1512)
                            value = 102;
                        break;
                    case Order::Fleet:
                        if (game.nations[f].fleet < 8 && game.year >= 1512)
                            value = 50;
                        break;
                    case Order::Attack:
                        value = 105;
                        break;
                    default:
                        break;
                    }
                    if (value > best) {
                        best = value;
                        p = i;
                        choice = o.id;
                    }
                }
            if (!best)
                break;
            bool ok = game.act(p, choice);
            assert(ok);
        }
        game.endTurn();
    }
    assert(game.winner == f && game.score(f) >= Game::goal);
    std::cout << f << " year " << game.year << " winner " << game.winner << " score " << game.score(f)
              << " ports " << game.count(f) << "\n";
}
static void world() {
    Game g;
    std::set<std::pair<int, int>> pairs;
    int n = int(g.ports.size());
    assert(n == 99);
    for (auto l : g.links) {
        assert(l.a >= 0 && l.a < n && l.b >= 0 && l.b < n && l.a != l.b && l.tech >= 0 && l.tech <= 3);
        assert(pairs.insert(std::minmax(l.a, l.b)).second);
    }
    std::set<int> seen{0};
    for (int k = 0; k < n; ++k)
        for (auto l : g.links) {
            if (seen.contains(l.a))
                seen.insert(l.b);
            if (seen.contains(l.b))
                seen.insert(l.a);
        }
    assert(int(seen.size()) == n);
    for (int i : seen) {
        const auto& p = g.ports[i];
        assert(!p.good.empty() && p.lon >= -180 && p.lon < 180 && p.lat >= -90 && p.lat <= 90);
    }
    assert(!g.reachable(-1) && !g.reachable(n) && !g.reachable(80));
    assert(g.reachable(1) && !g.act(80, Order::Settle));
    assert(g.act(1, Order::Settle) && g.act(0, Order::Market));
    assert(!g.act(0, Order::Fleet) && g.nations[0].gold == 38 && g.income(0) == 13);
    g.endTurn();
    assert(g.nations[0].gold == 51 && g.year == 1501);
    Game l(1);
    assert(!l.reachable(98) && l.act(-1, Order::Research) && l.reachable(98));
}
static void contracts() {
    Game g;
    auto first = g.contract(0);
    assert(first.supplied && !first.matched && first.due == 1503);
    assert(g.act(1, Order::Settle) && g.contract(0).ready());
    for (int i = 0; i < 3; i++)
        g.endTurn();
    int before = g.nations[0].gold + g.income(0);
    g.endTurn();
    assert(g.nations[0].gold == before + 20 && g.contract(0).due == 1507);
    Game partner;
    partner.ports[1].owner = 1;
    assert(partner.act(1, Order::Pact) && partner.contract(0).ready());
    assert(partner.act(1, Order::Break) && !partner.contract(0).ready());
}
static void editedWorld() {
    Game g;
    g.links = {{31, 32, 0}, {1, 2, 1}};
    g.ports[31].owner = 1;
    g.ports[1].owner = g.human;
    assert(!g.reachable(2));
    assert(g.act(-1, Order::Research) && g.reachable(2));
    g.ports[1].owner = -1;
    assert(!g.reachable(2));
    g.endTurn();
    assert(g.ports[32].owner == 1);
}
static void combat() {
    Game g;
    g.ports[1].owner = 1;
    g.ports[1].fort = 1;
    g.nations[0].gold = 500;
    assert(!g.act(1, Order::Attack)); // power equals defense
    assert(g.act(0, Order::Fleet) && g.act(1, Order::Pact));
    assert(g.pact(1, 0) && g.income(0) == 12);
    g.endTurn();
    assert(!g.act(1, Order::Attack) && g.act(1, Order::Break) && !g.act(1, Order::Attack));
    g.endTurn();
    assert(g.act(1, Order::Attack) && g.ports[1].owner == 0 && g.nations[0].fleet == 3);
    Game loss;
    loss.ports[0].owner = 1;
    loss.endTurn();
    assert(loss.over && loss.winner != 0);
    Game deadline;
    deadline.year = Game::lastYear;
    deadline.endTurn();
    assert(deadline.over && deadline.winner >= 0 && deadline.actions == 0);
}
static void saves(const std::filesystem::path& path) {
    Game a(3), b;
    assert(a.act(48, Order::Market));
    for (int k = 0; k < 8; ++k)
        a.endTurn();
    assert(a.act(0, Order::Pact));
    assert(a.save(path) && b.load(path));
    assert(b.actions == 1 && b.human == 3 && b.log == a.log && b.pact(0, 3));
    while (!a.over) {
        a.endTurn();
        b.endTurn();
        assert(a.log == b.log && a.winner == b.winner && a.year == b.year);
        for (int i = 0; i < 6; ++i)
            assert(a.score(i) == b.score(i) && a.nations[i].gold == b.nations[i].gold);
    }
    assert(a.winner != 3 && a.save(path) && b.load(path) && b.over && b.winner == a.winner);
    for (auto text :
         {"", "GLOBE1 0 1\n-1\n", "GLOBE1 -1 0\n", "GLOBE1 0 2\n9999999\n", "GLOBE1 0 1\n1\n42\n"}) {
        std::ofstream(path) << text;
        assert(!b.load(path) && b.over && b.winner == a.winner);
    }
}
int main(int argc, char** argv) {
    if (argc != 2) {
        std::cerr << "Pass a scratch directory for save tests.\n";
        return 2;
    }
    world();
    editedWorld();
    combat();
    contracts();
    saves(std::filesystem::path(argv[1]) / "campaign-test.sav");
    for (int f = 0; f < 6; f++)
        campaign(f);
}
