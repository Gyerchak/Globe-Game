#include "../src/net/online.hpp"
#include <iostream>
#include <chrono>
#include <stdexcept>
#include <thread>
#include <fstream>
#include <algorithm>
#include <sys/stat.h>
using namespace globe;
using namespace globe::net;
using namespace std::chrono_literals;
void require(bool result, const char* why) {
    if (!result)
        throw std::runtime_error(why);
}
void rules() {
    Match m(3);
    require(!m.submit(1, 0, 20) && !m.submit(0, 0, 9899) && !m.submit(0, 0, 19),
            "wrong seat or invalid command");
    require(m.submit(0, 0, 20) && !m.submit(0, 0, 12), "duplicate command");
    require(m.submit(0, 1, 145) && !m.view(0).pact(0, 1), "player trade requires consent");
    require(!m.submit(0, 2, 12) && m.submit(0, 2, Match::pass), "order allowance");
    require(m.active() == 1 && m.view(0).actions == 0 && m.view(1).actions == 2, "turn ownership");
    require(m.submit(1, 3, 15) && m.view(1).pact(0, 1), "accept trade");
    require(m.submit(1, 4, Match::pass) && m.view(0).year == 1501 && m.active() == 1, "rotate initiative");
    require(m.view(0).count(0) == 2 && m.view(0).count(1) == 1, "human powers excluded from AI");
    for (auto invalid : {"-1 0", "1 0", "3 1234567", "3 1 9900", "3 1 10", "3 0 extra"}) {
        bool rejected = false;
        try {
            Match::decode(invalid);
        } catch (const std::exception&) {
            rejected = true;
        }
        require(rejected, "malformed journal");
    }
    Match six(63);
    while (six.active() >= 0) {
        auto rev = six.revision();
        require(six.submit(six.active(), rev, Match::pass), "round robin");
        require(six.revision() <= 306, "termination");
    }
    require(six.revision() == 306 && six.view(0).year == 1550, "year limit");
    auto restored = Match::decode(six.encode());
    require(restored.view(0).over, "result survives restart");
}
int main(int argc, char** argv) {
    try {
        if (argc != 2 && argc != 3)
            throw std::runtime_error("Specify scratch directory and optional invite file");
        rules();
        auto root = Path(argv[1]) /
                    ("test-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
        std::unique_ptr<Host> host;
        std::string url;
        if (argc == 3)
            url = readInvite(argv[2]);
        else {
            host = std::make_unique<Host>("127.0.0.1", 0, root / "server");
            url = host->invite("127.0.0.1");
            writeInvite(root / "test.invite", url);
            require(readInvite(root / "test.invite") == url, "invite round trip");
            struct stat info{};
            require(!stat((root / "test.invite").c_str(), &info) && !(info.st_mode & 0077),
                    "private invite mode");
            bool locked = false;
            try {
                Host other("127.0.0.1", 0, root / "server");
            } catch (const std::exception&) {
                locked = true;
            }
            require(locked, "duplicate server checkpoint lock");
        }
        std::vector<std::unique_ptr<Client>> clients(7);
        auto until = [&](auto predicate, const char* what) {
            auto deadline = std::chrono::steady_clock::now() + 7s;
            do {
                if (host)
                    host->poll();
                for (auto& c : clients)
                    if (c)
                        c->poll();
                if (predicate())
                    return;
                std::this_thread::sleep_for(2ms);
            } while (std::chrono::steady_clock::now() < deadline);
            throw std::runtime_error(what);
        };
        auto connect = [&](int i, int preferred) {
            clients[i] = std::make_unique<Client>(url, preferred, root / std::to_string(i));
            until([&] { return clients[i]->connected; }, "room join");
        };
        require(destination(url).starts_with("127.0.0.1:"), "advertised endpoint");
        for (auto invalid :
             {"", "http://example.test/abc", "globe://fake:0/abcd", "globe://127.0.0.1:38765/short"}) {
            bool rejected = false;
            try {
                destination(invalid);
            } catch (const std::invalid_argument&) {
                rejected = true;
            }
            require(rejected, "malformed invite");
        }
        auto bad = url;
        bad.back() = bad.back() == '0' ? '1' : '0';
        clients[6] = std::make_unique<Client>(bad, 5, Path{});
        until([&] { return clients[6]->status == "Invitation rejected"; }, "wrong invitation");
        clients[6].reset();
        connect(0, 0);
        connect(1, 0);
        auto& a = *clients[0];
        auto& b = *clients[1];
        require(a.seat == 0 && b.seat == 1, "unique assignment");
        b.choose(5);
        until([&] { return b.seat == 5 && a.present == 33; }, "lobby selection");
        b.choose(1);
        until([&] { return b.seat == 1 && a.present == 3; }, "lobby reselection");
        if (argc == 2) {
            for (int i = 2; i < 6; i++)
                connect(i, i);
            clients[6] = std::make_unique<Client>(url, 0, Path{});
            until([&] { return clients[6]->status == "Room is full"; }, "six player capacity");
            clients[6].reset();
        }
        a.setReady(true);
        until([&] { return a.ready == 1 && !a.match; }, "ready gate");
        for (size_t i = 1; i < clients.size(); i++)
            if (clients[i])
                clients[i]->setReady(true);
        until([&] { return a.mayAct() && b.match; }, "game start");
        require(!b.submit(20), "inactive seat");
        require(a.submit(20) && !a.submit(20), "single in-flight order");
        until([&] { return a.mayAct() && b.match->revision() == 1; }, "order broadcast");
        require(b.match->view(1).ports[1].owner == 0 && b.match->view(1).nations[0].gold == 53,
                "authoritative order");
        require(a.submit(Match::pass), "pass");
        until([&] { return b.mayAct(); }, "turn handoff");
        require(b.submit(142), "second power market");
        until([&] { return b.mayAct() && a.match->revision() == 3; }, "broadcast");
        auto saved = b.match->encode();
        for (auto& client : clients)
            if (client) {
                until([&] { return client->match && client->match->encode() == saved; }, "identical states");
            }
        clients[1].reset();
        until([&] { return !(a.present & 2); }, "leave");
        clients[6] = std::make_unique<Client>(url, 1, Path{});
        until([&] { return clients[6]->status.starts_with("Match started"); }, "reserved seat");
        clients[6].reset();
        connect(1, 5);
        require(clients[1]->seat == 1 && clients[1]->match->encode() == saved, "rejoin original seat");
        if (host) {
            clients.clear();
            clients.resize(7);
            host.reset();
            host = std::make_unique<Host>("127.0.0.1", 0, root / "server");
            url = host->invite("127.0.0.1");
            connect(1, 5);
            require(clients[1]->mayAct() && clients[1]->match->encode() == saved,
                    "restore after server restart");
            require(clients[1]->submit(Match::pass), "post-restart pass");
            until([&] { return clients[1]->match->revision() == 4; }, "post-restart sync");
        } else {
            require(clients[1]->submit(Match::pass), "second pass");
            until([&] { return a.match->view(0).year == 1501; }, "dedicated year");
            require(a.match->view(0).count(2) > 1, "unclaimed AI power acted");
        }
        std::cout << "Multiplayer checks passed ("
                  << (host ? "6 players and restart" : "dedicated server and 2 clients") << ")\n";
    } catch (const std::exception& e) {
        std::cerr << "Network test: " << e.what() << '\n';
        return 1;
    }
}
