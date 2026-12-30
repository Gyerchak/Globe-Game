#include "app.hpp"
#include "portrait.hpp"
#include "world_map.hpp"
#include <algorithm>
#include <array>
#include <format>
#include <numeric>

namespace globe {
using std::format;
using std::string;
using std::to_string;
namespace {
using Cmd = Strategy::Command;
using Office = Sandbox::Office;
constexpr Color brass = rgb(0x9d7950), wine = rgb(0x652638), sky = rgb(0x9bbdd3), scarlet = rgb(0xff9f76);
constexpr string_view months[] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun",
                                  "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
constexpr string_view tabs[] = {"Local",    "Provinces", "Politics",  "Court", "Diplomacy",
                                "Military", "Research",  "Chronicle", "Budget"};
constexpr string_view commands[] = {"Recruit up to 24 residents at a town",
                                    "Improve readiness for battle, up to three levels",
                                    "Select a landing or destination. Roads speed movement.",
                                    "Capital schools and knowledge accelerate research",
                                    "Share trade, knowledge, migration and access",
                                    "Start a war with the selected country",
                                    "End the war for the current war score in gold",
                                    "Claim an occupied non-capital province for 10 war score",
                                    "Cycle between corps. Recruit each one in your towns.",
                                    "Use 12 equipment to switch formation type",
                                    "Set an enemy objective. Preparation builds each month.",
                                    "March on the planned objective with an attack bonus",
                                    "Open a production line at a market, up to six",
                                    "Cycle defence, fire support and rapid advance",
                                    "Stop and entrench. A defensive posture builds monthly.",
                                    "Return soldiers to the population of a home town",
                                    "Demand up to 3 gold per month for 24 months",
                                    "Force a pact and open access to the enemy market"};
static_assert(std::size(commands) == int(Cmd::Count));
string shortNumber(int n) {
    return n >= 1000000 ? format("{:.2f}m", n / 1.e6)
           : n >= 10000 ? format("{:.1f}k", n / 1.e3)
                        : to_string(n);
}
} // namespace
void App::decree(Office office, int i) {
    if (councilRoom())
        return councilOrder(int(office) + i);
    auto error = sim->decree(office, i);
    if (!error.empty())
        return message(error);
    sound(true);
    message(sim->dispatch);
    checkpoint();
}
void App::advanceMonth() {
    if (councilRoom())
        return councilOrder(Match::pass);
    if (!sim || sim->planet.ticks >= sim->limit)
        return;
    sim->planet.speed = 15;
    sim->step(Planet::month - sim->planet.ticks % Planet::month);
    if (sim->petition.remaining == 4)
        desk = 7;
}
void App::crest(vec2 pt, float r, int id) {
    auto shield = [&](float size, Color c) {
        float w = size * .78f;
        ui.rect({pt.x - w, pt.y - size, w * 2, 1.14f * size}, c);
        ui.triangle(pt + vec2(-w, .13f * size), pt + vec2(w, .13f * size), pt + vec2(0, size), c);
    };
    shield(r + 2, ink);
    shield(r + 1, gold);
    shield(r - 1, ink);
    shield(r - 3, countryTint(id));
    auto center = pt - vec2(0, r * .17f);
    if (id % 4 == 0)
        ui.star(center, .42f * r, ink);
    else if (id % 4 == 1) {
        ui.diamond(center, r * .4f, ink);
        ui.diamond(center, r * .18f, gold);
    } else if (id % 4 == 2) {
        ui.line(center - vec2(0, .37f * r), center + vec2(0, .46f * r), ink, r * .18f);
        ui.line(center - vec2(.33f * r, .07f * r), center + vec2(.33f * r, -.07f * r), ink, r * .16f);
    } else {
        for (int i = -1; i <= 1; ++i)
            ui.diamond(center + vec2(i * r * .30f, i ? -r * .14f : r * .22f), r * .18f, ink);
    }
}
void App::realmBox(Box box) {
    registerBox(box);
    ui.rect({box.x + 4, box.y + 6, box.w, box.h}, 0x00091369);
    ui.rect(box, 0x101a25fc);
    ui.stroke(box, ink, 2);
    ui.stroke(box, brass);
    ui.stroke({box.x + 4, box.y + 4, box.w - 8, box.h - 8}, alpha(brass, 105));
    for (float x : {box.x + 4, box.x + box.w - 4})
        for (float y : {box.y + 4, box.y + box.h - 4}) {
            ui.diamond({x, y}, 3, gold);
            ui.diamond({x, y}, 1.6f, ink);
        }
}
void App::realmUI() {
    auto& s = *sim;
    auto& p = s.planet;
    const auto& home = p.countries[0];
    const auto& c = p.cells[s.selected];
    auto& st = s.strategy;
    auto& pop = s.society.states[0];
    auto& house = s.dynasty.courts[0];
    auto& govt = s.provinces;
    auto& news = s.petition;
    bool ended = p.ticks >= s.limit;
    auto date = p.date();
    auto nation = [&](int owner) -> string { return owner >= 0 ? p.countries[owner].name : "None"; };
    auto bar = [&](float x, float y, float w, int n, Color accent = sea) {
        ui.rect({x, y, w, 5}, lineColor);
        ui.rect({x, y, w * std::clamp(n, 0, 100) / 100.f, 5}, accent);
    };
    auto buttonOrder = [&](Box b, Cmd cmd) {
        string label = cmd == Cmd::Pact && st.pact >= 0 ? "End pact" : string(Strategy::name(cmd));
        int cost = st.cost(cmd);
        if (cost > 0)
            label += format(" {}g", cost);
        auto error = st.reason(p, cmd, s.selected);
        button(
            b, label, [this, cmd] { command(cmd); }, error.empty() ? commands[int(cmd)] : string_view(error),
            (cmd == Cmd::Execute || cmd == Cmd::Annex) && error.empty(), error.empty() && !ended);
    };
    // Top bar, calendar and the cabinet tabs leave the map interactive.
    panelBox({0, 0, width, 62}, false);
    ui.rect({0, 60, width, 2}, brass);
    ui.rect({0, 0, 161, 60}, wine);
    ui.rect({161, 0, 2, 60}, brass);
    crest({32, 31}, 22, p.emblem(0));
    ui.text(Heading, {62, 27}, home.name, paper, 0, 0, 91);
    ui.text(Small, {62, 47}, house.house, gold, 0, 1.25, 92);
    registerBox({0, 0, 162, 60}, [this] { desk = 3; });
    auto field = [&](float x, string_view label, string value, Color tint, int page, float span) {
        ui.text(Small, {x, 17}, label, dim, 0, 1.1f, span);
        ui.text(Label, {x, 40}, value, tint, 0, 0, span);
        registerBox({x - 6, 1, span + 8, 58}, [this, page] { desk = page; });
    };
    field(179, "TREASURY", format("{} {:+}", shortNumber(home.gold), s.netGold), gold, 8, 114);
    field(307, "PEOPLE", shortNumber(home.population), paper, 2, 86);
    field(407, "TRADE", to_string(home.trade), sea, 4, 66);
    field(483, "ARMY", to_string(st.strength()), paper, 5, 62);
    field(557, "ADM   DIP   MIL", format("{}  {}  {}", govt.power[0], govt.power[1], govt.power[2]), gold, 6,
          137);
    float right = width - 493;
    ui.rect({right - 3, 6, 1, 48}, brass);
    ui.text(Label, {right + 77, 22}, format("{:02} {} {}", date.day, months[date.month - 1], s.year()), paper,
            .5f);
    ui.text(Mono, {right + 77, 44},
            format("{:02}:{:02}  {}", date.hour, date.minute,
                   ended           ? "ENDED"
                   : councilRoom() ? "COUNCIL"
                   : p.speed == 15 ? "PAUSED"
                                   : "RUNNING"),
            gold, .5f);
    if (councilRoom()) {
        auto& m = *client->match;
        auto id = client->seat;
        ui.text(Small, {right + 258, 18},
                format("YOUR SEAT {}    /    {} ORDERS LEFT", id + 1, m.actionsLeft(id)), sky, .5f, 0, 211);
        ui.text(Bold, {right + 258, 42},
                !client->connected ? string("Reconnecting...")
                : m.active() < 0   ? string("Campaign ended")
                : m.active() == id ? string("Your turn")
                                   : format("Seat {} to act", m.active() + 1),
                client->mayAct() ? sea : gold, .5);
    } else {
        button({right + 154, 11, 34, 39}, "-", [this] { changeSpeed(-1); }, "Slower");
        ui.text(Mono, {right + 212, 31}, format("x{:02}", s.rate), paper, .5f);
        button({right + 236, 11, 34, 39}, "+", [this] { changeSpeed(1); }, "Faster");
        button(
            {right + 280, 11, 86, 39}, p.speed == 15 ? "Play" : "Pause", [this] { changeSpeed(0); },
            "Start or stop time   [Space]", p.speed == 15, !ended);
    }
    button(
        {right + 376, 11, 103, 39}, "Almanac", [this] { panel = Panel::WorldMenu; },
        "Guide, editor, save and exit");
    realmBox({14, 68, 950, 46});
    for (int i = 0; i < int(std::size(tabs)); ++i) {
        Box b{21 + i * 104.f, 74, 102, 34};
        bool active = desk == i;
        ui.rect(b, active ? wine : b.has(mouse) ? rgb(0x27404c) : rgb(0x132738));
        if (active)
            ui.stroke(b, gold);
        if (i == 7 && news.remaining > 0)
            ui.diamond({b.x + 10, b.y + 8}, 4, gold);
        ui.text(Bold, b.center(), tabs[i], active ? paper : b.has(mouse) ? gold : sky, .5f);
        registerBox(b, [this, i] { desk = desk == i ? -1 : i; });
    }
    // A compact outliner doubles as navigation to the home, war and foreign capitals.
    if (grid == 2)
        surveyUI();
    else {
        float rx = width - 226, r = rx + 15;
        realmBox({rx, 75, 211, 284});
        ui.text(Small, {r, 98}, format("RANK  {} / {}", s.stats[0].rank, s.stats.size()), gold, 0, 1.3);
        registerBox({r, 80, 181, 31}, [this] {
            countryPage = (sim->stats[0].rank - 1) / 12;
            panel = Panel::Census;
        });
        ui.text(Mono, {rx + 196, 98}, st.era == 2 ? "ARMOUR" : st.era ? "INDUSTRY" : "CROWNS", sky, 1);
        ui.rect({r, 114, 181, 1}, brass);
        auto monitor = [&](int index, string_view text, string value, Color tint, int page) {
            float y = 135 + index * 26.f;
            Box b{r - 4, y - 12, 189, 25};
            if (b.has(mouse))
                ui.rect(b, rgb(0x223946));
            ui.text(Body, {r, y}, text, dim);
            ui.text(Bold, {r + 180, y}, value, tint, 1, 0, 86);
            registerBox(b, [this, page] { desk = page; });
        };
        monitor(0, "Legitimacy", format("{}%", pop.legitimacy), pop.legitimacy < 40 ? scarlet : paper, 2);
        monitor(1, "Unrest", format("{}%", pop.unrest), pop.unrest > 25 ? scarlet : sea, 2);
        monitor(2, "Territory", format("{} prov.", s.stats[0].regions), paper, 1);
        monitor(3, "Trade pact", nation(st.pact), sea, 4);
        monitor(4, st.enemy >= 0 ? "War score" : "Dynastic tie",
                st.enemy >= 0 ? format("{:+}", st.score) : nation(st.ally), st.enemy >= 0 ? scarlet : gold,
                4);
        monitor(5, "Research",
                st.studying              ? format("{}%", st.research)
                : s.academy.project >= 0 ? format("{}%", s.academy.progress)
                                         : "Idle",
                paper, 6);
        button(
            {r, 287, 181, 33}, "Home capital", [this] { place(sim->planet.countries[0].capital); },
            "Go home   [Home]");
        ui.text(Small, {r + 90, 337},
                format("Schools {}  /  Markets {}  /  Roads {}", s.progress[0], s.progress[1], s.progress[2]),
                gold, .5f, 0, 180);
        if (ended) {
            realmBox({rx, 369, 211, 111});
            ui.text(Small, {r, 391}, "FINAL STANDINGS", gold, 0, 1.2);
            ui.text(Label, {r, 417},
                    s.stats[0].rank == 1 ? "Victory"
                                         : format("Rank {} / {}", s.stats[0].rank, s.stats.size()),
                    paper);
            button(
                {r, 434, 181, 32}, "See results",
                [this] {
                    countryPage = 0;
                    panel = Panel::Census;
                },
                {}, true);
        } else if (news.remaining > 0) {
            realmBox({rx, 369, 211, 111});
            ui.text(Small, {r, 391}, format("DECISION   /   {} MO LEFT", news.remaining), gold, 0, 1.1, 181);
            ui.text(Bold, {r, 416}, news.title, paper, 0, 0, 181);
            button(
                {r, 434, 181, 32}, "Read dispatch", [this] { desk = 7; },
                "Choose a response before the deadline", true);
        } else if (s.canChoose() && !councilRoom()) {
            realmBox({rx, 369, 211, 149});
            ui.text(Small, {r, 392}, "BEFORE YOU BEGIN", gold, 0, 1.1f);
            ui.text(Body, {r, 417}, "Choose any realm to rule.", paper, 0, 0, 181);
            button(
                {r, 434, 181, 32}, "Choose country", [this] { panel = Panel::Census; },
                "Select a country before your first order");
            button(
                {r, 474, 181, 31}, "Draw borders", [this] { openBorders(); },
                "Set founding borders and centres   [Ctrl+B]");
        } else if (!s.chronicle.empty()) {
            realmBox({rx, 369, 211, 103});
            ui.text(Small, {r, 392}, "RECENT NEWS", gold, 0, 1.2);
            for (int i = 0; i < std::min(2, int(s.chronicle.size())); ++i) {
                auto line = s.chronicle[s.chronicle.size() - 1 - i].text;
                if (ui.width(Body, line) > 180) {
                    if (Box{r, 408 + 25.f * i, 181, 24}.has(mouse))
                        hint = line;
                    while (!line.empty() && ui.width(Body, line) > 164)
                        line.pop_back();
                    line += "...";
                }
                ui.text(Body, {r, 420 + 25.f * i}, line, i ? dim : paper);
            }
            registerBox({rx, 369, 211, 103}, [this] { desk = 7; });
        }
    }
    if (desk < 0 || desk >= int(std::size(tabs)))
        return;
    constexpr float x = 14, l = x + 18, w = 343, end = l + w - 36;
    realmBox({x, 121, w, 512});
    ui.rect({x + 6, 127, w - 12, 56}, 0x203545ff);
    ui.rect({x + 5, 183, w - 10, 1}, brass);
    auto heading = [&](string_view title, string_view caption) {
        ui.text(Heading, {l, 148}, title, paper, 0, 0, w - 76);
        ui.text(Small, {l, 172}, caption, gold, 0, 1.05, w - 50);
        button({end - 25, 135, 27, 27}, "X", [this] { desk = -1; }, "Close panel");
    };
    auto row = [&](float y, string_view label, string value, Color color = paper) {
        ui.text(Body, {l, y}, label, dim, 0, 0, 154);
        ui.text(Bold, {end, y}, value, color, 1, 0, 150);
    };
    auto section = [&](float y, string_view title) {
        ui.text(Small, {l, y}, title, gold, 0, 1.25f, 304);
        ui.rect({l, y + 13, 306, 1}, lineColor);
    };
    auto note = [&](float y, string_view label, Color color = dim) {
        ui.text(Body, {l, y}, label, color, 0, 0, 307);
    };
    auto gridButton = [&](int i, float y) -> Box {
        return {l + 156.f * (i % 2), y + 42.f * (i / 2), 150, 36};
    };
    if (desk == 0) {
        heading(string(Planet::name(c.biome)), format("{}   /   PROVINCE {}   /   {}",
                                                      c.owner >= 0 ? nation(c.owner)
                                                      : c.land()   ? "Free land"
                                                                   : "Ocean",
                                                      c.region + 1, Planet::name(c.resource)));
        row(205, "Population", format("{}   /   {}% skill", c.population, c.knowledge));
        row(232, "Soil and forest", format("{}%   /   {}%", c.soil, c.forest));
        row(259, Planet::name(c.weather), format("{} C   {} hPa", c.temperature, c.pressure));
        row(286, "Wind and current", format("{},{}    /    {},{}", c.windX, c.windY, c.currentX, c.currentY));
        row(313, "River and rainfall", format("{}   /   {}%", c.river, c.rain));
        row(340, "Cloud and road", format("{}%   /   {}", c.cloud, c.road ? "Built" : "None"));
        section(373, c.settled ? "TOWN ORDERS" : "LOCAL ORDERS");
        constexpr string_view help[] = {"Found a town and take unclaimed land",
                                        "Connect to the nearest unlinked town",
                                        "Increase crop production and population capacity",
                                        "Improve trade and attract workers",
                                        "Train teachers and improve research",
                                        "Take an unclaimed province on your border",
                                        "Move the capital and the province centre"};
        for (int i = 0; i < 7; i++) {
            auto a = Planet::Action(i);
            bool built = std::array{
                c.settled, false, c.farm, c.market, c.school, c.owner == 0, s.selected == home.capital}[i];
            bool legal = c.land() && c.owner <= 0 && !built && (c.owner == 0 || i == 0 || i == 5) &&
                         (c.settled || i == 0 || i == 2 || i == 5) && Planet::cost(a) <= home.gold;
            button(
                gridButton(i, 399),
                built ? std::array{"Town founded", "Road", "Farm built", "Market built", "School built",
                                   "Owned", "Capital"}[i]
                      : format("{}   {}g", Planet::name(a), Planet::cost(a)),
                [this, a] { action(a); }, built ? "Already built or owned" : help[i], false, legal && !ended);
        }
        button(gridButton(7, 399), "Locate", [this] { place(sim->selected); }, "Focus this location");
        if (c.owner > 0)
            button({l, 576, 306, 36}, "Visit foreign court", [this] { desk = 4; });
        else
            button(
                {l, 576, 306, 36}, "Province government", [this] { desk = 1; },
                "Control, autonomy and local development");
    } else if (desk == 1) {
        heading(format("Province {}", c.region + 1),
                format("ADMINISTRATION   /   {:+}G PER MONTH", govt.revenue));
        if (c.owner != 0) {
            note(220, "Choose a province you govern.", paper);
            note(249, "Settle free land or claim a bordering region.");
            note(274, "Integrate it to ease the cost of expansion.");
            button({l, 302, 306, 38}, "Go to capital", [this] { place(sim->planet.countries[0].capital); });
        } else {
            const auto& area = govt.regions[c.region];
            row(208, "Core status", format("{}%   /   Dev {} of 5", area.core, area.development), gold);
            bar(l, 224, 306, area.core, gold);
            row(252, "Overextension", format("{}%", govt.overextension), govt.overextension ? scarlet : sea);
            row(278, "Control / autonomy", format("{}%   /   {}%", area.control, area.autonomy));
            row(304, "People / capacity",
                format("{}   /   {}", shortNumber(area.population), shortNumber(area.capacity)));
            row(330, "Health / comfort", format("{}   /   {}", area.health, area.comfort));
            row(356, "Safety / prosperity", format("{}   /   {}", area.safety, area.prosperity));
            row(382, "Trade influence", format("{}%   /   charter {}", area.influence, area.charter));
            section(415, format("MONTHLY POWER   +{} ADM   +{} DIP   +{} MIL", govt.gain[0], govt.gain[1],
                                govt.gain[2]));
            for (int i = 0; i < Provinces::actionCount; ++i)
                button(
                    gridButton(i, 442), Provinces::label(i), [this, i] { decree(Office::Province, i); },
                    Provinces::hint(i), false, !ended);
            note(594, area.patrol ? format("Patrol active for {} months", area.patrol)
                                  : "Register new land to make it a core.");
        }
    } else if (desk == 2) {
        heading("Parliament", format("LEGITIMACY  {}%     /     UNREST  {}%", pop.legitimacy, pop.unrest));
        row(205, "Grain / tools", format("{}   /   {}", pop.grainPrice, pop.toolsPrice));
        row(230, "Wellbeing / budget", format("{}%   /   {:+}g", pop.wellbeing, pop.revenue));
        row(255, "Foreign migration", format("+{} in   /   -{} out", pop.arrivals, pop.departures), sea);
        ui.text(Small, {l, 285}, "CABINET", gold, 0, 1.1);
        for (int i = 0; i < 3; i++)
            ui.text(Small, {l + 177.f + i * 64, 285}, std::array{"JOBS", "CLOUT", "TRUST"}[i], gold, 1);
        for (int i = 0; i < 4; i++) {
            float y = 300 + i * 35.f;
            button(
                {l, y, 104, 30}, std::array{"Farmers", "Artisans", "Traders", "Teachers"}[i],
                [this, i] { decree(Office::Society, i); },
                s.society.label(i) + "   /   " + string(Society::hint(i)), pop.cabinet[i], !ended);
            ui.text(Mono, {l + 177, y + 15}, shortNumber(pop.jobs[i]), paper, 1);
            ui.text(Mono, {l + 241, y + 15}, format("{}%", pop.clout[i]), sky, 1);
            ui.text(Mono, {end, y + 15}, format("{}%", pop.approval[i]), pop.approval[i] < 40 ? scarlet : sea,
                    1);
        }
        note(456,
             pop.bill < 0 ? "Gold groups form your cabinet. Choose a law."
                          : format("{}% votes    /    {}% enacted", pop.votes, pop.progress),
             paper);
        bar(l, 472, 306, pop.progress);
        for (int i = 4; i < 8; i++)
            button(
                gridButton(i - 4, 486), s.society.label(i), [this, i] { decree(Office::Society, i); },
                Society::hint(i), i == pop.bill + 4, !ended);
        button(
            {l, 573, 306, 35},
            pop.months ? format("Move town grant   /   {} mo left", pop.months)
                       : "Attract migrants to town   18g",
            [this] { decree(Office::Society, 8); }, Society::hint(8), false, !ended);
    } else if (desk == 3) {
        heading("House " + house.house, format("GENERATION {}   /   CROWN {}   /   {}", house.generation,
                                               house.legitimacy, house.focusName()));
        auto person = [&](const Dynasty::Person& who, float y, string_view role, bool crown) {
            portrait(ui, {l, y, 76, 76}, who, countryTint(p.emblem(0)), crown);
            ui.text(Small, {l + 91, y + 11}, role, gold, 0, 1.2);
            ui.text(Label, {l + 91, y + 34}, format("{}   /   {}   /   {}", who.name, who.age, who.trait()),
                    paper, 0, 0, 213);
            ui.text(Mono, {l + 91, y + 58},
                    format("ADM {}    DIP {}    MIL {}", who.skill(0), who.skill(1), who.skill(2)), sky);
        };
        person(house.ruler, 194, "SOVEREIGN", true);
        person(house.heir, 277, "SUCCESSOR", false);
        row(373, "Consort", house.spouse.name);
        row(398, "Second in line", format("{}   /   {}", house.alternate.name, house.alternate.age));
        row(423, "Heir's marriage", house.partner.name.empty() ? "Unmarried" : house.partner.name, gold);
        auto buff = house.effects();
        note(449,
             format("{:+}g income    {:+} support    {:+} command", buff.income, buff.support, buff.command),
             sea);
        constexpr string_view tips[] = {"An adult heir marries into the selected foreign house",
                                        "Train the heir in the current court focus",
                                        "Swap heirs at a cost of 15 crown legitimacy",
                                        "Cycle treasury, council and army priorities"};
        for (int i = 0; i < 4; i++) {
            auto error = s.dynasty.reason(p, i, c.owner);
            if (i == 0 && c.owner >= 0 && c.owner == st.enemy)
                error = "Make peace before arranging a marriage";
            button(
                gridButton(i, 469), format("{} {}g", Dynasty::name(i), Dynasty::cost(i)),
                [this, i] { decree(Office::Court, i); }, error.empty() ? tips[i] : string_view(error), false,
                error.empty() && !ended);
        }
        note(568, format("Each child inherits one copy from each parent."));
        note(593,
             c.owner > 0 ? format("Visiting House {} of {}", s.dynasty.courts[c.owner].house, nation(c.owner))
                         : "Visit a foreign capital to arrange a marriage.",
             gold);
    } else if (desk == 4) {
        int partner = c.owner > 0 ? c.owner : st.enemy > 0 ? st.enemy : 0;
        auto& court = s.dynasty.courts[partner];
        auto& foreign = p.countries[partner];
        heading(foreign.name, format("HOUSE {}   /   {}", court.house,
                                     partner == 0          ? "HOME"
                                     : partner == st.ally  ? "ALLY"
                                     : partner == st.enemy ? "ENEMY"
                                     : st.pact == partner  ? "PARTNER"
                                                           : "INDEPENDENT"));
        portrait(ui, {l, 193, 78, 78}, court.ruler, countryTint(p.emblem(partner)), true);
        ui.text(Label, {l + 91, 213}, format("{} of {}", court.ruler.name, court.house), paper, 0, 0, 211);
        ui.text(Body, {l + 91, 240},
                format("{} people   /   {} trade", shortNumber(foreign.population), foreign.trade), sky, 0, 0,
                207);
        button(
            gridButton(0, 279), "Countries", [this] { panel = Panel::Census; }, "Select a capital   [Tab]");
        if (s.canChoose() && !councilRoom() && c.owner > 0)
            button(
                gridButton(1, 279), "Rule here",
                [this, id = c.owner] {
                    sim->choose(id);
                    place(sim->selected);
                    desk = 0;
                },
                "Take the throne", true);
        else
            button(gridButton(1, 279), "Marriage", [this] { desk = 3; }, "Visit the court");
        row(339, "Dynastic ally", nation(st.ally));
        row(365, "Trade pact", nation(st.pact), sea);
        row(391, "War",
            st.enemy < 0 ? st.truce ? format("{} mo truce", st.truce) : "At peace"
                         : format("{}   {:+} score", nation(st.enemy), st.score),
            st.enemy < 0 ? paper : scarlet);
        section(420,
                st.reparations ? format("TRIBUTE   /   {} MONTHS LEFT", st.reparations) : "TREATIES AND WAR");
        constexpr Cmd orders[]{Cmd::Pact,  Cmd::War,         Cmd::Peace,
                               Cmd::Annex, Cmd::Reparations, Cmd::Concession};
        for (int i = 0; i < 6; i++)
            buttonOrder(gridButton(i, 445), orders[i]);
        note(590,
             st.enemy >= 0 ? "Hold their land to secure better peace terms."
                           : "Select a foreign realm to negotiate.",
             gold);
    } else if (desk == 5) {
        auto& unit = st.formation(st.selectedForce);
        heading(format("Corps {} of {}", st.selectedForce + 1, st.slots()),
                format("{}   /   {}", Strategy::modelName(unit.model), st.doctrineName()));
        row(205, "Strength / training", format("{}   /   {} of 3", unit.strength, unit.training));
        row(231, "Supply / cohesion",
            unit.strength ? format("{}%   /   {}%", unit.supply, unit.organization) : "No troops", sea);
        bar(l, 246, 306, unit.strength ? unit.supply : 0);
        row(269, "Equipment", format("{}   /   {} lines", st.materiel, st.works));
        row(295, "Offensive",
            unit.assault      ? "Advancing"
            : unit.target < 0 ? "None"
                              : format("{}% ready", unit.planning),
            gold);
        row(321, "Position",
            unit.fortify         ? format("Dug in +{}", unit.digging)
            : !unit.path.empty() ? format("{} hexes left", unit.path.size())
            : unit.cell < 0      ? "Unassigned"
                                 : format("Province {}", p.cells[unit.cell].region + 1));
        constexpr Cmd orders[]{Cmd::Recruit,  Cmd::Train,     Cmd::March,  Cmd::Entrench,
                               Cmd::Next,     Cmd::StandDown, Cmd::Works,  Cmd::Refit,
                               Cmd::Doctrine, Cmd::Plan,      Cmd::Execute};
        for (int i = 0; i < 11; ++i)
            buttonOrder(gridButton(i, 344), orders[i]);
        button(
            gridButton(11, 344), "Locate", [this, id = unit.cell] { place(id); }, "Focus this corps", false,
            unit.cell >= 0);
        note(606,
             !st.era       ? "Industry and battle plans unlock in 1836."
             : st.era == 1 ? "Armour and the third corps unlock in 1936."
                           : "Equipment and food prices affect supply.",
             gold);
    } else if (desk == 6) {
        auto& capital = p.cells[home.capital];
        heading("Academy", format("CAPITAL KNOWLEDGE {}   /   TRADE {}", capital.knowledge, home.trade));
        row(207, "Foundations", format("{} of 3", st.inventions));
        bar(l, 224, 306, st.inventions == 3 ? 100 : st.research);
        ui.text(Bold, {l, 256}, st.invention(), gold, 0, 0, 143);
        buttonOrder({l + 154, 238, 152, 36}, Cmd::Research);
        auto lines = s.academy.lines(p, st, govt, s.year());
        note(300, lines[1], paper);
        bar(l, 318, 306, s.academy.progress, gold);
        for (int i = 0; i < 3; i++) {
            float y = 342 + 84.f * i;
            ui.text(Mono, {l, y}, lines[i + 2], sky, 0, 0, 306);
            button(
                {l, y + 13, 306, 36}, s.academy.label(i), [this, i] { decree(Office::Academy, i); },
                s.academy.hint(i), s.academy.project == i, !ended && s.academy.level[i] < 5);
            ui.text(Small, {l, y + 65}, s.academy.hint(i), dim, 0, 0, 305);
        }
        note(606, "A pact satisfies the trade requirement.");
    } else if (desk == 8) {
        auto& ledger = s.treasury;
        heading("Treasury", format("{} GOLD     /     {:+} LAST MONTH", home.gold, s.netGold));
        auto lines = ledger.lines();
        if (p.ticks < Planet::month)
            lines[5] = "Opening balance  " + to_string(home.gold) + "g";
        for (size_t i = 0; i < lines.size(); ++i)
            note(210 + 28.f * i, lines[i], i == 0 ? gold : paper);
        section(415, "TAXES AND PUBLIC SPENDING");
        for (int i = 0; i < Treasury::actionCount; ++i)
            button(
                gridButton(i, 442), ledger.label(i), [this, i] { decree(Office::Treasury, i); },
                Treasury::hint(i), i > 0 && ledger.spending[i - 1], !ended);
        note(550, "High taxes raise unrest. Spending draws on");
        note(573, "the same treasury that equips the army.");
        note(599, "Surplus funds flow back into the realm.", gold);
    } else {
        heading("Chronicle", format("SINCE {}   /   HOUSE {}", s.opening, house.house));
        float bottom = 200;
        if (news.remaining && !ended) {
            ui.text(Label, {l, 209}, news.title, gold, 0, 0, 306);
            auto text = string_view(news.description);
            float y = 235;
            while (!text.empty()) {
                auto split = text.size();
                while (split > 0 && ui.width(Body, text.substr(0, split)) > 305) {
                    auto pos = text.rfind(' ', split - 1);
                    if (pos == string_view::npos)
                        break;
                    split = pos;
                }
                note(y, text.substr(0, split), paper);
                y += 20;
                text.remove_prefix(std::min(split + 1, text.size()));
            }
            for (int i = 0; i < 2; ++i) {
                button(
                    {l, y, 306, 33}, news.options[i], [this, i] { decree(Office::Decision, i); },
                    news.hints[i], i == 0, !ended);
                ui.text(Small, {l, y + 47}, news.hints[i], sky, 0, 0, 303);
                y += 61;
            }
            note(y + 6, format("Second option applies in {} months.", news.remaining));
            bottom = y + 37;
        } else {
            section(207, ended ? "CAMPAIGN ENDED" : "NATIONAL CHARTER");
            for (int i = 0; i < 3; ++i) {
                int goal = std::array{3, 5, 6}[i];
                row(245 + 32.f * i, std::array{"Schools", "Markets", "Road links"}[i],
                    format("{} / {}", s.progress[i], goal), s.progress[i] >= goal ? sea : paper);
            }
            const auto& score = s.stats[0];
            note(343, format("World rank {}    /    {} points of 500", score.rank, score.score), gold);
            bottom = 376;
        }
        section(bottom, "RECENT EVENTS");
        bottom += 37;
        if (s.chronicle.empty())
            note(bottom, "Your first order will begin the record.");
        for (auto entry = s.chronicle.rbegin(); entry != s.chronicle.rend() && bottom < 610; ++entry) {
            ui.text(Mono, {l, bottom}, format("{:02}.{}", entry->month, entry->year), gold);
            ui.text(Body, {l + 73, bottom}, entry->text, paper, 0, 0, 232);
            bottom += 25;
        }
    }
}
} // namespace globe
