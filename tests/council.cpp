#include "net/match.hpp"
#include <iostream>
#include <stdexcept>
using namespace globe;
namespace {
void require(bool ok, const char* why) {
    if (!ok)
        throw std::runtime_error(why);
}
template <class F> void reject(F operation) {
    try {
        operation();
    } catch (const std::exception&) {
        return;
    }
    throw std::runtime_error("Accepted invalid record");
}
void play(Match& m, int code = Match::pass) {
    require(m.submit(m.active(), m.revision(), code), "Rejected legal order");
}
void maritime() {
    Match host(3), client(3);
    play(host, 20);
    play(host, 145);
    play(host);
    play(host, 15);
    play(host);
    require(host.encode() == "3 5 20 145 -1 15 -1" && host.view(0).year == 1501 && host.active() == 1,
            "Maritime wire format or initiative changed");
    require(client.update(host.encode()) && client.view(1).pact(0, 1) && !client.update(host.encode()),
            "Maritime incremental replay");
    Match all(63);
    while (all.active() >= 0)
        play(all);
    require(all.revision() == 306 && Match::decode(all.encode()).view(0).over, "Maritime end date");
}
void same(const Match& a, const Match& b) {
    const auto& x = a.world();
    const auto& y = b.world();
    require(a.encode() == b.encode() && a.waitingMask() == b.waitingMask() && a.active() == b.active() &&
                x.planet.ticks == y.planet.ticks && x.planet.cells == y.planet.cells &&
                x.planet.routes == y.planet.routes && x.planet.countries == y.planet.countries &&
                x.strategy == y.strategy && x.dynasty == y.dynasty && x.provinces == y.provinces &&
                x.society == y.society && x.academy == y.academy && x.petition == y.petition &&
                x.treasury == y.treasury && x.chronicle == y.chronicle && x.selected == y.selected &&
                x.moves.size() == y.moves.size(),
            "Replica diverged");
    for (int i = 0; i < 6; ++i)
        require(a.actionsLeft(i) == b.actionsLeft(i), "Allowance divergence");
}
void council() {
    Match host(34, 1936);
    require(host.cooperative() && host.opening() == 1936 && host.active() == 1 && host.living() == 34 &&
                host.world().planet.countries[0].name == "Aster" && !host.world().earth,
            "Wrong government");
    auto client = Match::decode(host.encode());
    int home = host.world().selected;
    int recruit = Match::order(8, home);
    int target = host.world().planet.countries[1].capital;
    require(!host.submit(5, 0, recruit) && !host.submit(1, 1, recruit) &&
                !host.submit(1, 0, Match::order(8, target)) && !host.submit(1, 0, Match::order(7, target)) &&
                !host.submit(1, 0, Match::order(8, Planet::size)) && !host.submit(1, 0, 2147483647),
            "Wrong actor, revision, or invalid order");
    same(host, client);
    play(host, recruit);
    require(host.active() == 5 && host.actionsLeft(1) == 1 && host.world().strategy.strength() == 24,
            "Handoff");
    require(client.update(host.encode()), "Single order missing");
    same(host, client);
    play(host, Match::order(9, home));
    play(host, Match::order(63, home));
    require(host.actionsLeft(1) == 0 && host.active() == 5, "Action limit");
    play(host);
    require(host.waitingMask() == 2 && !host.world().planet.ticks && !host.submit(1, 4, recruit),
            "Pass advanced early or allowance bypassed");
    play(host);
    require(host.world().planet.ticks == Planet::month && host.active() == 5 && host.waitingMask() == 34 &&
                host.actionsLeft(1) == 2 && host.actionsLeft(5) == 2,
            "Monthly rotation");
    require(client.update(host.encode()), "Multiple orders missing");
    same(host, client);
    std::string prefix = host.encode().substr(std::string("C1 1936 34 5").size());
    reject([&] { client.update("C1 1936 34 6" + prefix + " " + std::to_string(Match::order(8, target))); });
    same(host, client);
    reject([&] { client.update("C1 1936 34 8" + prefix + " -1 -1 2147483647"); });
    reject([&] { client.update("C1 1936 34 5 -1 -1 -1 -1 -1"); });
    reject([&] { client.update("C1 1936 34 0"); });
    reject([&] { client.update("C1 1444 34 5" + prefix); });
    reject([&] { client.update("C1 1936 33 5" + prefix); });
    same(host, client);
    play(host, Match::order(140, home));
    play(host, Match::order(143, home));
    require(host.world().treasury.tax == 2 && host.world().treasury.spending[2], "Budget changes");
    for (int i = 0; i < 24; ++i)
        play(host);
    require(client.update(host.encode()) && !client.update(host.encode()), "Catch-up");
    same(host, client);
    auto restored = Match::decode(host.encode());
    same(host, restored);
    play(host);
    play(restored);
    same(host, restored);
}
void validation() {
    for (auto invalid :
         {"", "3 0 ", "3  0", "03 0", "3 +0", "3 -0", "3 0\n", "3 0 extra", "3 919", "3 1 -01", "C1 0 3 0",
          "C1 1937 3 0", "C1 1444 1 0", "C1 1836 64 0", "C1 1444 3 32001", "C1 1836 3 1"})
        reject([&] { Match::decode(invalid); });
    for (int year : {1444, 1836, 1936}) {
        Match m(63, year);
        for (int i = 0; i < 6; ++i) {
            require(m.active() == i && !m.world().planet.ticks, "Six seats");
            play(m);
        }
        require(m.active() == 1 && m.world().planet.ticks == Planet::month && m.world().year() == year,
                "Six votes");
    }
}
} // namespace
int main() {
    maritime();
    validation();
    council();
    std::cout << "Maritime and council journals, votes, orders, rollback and catch-up passed\n";
}
