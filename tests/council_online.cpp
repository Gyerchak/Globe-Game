#include "net/online.hpp"
#include <chrono>
#include <iostream>
#include <stdexcept>
#include <thread>

namespace {
using namespace globe;
using namespace globe::net;
using namespace std::chrono_literals;
constexpr auto loopback = "127.0.0.1";
void check(bool pass, const char* message) {
    if (!pass)
        throw std::runtime_error(message);
}

void exercise(const Path& root, int count, int year, std::string url = {}) {
    std::unique_ptr<Host> host;
    if (url.empty()) {
        host = std::make_unique<Host>(loopback, 0, root / "room", year);
        url = host->invite(loopback);
    }
    check(destination(url).starts_with("127.0.0.1:"), "Tests require a loopback invite");
    std::vector<std::unique_ptr<Client>> clients(count);
    auto until = [&](auto done, const char* message) {
        auto limit = std::chrono::steady_clock::now() + 12s;
        while (!done()) {
            if (host)
                host->poll();
            for (auto& c : clients)
                if (c)
                    c->poll();
            if (std::chrono::steady_clock::now() >= limit)
                throw std::runtime_error(message);
            std::this_thread::sleep_for(2ms);
        }
    };
    auto connect = [&](int seat, int preferred) {
        auto& user = clients[seat];
        user = std::make_unique<Client>(url, preferred, root / std::to_string(seat));
        until([&] { return user->connected; }, "Council connection timed out");
        if (!year)
            year = user->opening;
        check((year == 1444 || year == 1836 || year == 1936) && user->opening == year && user->seat == seat,
              "Lobby reported wrong campaign or seat");
    };
    unsigned full = (1u << count) - 1;
    auto synced = [&](int revision) {
        until(
            [&] {
                for (auto& c : clients)
                    if (!c || c->present != full || !c->match || c->match->revision() != revision)
                        return false;
                return true;
            },
            "Council revision did not reach every player");
        const auto& first = *clients[0]->match;
        auto journal = first.encode();
        check(first.cooperative() && first.opening() == year && first.mask() == full, "Council mode changed");
        for (auto& c : clients) {
            const auto& world = c->match->world();
            check(c->match->encode() == journal && world.planet.ticks == first.world().planet.ticks &&
                      world.planet.countries == first.world().planet.countries &&
                      world.strategy == first.world().strategy && world.treasury == first.world().treasury,
                  "Replicas disagree");
        }
    };
    for (int i = 0; i < count; ++i)
        connect(i, i);
    clients[0]->setReady(true);
    until([&] { return clients[0]->present == full && clients[0]->ready == 1; }, "Readiness missing");
    check(!clients[0]->match, "Started before unanimous readiness");
    for (int i = 1; i < count; ++i)
        clients[i]->setReady(true);
    synced(0);

    auto play = [&](int seat, int code) {
        auto& user = *clients[seat];
        int before = user.match->revision();
        check(user.mayAct() && user.submit(code) && !user.submit(code), "Wrong turn or duplicate submission");
        synced(before + 1);
    };
    auto& leader = *clients[0];
    const int capital = leader.match->world().selected;
    const int recruit = Match::order(8, capital);
    check(!clients[1]->submit(recruit), "Wrong actor was allowed to issue orders");
    auto old = *leader.match;
    play(0, recruit);
    play(1, Match::order(9, capital));
    check(leader.match->world().strategy.army.strength == 24 &&
              leader.match->world().strategy.army.training == 1,
          "Second seat did not train first seat's recruits");
    for (int i = 2; i < count; ++i)
        play(i, Match::pass);

    // Reproduce a delayed request by sending the first seat's old revision
    // through its real connection. Restore the live replica before polling.
    check(leader.mayAct() && old.active() == leader.seat, "Wrong seat for stale revision test");
    std::swap(*leader.match, old);
    bool sent = leader.submit(recruit);
    std::swap(*leader.match, old);
    check(sent, "Stale request was never sent");
    until([&] { return leader.mayAct() && leader.status.starts_with("Order refused"); },
          "Host failed to reject stale order");
    synced(count);
    play(0, Match::pass);
    check(leader.match->waitingMask() == 2 && leader.match->world().planet.ticks == 0,
          "Month advanced before the final vote");
    play(1, Match::pass);
    check(clients[1]->mayAct() && leader.match->waitingMask() == full &&
              leader.match->world().planet.ticks == Planet::month,
          "Vote failed to advance exactly one month");
    auto saved = leader.match->encode();
    clients[1].reset();
    until([&] { return !(leader.present & 2); }, "Departure was not broadcast");
    connect(1, 0);
    synced(count + 2);
    check(clients[1]->mayAct() && clients[1]->match->encode() == saved,
          "Profile lost its turn during rejoin");

    if (host && count == 2) {
        clients.clear();
        host.reset();
        host = std::make_unique<Host>(loopback, 0, root / "room");
        url = host->invite(loopback);
        clients.resize(count);
        connect(1, 0);
        connect(0, 1);
        synced(count + 2);
        check(clients[1]->mayAct() && clients[1]->match->encode() == saved,
              "Host restart lost campaign or votes");
    }
    play(1, Match::order(140, capital));
    check(clients[0]->match->world().treasury.tax == 2, "Rejoined seat could not change taxes");
}
} // namespace
int main(int argc, char** argv) {
    try {
        check(argc == 2 || argc == 3, "Supply a test directory and optional dedicated invite file");
        auto root =
            Path(argv[1]) /
            ("council-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
        if (argc == 3)
            exercise(root, 2, 0, readInvite(argv[2]));
        else
            for (int count = 2; count <= 6; ++count)
                exercise(root / std::to_string(count), count, count == 3 ? 1444 : count == 4 ? 1836 : 1936);
        std::cout << (argc == 3 ? "Dedicated council passed\n" : "Councils of 2-6 and host restart passed\n");
    } catch (const std::exception& e) {
        std::cerr << "Council test failed: " << e.what() << '\n';
        return 1;
    }
}
