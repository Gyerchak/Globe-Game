#include "app.hpp"
#include "portrait.hpp"
#include "world_map.hpp"
#include <format>
#include <numeric>

namespace globe {
void App::lineage() {
    spots.clear();
    markers.clear();
    hint.clear();
    if (!sim || sim->dynasty.courts.empty() || sim->planet.countries.empty()) {
        panel = Panel::None;
        return;
    }
    const auto& court = sim->dynasty.courts.front();
    const auto& world = sim->planet;
    const Dynasty::Person* kin[] = {&court.ruler, &court.spouse, &court.heir, &court.alternate,
                                    &court.partner};
    constexpr string_view roles[] = {"Sovereign", "Consort", "Heir", "Alternate", "Heir's spouse"};
    auto present = [&](int i) { return i >= 0 && i < int(std::size(kin)) && !kin[i]->name.empty(); };
    if (!present(0)) {
        panel = Panel::None;
        return;
    }
    // Callbacks remember roles only. Succession can replace the whole court between frames.
    if (!present(kinSelection) || (kinSelection == 4 && !present(2)))
        kinSelection = 0;
    const auto& who = *kin[kinSelection];
    bool child = kinSelection == 2 || kinSelection == 3;
    bool paired = present(2) && present(4);
    constexpr float w = 1080, h = 656;
    float x = (width - w) * .5f, y = (height - h) * .5f;
    registerBox({0, 0, width, height});
    ui.rect({0, 0, width, height}, 0x000913cb);
    ui.frame({x, y, w, h});
    ui.ornament({x + 54, y + 45}, 17);
    ui.text(Heading, {x + 94, y + 44}, "House " + court.house);
    ui.text(Small, {x + w - 34, y + 44},
            std::format("GENERATION {}     /     LEGITIMACY {}%", court.generation, court.legitimacy), gold,
            1, 1.3f);
    ui.rect({x + 30, y + 81, w - 60, 1}, gilt);

    // Keep room for the heir's marriage without connecting the partner to the parents.
    Box tree{x + 29, y + 102, 444, 464};
    ui.gradient(tree, rgb(0x10232e), rgb(0x081824), true);
    ui.stroke(tree, deepGold);
    float mid = tree.center().x, upper = y + 194, lower = y + 417, fork = y + 331;
    float heir = mid + (paired ? 0.f : 92.f), alternate = mid - (paired ? 144.f : 92.f);
    float ruler = mid - (present(1) ? 92.f : 0.f), spouse = mid + 92, partner = mid + 144;
    auto marriage = [&](float a, float b, float row) {
        float center = (a + b) * .5f;
        for (float offset : {-2.f, 2.f})
            ui.line({a, row + offset}, {b, row + offset}, gilt, 1.2f);
        ui.diamond({center, row}, 7, gold);
        ui.diamond({center, row}, 4, deepGold);
    };
    if (present(1))
        marriage(ruler, spouse, upper);
    if (paired)
        marriage(heir, partner, lower);
    if (present(2) || present(3)) {
        ui.line({mid, present(1) ? upper : y + 301}, {mid, fork}, gilt, 1.7f);
        for (int i : {2, 3}) {
            if (!present(i))
                continue;
            float at = i == 2 ? heir : alternate;
            ui.line({mid, fork}, {at, fork}, gilt, 1.7f);
            ui.line({at, fork}, {at, lower}, gilt, 1.7f);
            ui.diamond({at, fork}, 3, gold);
        }
        ui.ornament({mid, fork}, 10);
    }

    auto relative = [&](int i, float cx, float cy) {
        if (!present(i))
            return;
        Box target{cx - 67, cy - 66, 134, 173};
        bool active = kinSelection == i, hovered = target.has(mouse);
        Color tint = countryTint(world.emblem(i == 4 && court.ally > 0 ? court.ally : 0));
        if (active || hovered) {
            ui.medallion({cx, cy}, 63, active ? gold : sea);
            ui.diamond({cx, cy - 64}, 5, active ? shell : sea);
        }
        portrait(ui, {cx - 59, cy - 59, 118, 118}, *kin[i], tint, i == 0);
        ui.text(Legend, {cx, cy + 78}, kin[i]->name, active ? shell : paper, .5f, 0, 128);
        ui.text(Small, {cx, cy + 100}, std::format("{}  /  {}", roles[i], kin[i]->age), active ? gold : dim,
                .5f, .2f, 128);
        registerBox(target, [this, i] { kinSelection = i; });
    };
    relative(0, ruler, upper);
    relative(1, spouse, upper);
    relative(2, heir, lower);
    relative(3, alternate, lower);
    if (paired)
        relative(4, partner, lower);
    ui.text(Body, {mid, y + 545}, "Select a portrait to inspect inherited traits.", dim, .5f);

    float left = x + 502;
    ui.text(Heading, {left, y + 122}, who.name, shell, 0, 0, 180);
    ui.text(Inscription, {x + w - 32, y + 122},
            std::format("{}   /   Age {}   /   {}", roles[kinSelection], who.age, who.trait()), paper, 1, 0,
            354);
    // Dynasty::child writes the ruler's copy first and the consort's second.
    // Parents of the current ruler and of married-in relatives are not stored.
    constexpr string_view traits[] = {"Stewardship", "Diplomacy",  "Martial",   "Complexion",
                                      "Hair colour", "Eye colour", "Jaw width", "Hair curl"};
    constexpr float cols[] = {176, 260, 333, 412, 504};
    const string_view headers[] = {child ? "Sovereign" : "Copy A", child && present(1) ? "Consort" : "Copy B",
                                   "Sum", "Lessons", "Skill"};
    ui.text(Small, {left + 9, y + 167}, "Trait", gold);
    for (int i = 0; i < 5; ++i)
        ui.text(Small, {left + cols[i], y + 167}, headers[i], gold, .5f);
    ui.rect({left, y + 184, 546, 1}, gilt);
    for (int locus = 0; locus < 8; ++locus) {
        float row = y + 207 + locus * 40 + (locus >= 3 ? 10 : 0);
        if (locus == 3)
            ui.rect({left, row - 26, 546, 1}, deepGold);
        ui.rect({left, row - 18, 546, 36}, locus % 2 ? 0x0b1c28a0 : 0x29435186);
        ui.text(Body, {left + 9, row}, traits[locus], paper);
        for (int k = 0; k < 2; ++k) {
            float cx = left + cols[k];
            ui.circle({cx, row}, 13, k == 0 ? rgb(0x4c3824) : rgb(0x124045));
            ui.circle({cx, row}, 13, k == 0 ? gilt : alpha(sea, 150), 1);
            ui.text(Bold, {cx, row}, std::to_string(who.genes[locus][k]), k == 0 ? shell : sea, .5f);
        }
        ui.text(Bold, {left + cols[2], row}, std::to_string(who.expression(locus)), paper, .5f);
        if (locus < 3) {
            ui.text(Mono, {left + cols[3], row}, std::format("+{}", who.lessons[locus]),
                    who.lessons[locus] ? sea : dim, .5f);
            ui.text(Bold, {left + cols[4], row}, std::format("{} / 10", who.skill(locus)), gold, .5f);
        } else {
            for (int j = 0; j < 10; j++)
                ui.rect({left + 385 + j * 15, row - 4, 12, 8}, j < who.expression(locus) ? gilt : lineColor);
        }
    }
    ui.text(Body, {left, y + 546}, "Each parent passes on one copy worth 0 to 5 points.", dim);
    ui.rect({x + 30, y + 581, w - 60, 1}, deepGold);
    int lessons = std::accumulate(who.lessons.begin(), who.lessons.end(), 0);
    ui.text(Bold, {x + 32, y + 616}, std::format("Lessons taken   {} / 3", lessons), gold);
    ui.text(Body, {x + 232, y + 616},
            "Tutoring raises skills up to 10. Children do not inherit lesson bonuses.", dim, 0, 0, 602);
    button({x + w - 197, y + 595, 166, 42}, "Back to court", [this] { panel = Panel::None; }, {}, true);
}
} // namespace globe
