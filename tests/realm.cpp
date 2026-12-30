#include "sandbox.hpp"
#include <iostream>
#include <fstream>
#include <stdexcept>
#include <algorithm>
namespace {
using namespace globe;
using Office = Sandbox::Office;
using Command = Strategy::Command;
void check(bool pass, const char* message) {
    if (!pass)
        throw std::runtime_error(message);
}
void ok(const std::string& error) {
    if (!error.empty())
        throw std::runtime_error(error);
}
void same(const Sandbox& a, const Sandbox& b) {
    check(a.stats == b.stats, "Rank or resident census differed");
    check(a.planet.cells == b.planet.cells && a.planet.countries == b.planet.countries &&
              a.planet.routes == b.planet.routes,
          "World mismatch");
    check(a.strategy == b.strategy && a.dynasty == b.dynasty && a.society == b.society &&
              a.provinces == b.provinces,
          "Government mismatch");
    check(a.crown == b.crown && a.year() == b.year() && a.netGold == b.netGold &&
              a.chronicle == b.chronicle && a.petition == b.petition && a.academy == b.academy &&
              a.treasury == b.treasury,
          "Journal mismatch");
}
Sandbox create(int year = 1444, bool real = false) {
    return Sandbox(real, 417, 126, 50, 50, 50, {}, year);
}
void parliament() {
    auto a = create();
    auto& p = a.planet;
    check(a.year() == 1444 && a.canChoose() && !a.strategy.era && p.managedMigration, "Founding date");
    auto name = p.countries[4].name;
    auto family = a.dynasty.courts[4];
    a.choose(3);
    a.choose(4);
    check(p.countries[0].name == name && a.dynasty.courts[0] == family && p.cells[a.selected].owner == 0,
          "Country choice");
    check(!a.command(Command::Works).empty() && !a.command(Command::Next).empty(), "Early mechanisation");
    ok(a.decree(Office::Province, 3));
    check(!a.canChoose(), "Selection still unlocked");
    ok(a.apply(Planet::Action::School));
    ok(a.decree(Office::Treasury, 1));
    ok(a.decree(Office::Society, 2));
    ok(a.decree(Office::Society, 7));
    ok(a.command(Command::Research));
    ok(a.command(Command::Recruit));
    a.select(p.countries[2].capital);
    ok(a.decree(Office::Court, 0));
    check(a.strategy.ally == 2 && !a.command(Command::War).empty(), "Marriage alliance bypass");
    ok(a.command(Command::Pact));
    auto heir = a.dynasty.courts[0].heir.name;
    for (int i = 0; i < 96; ++i) {
        a.step(29 * Planet::day + 41);
        a.step(Planet::day - 41);
        if (i == 4)
            ok(a.decree(Office::Decision, 0));
    }
    check(a.dynasty.courts.front().ruler.name == heir && a.dynasty.courts.front().generation == 2,
          "Succession");
    check(a.society.states[0].laws[3] && a.strategy.inventions == 1, "Law or invention");
    check(a.strategy.commandBonus == a.dynasty.courts[0].effects().command, "Command bonus");
    check(a.save(".obj/realm.sav"), "Journal save");
    auto b = Sandbox::restore(".obj/realm.sav");
    same(a, *b);
    check(a.moves.size() == b->moves.size() && b->planet.speed == 15, "Restore state");
    a.step(Planet::month * 2);
    b->step(Planet::month * 2);
    same(a, *b);
}
void operations() {
    auto a = create(1936, true);
    auto& s = a.strategy;
    auto& p = a.planet;
    check(s.slots() == 3 && s.works == 2 && s.inventions == 3, "Modern forces");
    int capital = a.selected;
    int people = p.cells[capital].population;
    ok(a.command(Command::Recruit));
    ok(a.command(Command::Refit));
    ok(a.command(Command::Refit));
    check(s.materiel == 0 && s.army.model == 2, "Equipment budget");
    check(!a.command(Command::Refit).empty(), "Equipment overdraw");
    ok(a.command(Command::Next));
    ok(a.command(Command::Recruit));
    check(people - p.cells[capital].population == 48 && s.strength() == 48, "Recruitment accounting");
    ok(a.command(Command::StandDown));
    check(people - p.cells[capital].population == 24, "Disbanded troops lost");
    ok(a.command(Command::Next));
    ok(a.command(Command::Next));
    ok(a.command(Command::Doctrine));
    ok(a.command(Command::Entrench));
    a.step(Planet::month);
    check(s.materiel > 0 && s.army.digging > 0, "Idle arsenal or corps");
    a.select(p.countries[1].capital);
    ok(a.command(Command::War));
    check(!a.decree(Office::Court, 0).empty(), "Married enemy");
    ok(a.command(Command::Plan));
    check(!a.command(Command::Execute).empty(), "Instant preparation");
    a.step(Planet::month);
    ok(a.command(Command::Execute));
    check(!s.army.path.empty() && s.army.assault && s.army.target == a.selected, "Front order");
    check(a.save(".obj/operation.sav"), "Operation save");
    auto b = Sandbox::restore(".obj/operation.sav");
    same(a, *b);
    auto treaty = a;
    treaty.strategy.score = 19;
    check(!treaty.command(Command::Concession).empty(), "Premature trade rights");
    ok(treaty.command(Command::Reparations));
    check(treaty.strategy.enemy < 0 && treaty.strategy.reparations == 24 && !treaty.strategy.army.assault,
          "Peace terms");
    treaty.step(Planet::month);
    check(treaty.strategy.reparations == 23, "Reparations stalled");
    a.step(4 * Planet::month);
    b->step(4 * Planet::month);
    same(a, *b);
}
void standings() {
    auto a = create(1936);
    auto& p = a.planet;
    check(p.countries.size() == 24, "Founding nations disappeared");
    int first = -1;
    for (int id = 0; id < int(a.stats.size()); ++id) {
        const auto& score = a.stats[id];
        check(score.score <= 500 && score.score >= 0 && score.rank > 0, "Scores out of bounds");
        if (score.rank == 1)
            first = id;
        for (auto& other : a.stats)
            check((score.score > other.score) == (score.rank < other.rank), "Invalid ranking");
    }
    check(first >= 0, "No leading state");
    int flag = p.emblem(first);
    a.choose(first);
    check(p.emblem(0) == flag && a.stats.front().rank == 1, "Switching rulers changed scores or flag");
    p.ticks = a.limit - 1;
    p.speed = 10;
    a.step(3 * Planet::month);
    check(p.ticks == a.limit && p.speed == 15 && !a.issue(0, a.selected).empty(),
          "Final standings were not locked");
    check(a.year() == 2036, "Incorrect end year");
}
void journals() {
    auto a = create(1836);
    check(a.strategy.slots() == 2, "Industrial start");
    for (auto invalid : {"GLOBE-WORLD-3 0 417 126 50 50 50 0 0 9 1 0 1944 0\nEND",
                         "GLOBE-WORLD-3 0 417 126 50 50 50 0 0 9 1 0 1936 99\nEND",
                         "GLOBE-WORLD-3 0 417 126 50 50 50 0 0 9 1 1 1936 0\n0 0 39\nEND",
                         "GLOBE-WORLD-2 0 417 126 50 50 50 0 0 9 1 1\n0 0 16\nEND"}) {
        std::ofstream(".obj/bad-realm.sav") << invalid << "\n";
        bool rejected = false;
        try {
            Sandbox::restore(".obj/bad-realm.sav");
        } catch (const std::runtime_error&) {
            rejected = true;
        }
        check(rejected, "Malformed or incompatible journal accepted");
    }
}
} // namespace
int main() {
    parliament();
    operations();
    journals();
    standings();
    std::cout << "Realm selection, cabinet, inheritance, combined arms and replay passed\n";
}
