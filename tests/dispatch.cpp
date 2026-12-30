#include "dispatch.hpp"
#include <iostream>
#include <set>
#include <stdexcept>

namespace {
using namespace globe;
void require(bool ok, const char* message) {
    if (!ok)
        throw std::runtime_error(message);
}
struct Run {
    Planet p{19};
    Dynasty d;
    Society s;
    Strategy war;
    Dispatch story;
    Run() {
        d.initialise(p);
        s.initialise(p);
    }
    void month() { story.month(p, d, s, war); }
    std::string act(int i) { return story.act(p, d, s, war, i); }
    bool same(const Run& other) const {
        return story == other.story && d == other.d && s == other.s && war == other.war &&
               p.countries == other.p.countries && p.cells == other.p.cells;
    }
};
} // namespace
int main() {
    Run game;
    auto& story = game.story;
    require(!game.act(0).empty(), "No pending event");
    for (int i = 0; i < 5; ++i)
        game.month();
    require(story.remaining == 4, "First event missing");
    auto& home = game.p.countries.front();
    home.gold = 0;
    Run ignored = game;
    require(!game.act(-1).empty() && !game.act(2).empty() && !game.act(0).empty() && game.same(ignored),
            "Invalid response changed state");
    for (int i = 0; i < 3; ++i)
        game.month();
    require(story.remaining == 1, "Early expiry");
    game.month();
    require(ignored.act(1).empty() && !story.remaining && story.event.starts_with("Deadline passed") &&
                game.p.countries == ignored.p.countries && game.p.cells == ignored.p.cells &&
                game.d == ignored.d && game.war == ignored.war && game.s == ignored.s,
            "Unexpected default");
    require(!game.act(1).empty(), "Double payment");
    Run replay = game;
    std::set<std::string> seen;
    std::string last = story.title;
    int previous = 5;
    for (int month = 10; month < 24000; ++month) {
        for (auto* sim : {&game, &replay}) {
            auto& state = sim->s.states[0];
            state.unrest = 50;
            state.grainPrice = month % 2 ? 80 : 135;
            state.arrivals = state.departures = 5;
            auto& city = sim->p.cells[home.capital];
            city.rain = 80;
            city.temperature = -5;
            city.school = true;
            sim->war.enemy = 1;
            sim->war.pact = 2;
            sim->war.era = 1;
            sim->war.materiel = 0;
            sim->d.courts.front().retirement = 50;
            sim->p.countries.front().gold = 1000000;
            sim->month();
        }
        require(story == replay.story, "Divergent event");
        if (!story.remaining)
            continue;
        require(story.title != last && month - previous >= 24 && month - previous <= 60,
                "Duplicated or mistimed event");
        seen.insert(story.title);
        previous = month;
        last = story.title;
        require(game.act(month % 2).empty() && replay.act(month % 2).empty(), "Response rejected");
        require(home.gold <= 1000000 && home.gold >= 0, "Gold outside bounds");
    }
    require(game.same(replay) && seen.size() == 15, "Replay mismatch or missing stories");
    std::cout << "Dispatch tests passed for " << seen.size() << " stories\n";
}
