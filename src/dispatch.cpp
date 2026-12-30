#include "dispatch.hpp"
#include <algorithm>

namespace globe {
namespace {
bool ready(const Planet& p, const Dynasty& d, const Society& s) {
    return !p.countries.empty() && !d.courts.empty() && !s.states.empty() && p.countries[0].capital >= 0 &&
           p.countries[0].capital < int(p.cells.size());
}
} // namespace

std::string Dispatch::Effect::hint() const {
    std::string text;
    auto append = [&](int value, std::string_view suffix) {
        if (!value)
            return;
        if (!text.empty())
            text += "  ";
        if (value > 0)
            text += "+";
        text += std::to_string(value);
        text += suffix;
    };
    append(gold, "g");
    append(crown, " crown");
    append(unrest, " unrest");
    append(knowledge, " knowledge");
    append(materiel, " materiel");
    return text;
}

void Dispatch::month(Planet& p, Dynasty& d, Society& s, Strategy& war) {
    if (!ready(p, d, s))
        return;
    --untilNext;
    if (remaining == 1) {
        act(p, d, s, war, 1);
        event = "Deadline passed. " + event;
        return;
    }
    if (remaining > 0)
        --remaining;
    if (untilNext > 0)
        return;

    const auto& home = p.countries.front();
    const auto& city = p.cells[home.capital];
    const auto& court = d.courts.front();
    const auto& state = s.states.front();
    // Weighted reservoir sampling. Only one story is retained, and the previous
    // title cannot recur immediately. The next date is independent of the reply.
    auto draw = [&]() {
        sequence = sequence * 1664525u + 1013904223u;
        return (sequence ^ p.seed) >> 8;
    };
    if (!sequence)
        sequence = p.seed;
    untilNext = 24 + int(draw() % 37);
    std::string previous = title;
    unsigned total = 0;
    auto offer = [&](unsigned weight, std::string_view heading, std::string_view story,
                     std::string_view first, Effect a, std::string_view second, Effect b) {
        if (!weight || previous == heading)
            return;
        total += weight;
        if (draw() % total >= weight)
            return;
        title = heading;
        description = story;
        options[0] = first;
        options[1] = second;
        effects = {a, b};
    };
    offer(1, "The missing weights", "Inspectors found hollow brass weights in the capital market.",
          "Replace the scales", {-9, 4, -3}, "Auction the stalls", {12, -3, 4});
    offer(1, "A disputed census", "Two wards claim the same families on the tax rolls.", "Count door to door",
          {-12, 3, 0, 4}, "Tax both wards", {16, -5, 7});
    offer(1, "The mapmakers' fee", "Surveyors offer a corrected atlas in return for a pension.",
          "Buy public copies", {-16, 0, 0, 7}, "License a monopoly", {11, -4});
    offer(state.grainPrice > 108 ? 5 : 0, "Loaves by the slice",
          "At grain index " + std::to_string(state.grainPrice) + ", bakers sell single slices.",
          "Open relief kitchens", {-18, 4, -12}, "Collect grain duties", {12, -3, 9});
    offer(state.grainPrice < 95 ? 3 : 0, "Grain in the square",
          "Farmers left unsold grain outside the council hall.", "Buy seed reserves", {-10, 5, -4},
          "Sell export permits", {15, 0, 5});
    offer(state.arrivals > 0 ? 6 : 0, "A second alphabet",
          "New arrivals need interpreters at the guild gates.", "Hire interpreters", {-14, 0, -6, 5},
          "Charge entry fees", {9, -4, 6});
    offer(state.departures > 0 ? 5 : 0, "Empty workshops",
          "Departing artisans put their benches up for sale.", "Sponsor apprentices", {-15, 0, -4, 6},
          "Auction the leases", {13, 0, 5, -2});
    offer(city.weather == Planet::Weather::Storm || city.rain > 65 ? 8 : 0, "Water in the archives",
          "Heavy rain soaked the lower shelves of the city archive.", "Pay the copyists", {-10, 3, 0, 3},
          "Save tax records first", {7, 0, 0, -4});
    offer(city.temperature < 0 ? 5 : 0, "Frozen wells", "Water carriers demand a premium to break the ice.",
          "Cover winter wages", {-11, 3, -7}, "Allow higher charges", {5, 0, 7});
    offer(war.pact > 0 ? 5 : 0, "One seal, two markets",
          "Treaty merchants ask both courts to recognize one seal.", "Standardize measures", {-12, 4, 0, 5},
          "Keep duplicate fees", {18, -6});
    offer(court.ruler.age >= court.retirement - 3 ? 6 : 0, "The heir's procession",
          court.heir.name + " wants a public oath before succession.", "Fund a public tour", {-20, 12},
          "Sell seats at court", {15, -5, 4});
    offer(war.enemy >= 0 ? 8 : 0, "Letters from the front",
          "Families demand a free post for soldiers' letters.", "Pay the riders", {-15, 4, -9},
          "Keep postage dues", {8, -3, 7});
    offer(war.era > 0 && war.materiel < 220 ? 5 : 0, "A night at the foundry",
          "Engineers propose a night shift to fill the arsenal.", "Offer a shift bonus", {-18, 0, 3, 0, 20},
          "Publish their designs", {0, -2, 0, 6});
    offer(state.unrest >= 20 ? 5 : 0, "A silent assembly",
          "Protesters packed the gallery and turned their backs.", "Hear petitions", {-8, -2, -15},
          "Fine the organizers", {10, 3, 8});
    offer(state.laws[3] || city.school ? 3 : 0, "The evening bell",
          "Teachers ask to open classrooms after the working day.", "Supply oil and books", {-14, 0, -3, 6},
          "Rent the rooms", {13, 0, 4});
    for (int i = 0; i < 2; ++i)
        hints[i] = effects[i].hint();
    remaining = 4;
    event = title;
}

std::string Dispatch::act(Planet& p, Dynasty& d, Society& s, Strategy& war, int index) {
    if (!remaining || !ready(p, d, s))
        return "No decision pending";
    if (index < 0 || index >= 2)
        return "Unknown response";
    const auto& change = effects[index];
    auto& home = p.countries.front();
    if (home.gold < -change.gold)
        return "Not enough gold";
    auto apply = [](int& value, int delta, int cap = 100) { value = std::clamp(value + delta, 0, cap); };
    apply(home.gold, change.gold, 1000000);
    apply(d.courts.front().legitimacy, change.crown);
    apply(s.states.front().unrest, change.unrest);
    apply(p.cells[home.capital].knowledge, change.knowledge);
    apply(war.materiel, change.materiel, 240);
    remaining = 0;
    event = title + " / " + options[index];
    return {};
}
} // namespace globe
