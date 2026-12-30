#include "app.hpp"
#include "world_map.hpp"
#include <algorithm>
#include <format>

namespace globe {
using std::format;
void App::openBorders() {
    if (!offlineWorld || !sim->canEditBorders() || editor || borderDraft)
        return message("Draw borders before the clock starts or the first order");
    // All previews stay private until Apply. The original owns the save slot.
    borderDraft = std::make_unique<Sandbox>(*offlineWorld);
    sim = borderDraft.get();
    previousLayer = sim->layer;
    sim->layer = 1;
    sim->dirty = true;
    paintOwner = 0;
    lastPaint = -1;
    edits.clear();
    cursorEdit = 0;
    noticeUntil = 0;
    hidden = centerTool = painting = false;
    panel = Panel::None;
}
void App::finishBorders(bool keep) {
    if (!borderDraft)
        return;
    if (keep) {
        offlineWorld = std::move(borderDraft);
        offlineWorld->layer = previousLayer;
        offlineWorld->changed = true;
    } else
        borderDraft.reset();
    sim = offlineWorld.get();
    sim->dirty = true;
    painting = false;
    edits.clear();
    cursorEdit = 0;
    if (keep) {
        message(format("Founding map applied   /   {} edited provinces", sim->changedProvinces()));
        checkpoint();
    }
}
void App::paintBorder(vec2 point) {
    if (!borderDraft || std::ranges::any_of(spots, [&](const auto& spot) { return spot.box.has(point); }))
        return;
    auto pos = cam.pick(point);
    if (!pos)
        return;
    int id = cellAt(coords(*pos));
    auto& p = sim->planet;
    int region = p.cells[id].region;
    if (region == lastPaint && !centerTool)
        return;
    lastPaint = region;
    int old = centerTool ? p.centers[region] : p.cells[id].owner;
    int desired = centerTool ? id : paintOwner;
    sim->select(id);
    if (old == desired)
        return;
    auto error = centerTool ? sim->setCenter(id) : sim->paintProvince(id, desired);
    if (!error.empty()) {
        message(error);
        return;
    }
    noticeUntil = 0;
    edits.resize(cursorEdit);
    if (edits.size() >= 256)
        edits.erase(edits.begin());
    edits.push_back({id, old, desired, centerTool});
    cursorEdit = edits.size();
}
void App::reverseBorder(bool redo) {
    if (!borderDraft || (redo ? cursorEdit >= edits.size() : !cursorEdit))
        return;
    const auto& edit = edits[redo ? cursorEdit : cursorEdit - 1];
    int value = redo ? edit.next : edit.previous;
    auto error = edit.center ? sim->setCenter(value) : sim->paintProvince(edit.cell, value);
    if (!error.empty())
        return message(error);
    if (redo)
        ++cursorEdit;
    else
        --cursorEdit;
    sim->select(edit.cell);
    lastPaint = -1;
    noticeUntil = 0;
}
void App::borderUI() {
    auto& p = sim->planet;
    auto screen = [&](int i) {
        int row = i / Planet::w;
        return cam.project(normal((i % Planet::w + .5f + .5f * (row & 1)) * 360 / Planet::w - 180,
                                  90 - (row + .5f) * 180 / Planet::h));
    };
    auto visible = [&](vec2 pt) { return pt.x > 0 && pt.x < width && pt.y > 68 && pt.y < height - 57; };
    if (cam.altitude < 1.6f || centerTool) {
        for (auto id : p.centers) {
            const auto& c = p.cells[id];
            if (!centerTool && !c.land())
                continue;
            if (auto xy = screen(id); xy && visible(*xy)) {
                ui.diamond(*xy, centerTool ? 5 : 3, ink);
                ui.diamond(*xy, centerTool ? 3.5f : 1.75f, c.land() ? paper : rgb(0x9bbdd3));
            }
        }
    }
    for (int i = 0; i < int(p.countries.size()); ++i) {
        auto& state = p.countries[i];
        if (auto pos = screen(state.capital); pos && visible(*pos)) {
            crest(*pos, 12, p.emblem(i));
            if (cam.altitude < 1.8f) {
                ui.rect({pos->x - 34, pos->y + 14, 68, 21}, alpha(ink, 224));
                ui.text(Small, *pos + vec2(0, 24), state.name, paper, .5f, 0, 66);
            }
        }
    }
    panelBox({0, 0, width, 67}, false);
    ui.compass({39, 34}, 26, gold, cam.roll);
    ui.text(Heading, {81, 31}, "Founding map");
    ui.text(Mono, {282, 34},
            format("{} EDITED   /   {} PROVINCES   /   {}", sim->changedProvinces(), p.centers.size(),
                   sim->year()),
            rgb(0x9bbdd3), 0, 0, 410);
    button(
        {width - 466, 13, 91, 41}, "Undo", [this] { reverseBorder(false); }, "Undo one province   [Ctrl+Z]",
        false, cursorEdit > 0);
    button(
        {width - 365, 13, 91, 41}, "Redo", [this] { reverseBorder(true); }, "Redo a province   [Ctrl+Y]",
        false, cursorEdit < edits.size());
    button(
        {width - 264, 13, 101, 41}, "Cancel", [this] { finishBorders(false); }, "Discard this draft   [Esc]");
    button(
        {width - 153, 13, 136, 41}, "Apply map", [this] { finishBorders(true); },
        "Use this starting map   [Enter]", true);
    constexpr float left = 33;
    realmBox({14, 86, 325, 567});
    ui.text(Heading, {left, 117}, "Edit provinces");
    button(
        {left, 145, 137, 37}, "Ownership", [this] { centerTool = false; }, "Change borders on land",
        !centerTool);
    button(
        {left + 148, 145, 139, 37}, "Centres", [this] { centerTool = true; },
        "Reposition the land or sea centre", centerTool);
    ui.text(Small, {left, 207}, centerTool ? "RELOCATE A CENTRE" : "PAINT WITH A COUNTRY", gold, 0, 1.3);
    if (!centerTool) {
        for (int i = 0; i < int(p.countries.size()); ++i) {
            Box box{left + (i % 3) * 97.f, 226 + (i / 3) * 36.f, 92, 32};
            bool on = i == paintOwner;
            Color color = countryTint(p.emblem(i));
            ui.rect(box, on ? color : box.has(mouse) ? rgb(0x304456) : rgb(0x182b39));
            ui.stroke(box, on ? gold : lineColor);
            ui.diamond({box.x + 11, box.y + 16}, 4, on ? ink : color);
            ui.text(Small, {box.x + 21, box.y + 16}, p.countries[i].name, on ? ink : paper, 0, 0, 67);
            registerBox(box, [this, i] {
                paintOwner = i;
                lastPaint = -1;
            });
        }
        button(
            {left, 519, 139, 36}, "Unclaimed",
            [this] {
                paintOwner = -1;
                lastPaint = -1;
            },
            "Free a province that has no town", paintOwner < 0);
        button(
            {left + 148, 519, 139, 36}, "Find capital",
            [this] { place(sim->planet.countries[paintOwner].capital); },
            "Visit the selected country's capital", false, paintOwner >= 0);
        ui.text(Body, {left, 585}, "Drag across land to paint whole provinces.", dim, 0, 0, 288);
        ui.text(Body, {left, 608}, "Capitals stay with their country. A town", paper, 0, 0, 288);
        ui.text(Body, {left, 630}, "must always belong to a realm.", paper);
    } else {
        const auto& selectedCell = p.cells[sim->selected];
        int center = p.centers[selectedCell.region];
        ui.text(Label, {left, 251}, format("Province {}", selectedCell.region + 1), paper);
        ui.text(Body, {left, 285}, selectedCell.land() ? "Land province" : "Sea province", rgb(0x9bbdd3));
        ui.text(Mono, {left, 319}, format("CENTRE   {} / {}", center % Planet::w, center / Planet::w), gold);
        button({left, 350, 287, 40}, "Locate centre", [this, center] { place(center); });
        ui.text(Body, {left, 435}, "Click any hex within a province to move", paper, 0, 0, 285);
        ui.text(Body, {left, 458}, "the diamond that marks its centre.", paper);
        ui.text(Body, {left, 510}, "Capital provinces keep their seat. Move", dim, 0, 0, 285);
        ui.text(Body, {left, 533}, "the capital through Local during play.", dim, 0, 0, 285);
    }
    auto pos = cam.pick(mouse);
    if (pos && mouse.x > 350 && mouse.y > 74 && mouse.y < height - 68) {
        int i = cellAt(coords(*pos));
        auto& here = p.cells[i];
        if (auto xy = screen(i)) {
            ui.circle(*xy, 10, ink, 3);
            ui.circle(*xy, 10, centerTool ? gold : countryTint(p.emblem(paintOwner)), 1.6);
        }
        auto tag = format("Province {}    /    {}    /    {}", here.region + 1,
                          here.owner >= 0 ? p.countries[here.owner].name
                          : here.land()   ? "Unclaimed"
                                          : "Sea",
                          Planet::name(here.biome));
        float w = ui.width(Body, tag) + 32;
        ui.rect({(width - w) / 2, height - 104, w, 33}, alpha(ink, 225));
        ui.text(Body, {width / 2, height - 88}, tag, paper, .5f);
    }
    button({15, height - 64, 100, 43}, "Orbit", [this] { world(); });
    button({125, height - 64, 100, 43}, grid ? "Grid on" : "Grid off", [this] { grid = !grid; });
    button({235, height - 64, 48, 43}, "-", [this] { cam.zoom(.38f); });
    button({293, height - 64, 48, 43}, "+", [this] { cam.zoom(-.38f); });
    ui.text(Body, {width * .57f, height - 42},
            "Right drag or two fingers to rotate    /    Scroll or pinch to zoom", paper, .5f);
}
} // namespace globe
