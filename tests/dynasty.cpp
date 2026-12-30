#include "dynasty.hpp"
#include <iostream>
#include <stdexcept>

namespace {
using globe::Dynasty;
using globe::Planet;
void require(bool ok, const char* message) {
    if (!ok)
        throw std::runtime_error(message);
}
void lineage(const Dynasty::Court& c) {
    for (auto* child : {&c.heir, &c.alternate}) {
        for (std::size_t i = 0; i < child->genes.size(); ++i) {
            auto a = c.ruler.genes[i], b = c.spouse.genes[i], pair = child->genes[i];
            require((pair[0] == a[0] || pair[0] == a[1]) && (pair[1] == b[0] || pair[1] == b[1]),
                    "Foreign allele");
        }
        require(child->lessons == std::array<int, 3>{}, "Inherited education");
    }
}
} // namespace

int main() {
    Planet p(19);
    Dynasty d;
    p.countries = {{"Lark", 0, 100}, {"Wren", 1, 100}, {"Tern", 2, 100}};
    d.initialise(p);
    auto& home = d.courts.front();
    auto reject = [&](int action, int target) {
        auto before = d;
        auto treasury = p.countries;
        require(!d.act(p, action, target).empty() && d == before && treasury == p.countries,
                "Invalid action mutated state");
    };
    reject(-1, 1);
    reject(4, 1);
    reject(0, 0);
    reject(0, 3);
    lineage(home);
    auto next = home.alternate;
    require(d.act(p, 2, 0).empty() && home.heir == next && home.legitimacy == 55, "Succession vote");
    require(d.act(p, 3, 0).empty() && home.focusName() == "Council", "Focus");
    auto prior = home.heir.skill(1);
    if (prior < 10)
        require(d.act(p, 1, 0).empty() && home.heir.skill(1) == prior + 1, "Tutor");
    int cash = p.countries[0].gold;
    require(d.act(p, 0, 2).empty() && home.ally == 2 && d.courts[2].ally == 0 &&
                p.countries[0].gold == cash - Dynasty::cost(0),
            "Marriage");
    reject(0, 1);
    reject(2, 0);
    auto direct = home.heir;
    auto consort = home.partner;
    auto& foreign = d.courts[2];
    foreign.retirement = 50;
    for (int i = 0; i < 12; ++i)
        d.month(p);
    require(home.ally == 2 && foreign.ally == 0 && foreign.generation == 2,
            "Alliance lost on foreign succession");
    for (int i = 0; i < 120 && home.generation == 1; ++i)
        d.month(p);
    require(home.generation == 2 && home.ruler.genes == direct.genes &&
                home.ruler.lessons == direct.lessons && home.spouse.genes == consort.genes && home.ally == 2,
            "Inheritance");
    lineage(home);
    reject(0, 1);
    auto replay = d;
    for (int i = 0; i < 12000; ++i) {
        d.month(p);
        replay.month(p);
        require(d == replay && d.courts.size() == 3, "Replay divergence");
        if (i % 12 == 0)
            for (auto& c : d.courts) {
                lineage(c);
                require(c.ruler.age >= 18 && c.ruler.age < 90, "Invalid age");
                auto effects = c.effects();
                require(effects.income >= 0 && effects.income <= 4 && effects.command >= 0 &&
                            effects.command <= 10 && effects.support >= -5 && effects.support <= 8,
                        "Effect out of range");
            }
    }
    require(home.generation >= 20 && home.ally == -1 && foreign.ally == -1, "Stalled succession or alliance");
    p.countries.front().gold = 0;
    reject(3, 0);
    p.countries.clear();
    d.initialise(p);
    d.month(p);
    reject(0, 1);
    std::cout << "Dynasty tests passed\n";
}
