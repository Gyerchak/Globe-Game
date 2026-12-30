#include "dynasty.hpp"
#include <algorithm>
#include <numeric>

namespace globe {
namespace {
constexpr std::string_view names[]{"Aren",  "Soril", "Olen",  "Veyra", "Neris", "Emri",  "Rikka", "Alri",
                                   "Maren", "Voro",  "Tarin", "Ruo",   "Seli",  "Veyan", "Jori",  "Kel",
                                   "Oira",  "Lysa",  "Asha",  "Ulen",  "Yara",  "Kori",  "Aven",  "Iska"};
constexpr std::string_view houses[]{"Dovren", "Rusk", "Eldai", "Helvik", "Arkoz", "Sovari", "Vell", "Isera"};
constexpr std::string_view actions[]{"Marry heir", "Tutor heir", "Name alternate", "Change focus"};
constexpr int prices[]{24, 10, 15, 8};
constexpr std::string_view focuses[]{"Treasury", "Council", "Army"};
} // namespace

int Dynasty::Person::skill(int field) const {
    return std::min(10, expression(field) + lessons[field]);
}
std::string_view Dynasty::Person::trait() const {
    constexpr std::string_view traits[]{"Steward", "Diplomat", "Marshal"};
    int best = 0;
    for (int i = 1; i < 3; ++i)
        if (skill(i) > skill(best))
            best = i;
    return skill(best) == skill((best + 1) % 3) && skill(best) == skill((best + 2) % 3) ? "Versatile"
                                                                                        : traits[best];
}
std::string_view Dynasty::Court::focusName() const {
    return focuses[focus];
}
Dynasty::Effects Dynasty::Court::effects() const {
    return {ruler.skill(0) / 3 + (focus == 0),
            std::clamp(ruler.skill(1) / 2 + (legitimacy - 70) / 10 + 3 * (focus == 1), -5, 8),
            std::min(10, (ruler.skill(2) * 3 + spouse.skill(2)) / 5 + 2 * (focus == 2))};
}
std::string_view Dynasty::name(int index) {
    return index >= 0 && index < count ? actions[index] : "Unknown";
}
int Dynasty::cost(int index) {
    return index >= 0 && index < count ? prices[index] : 0;
}
int Dynasty::draw(int n) {
    // SplitMix-style integer mixing keeps replays independent of standard library distributions.
    auto x = (state += 0x9e3779b9u);
    x = (x ^ (x >> 16)) * 0x7feb352du;
    x = (x ^ (x >> 15)) * 0x846ca68bu;
    return int((x ^ (x >> 16)) % n);
}
Dynasty::Person Dynasty::founder(int age) {
    Person person;
    person.age = age;
    person.name = names[draw(std::size(names))];
    for (auto& pair : person.genes)
        for (auto& allele : pair)
            allele = draw(6);
    return person;
}
Dynasty::Person Dynasty::child(const Person& a, const Person& b, int age) {
    Person person;
    person.age = age;
    person.name = names[draw(std::size(names))];
    for (std::size_t i = 0; i < person.genes.size(); ++i) {
        person.genes[i][0] = a.genes[i][draw(2)];
        person.genes[i][1] = b.genes[i][draw(2)];
    }
    return person;
}
void Dynasty::successors(Court& c, int age) {
    c.heir = child(c.ruler, c.spouse, age);
    c.alternate = child(c.ruler, c.spouse, std::max(0, age - 3));
    if (c.alternate.name == c.heir.name)
        c.alternate.name += " II";
}
void Dynasty::initialise(Planet& p) {
    *this = {};
    state = p.seed;
    courts.resize(p.countries.size());
    int first = draw(std::size(houses));
    for (auto& c : courts) {
        c.house = houses[first++ % std::size(houses)];
        c.ruler = founder(49);
        c.spouse = founder(46);
        successors(c, 22);
        c.retirement = 52 + draw(6);
    }
}
void Dynasty::month(Planet& p) {
    if (courts.size() != p.countries.size())
        initialise(p);
    if (++months < 12)
        return;
    months = 0;
    for (auto& c : courts) {
        ++c.ruler.age;
        ++c.spouse.age;
        ++c.heir.age;
        ++c.alternate.age;
        if (!c.partner.name.empty()) {
            ++c.partner.age;
            ++c.marriageYears;
        }
        c.legitimacy = std::min(100, c.legitimacy + 1 + c.ruler.skill(1) / 4);
        if (c.ruler.age < c.retirement || c.heir.age < 18)
            continue;
        // A marriage binds two houses from the wedding through the couple's reign.
        // Generate only the next pair of claimants, so lineage storage stays constant.
        bool foreign = !c.partner.name.empty();
        if (&c == &courts.front() && !foreign && c.ally >= 0) {
            courts[c.ally].ally = -1;
            c.ally = -1;
        }
        c.ruler = c.heir;
        c.spouse = foreign ? c.partner : founder(20 + draw(8));
        c.partner = {};
        successors(c, std::max(0, c.marriageYears - 1));
        c.marriageYears = 0;
        ++c.generation;
        c.retirement = 52 + draw(10);
        c.legitimacy = std::clamp(c.legitimacy - 24 + c.ruler.skill(1) + 8 * foreign, 0, 100);
        if (&c == &courts.front())
            event = c.ruler.name + " of " + c.house + " inherited the crown";
    }
}
std::string Dynasty::reason(const Planet& p, int index, int country) const {
    if (index < 0 || index >= count || courts.empty() || courts.size() != p.countries.size())
        return "Invalid court order";
    const auto& c = courts.front();
    switch (index) {
    case 0:
        if (country <= 0 || country >= int(courts.size()))
            return "Choose a foreign court";
        if (c.heir.age < 18)
            return "Heir must be 18";
        if (!c.partner.name.empty())
            return "Heir already married";
        break;
    case 1:
        if (std::accumulate(c.heir.lessons.begin(), c.heir.lessons.end(), 0) >= 3)
            return "Three lessons completed";
        if (c.heir.skill(c.focus) == 10)
            return "Skill at maximum. Change focus";
        break;
    case 2:
        if (!c.partner.name.empty())
            return "Marriage secures succession";
        if (c.legitimacy < 15)
            return "Requires 15 legitimacy";
        break;
    }
    return p.countries.front().gold < cost(index) ? "Not enough gold" : "";
}
std::string Dynasty::act(Planet& p, int index, int country) {
    auto error = reason(p, index, country);
    if (!error.empty())
        return error;
    auto& c = courts.front();
    p.countries.front().gold -= cost(index);
    switch (index) {
    case 0: {
        if (c.ally >= 0)
            courts[c.ally].ally = -1;
        auto& other = courts[country];
        c.ally = country;
        other.ally = 0;
        // A collateral relative shares part of the foreign ruler's family line.
        auto relative = founder(18 + draw(10));
        c.partner = child(other.ruler, relative, relative.age);
        c.legitimacy = std::min(100, c.legitimacy + 5);
        event = c.heir.name + " wed " + c.partner.name + " of " + other.house;
        break;
    }
    case 1:
        ++c.heir.lessons[c.focus];
        event = c.heir.name + " trained in " + std::string(c.focusName());
        break;
    case 2:
        std::swap(c.heir, c.alternate);
        c.legitimacy -= 15;
        event = c.heir.name + " named heir (-15 legitimacy)";
        break;
    case 3:
        c.focus = (c.focus + 1) % 3;
        event = "Court focus changed to " + std::string(c.focusName());
        break;
    }
    return {};
}
} // namespace globe
