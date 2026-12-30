#include "app.hpp"
#include <SDL3/SDL_main.h>
#include <fstream>
#include <iostream>
#include <chrono>
#include <algorithm>
#include <format>
#include <filesystem>
#include <memory>
#include <stdexcept>
#include <vector>

namespace globe {
using Clock = std::chrono::steady_clock;
void App::sample(string_view view) {
    if (view == "lineage" || view == "industry" || view == "towns" || view == "goods" || view == "assembly" ||
        view == "columns" || view == "logistics") {
        useEarth = true;
        openingYear = (view == "columns" || view == "logistics") ? 1936 : view == "industry" ? 1836 : 1444;
        createWorld();
        if (!sim)
            throw std::runtime_error("Campaign setup failed");
        if (view == "lineage") {
            desk = 3;
            sim->select(sim->planet.countries[1].capital);
            sim->decree(Sandbox::Office::Court, 0);
            kinSelection = 2;
            panel = Panel::Lineage;
        } else if (view == "goods") {
            desk = -1;
            sim->layer = 3;
        } else if (view == "columns" || view == "logistics") {
            for (int i = 0; i < 3; i++) {
                sim->command(Strategy::Command::Recruit);
                for (int j = 0; j < i; ++j)
                    sim->command(Strategy::Command::Refit);
                sim->command(Strategy::Command::Next);
                sim->step(Planet::month * 2);
            }
            desk = 5;
            supplyLayer = view == "logistics";
        } else {
            sim->apply(Planet::Action::Farm);
            sim->apply(Planet::Action::School);
            sim->step(Planet::month * 3);
            desk = view == "assembly" ? 2 : 0;
            cam.altitude = cam.target = .44f;
        }
        noticeUntil = 0;
        return;
    }
    if (view == "landscape" || view == "inland") {
        useEarth = true;
        createWorld();
        if (!sim)
            throw std::runtime_error("Terrain capture unavailable");
        desk = -1;
        sim->layer = 0;
        if (view == "inland") {
            cam.lon = 14.f;
            cam.lat = 46.f;
            sim->select(cellAt({cam.lon, cam.lat}));
        }
        cam.altitude = cam.target = .39f;
        return;
    }
    if (view == "winds" || view == "currents" || view == "migration" || view == "watershed") {
        useEarth = true;
        createWorld();
        if (!sim)
            throw std::runtime_error("Map overlay unavailable");
        desk = -1;
        if (view == "migration") {
            sim->select(sim->planet.countries[1].capital);
            sim->command(Strategy::Command::Pact);
            place(sim->planet.countries[0].capital);
            sim->step(Planet::month * 18);
            sim->layer = 4;
            cam.altitude = cam.target = .74f;
        } else if (view == "watershed") {
            sim->layer = 0;
            grid = 2;
            cam.altitude = cam.target = .37f;
        } else {
            world();
            cam.altitude = cam.target = 2.19f;
            sim->layer = 2;
            vectors = view == "winds" ? 1 : 2;
        }
        noticeUntil = 0;
        return;
    }
    if (view == "far" || view == "continent" || view == "surface" || view == "date-line" ||
        view == "generated-survey") {
        if (view == "far" || view == "continent") {
            atlas();
            cam.lon = 18;
            cam.lat = 13;
            cam.altitude = cam.target = view == "far" ? 28.f : 2.7f;
        } else {
            useEarth = view != "generated-survey";
            createWorld();
            if (!sim)
                throw std::runtime_error("Survey world unavailable");
            desk = -1;
            grid = 2;
            if (useEarth)
                selectCell(view == "date-line" ? vec2(180.f, -16.f) : vec2(14.75f, 46.30f), true);
            cam.altitude = cam.target = useEarth ? .032f : .58f;
        }
        noticeUntil = 0;
        return;
    }
    if (view == "borders" || view == "centres") {
        useEarth = true;
        openingYear = 1444;
        createWorld();
        openBorders();
        centerTool = view == "centres";
        cam.altitude = cam.target = 1.38f;
        return;
    }
    constexpr std::array<string_view, 9> desks{"realm", "province", "politics", "family", "diplomacy",
                                               "corps", "academy",  "dispatch", "budget"};
    if (auto tab = std::find(desks.begin(), desks.end(), view); tab != desks.end()) {
        useEarth = true;
        openingYear = view == "corps" || view == "academy" ? 1936 : 1444;
        createWorld();
        if (!sim)
            throw std::runtime_error("Unable to initialise grand campaign");
        desk = int(tab - desks.begin());
        if (view == "budget")
            sim->step(Planet::month * 3);
        if (view == "diplomacy")
            place(sim->planet.countries[1].capital);
        if (view == "realm") {
            cam.altitude = cam.target = 1.16f;
        } else if (view == "corps") {
            sim->command(Strategy::Command::Recruit);
            sim->command(Strategy::Command::Refit);
            sim->command(Strategy::Command::Refit);
            sim->command(Strategy::Command::Train);
            sim->command(Strategy::Command::Entrench);
            sim->step(Planet::month * 3);
        } else if (view == "politics") {
            sim->decree(Sandbox::Office::Society, 2);
            sim->decree(Sandbox::Office::Society, 6);
            sim->step(Planet::month * 3);
        } else if (view == "dispatch") {
            sim->step(Planet::month * 5);
        } else if (view == "academy") {
            sim->apply(Planet::Action::School);
            sim->step(Planet::month * 17);
            sim->decree(Sandbox::Office::Academy, 0);
            sim->step(Planet::month * 3);
        }
        noticeUntil = 0;
    } else if (view == "editor" || view == "strategy" || view == "census") {
        useEarth = false;
        createWorld();
        if (view == "editor")
            openEditor();
        else {
            command(Strategy::Command::Recruit);
            command(Strategy::Command::Research);
            sim->step(Planet::month * 2);
            if (view == "census")
                panel = Panel::Census;
        }
    } else if (view == "create")
        showSetup();
    else if (view == "earth" || view == "planet" || view == "weather" || view == "district") {
        useEarth = view == "earth";
        createWorld();
        if (!sim)
            throw std::runtime_error("Unable to initialize simulated world");
        if (view == "planet")
            sim->layer = 0;
        if (view == "weather")
            sim->layer = 2;
        if (view != "district")
            world();
    } else if (view == "council" || view == "council-lobby") {
        hostYear = 1936;
        demoRoom(view == "council");
    } else if (view == "lobby" || view == "online") {
        hostYear = 0;
        demoRoom(view == "online");
    } else if (view == "multiplayer")
        multiplayer();
    else if (view == "title")
        home();
    else if (view == "resume") {
        home();
        canResume = true;
    } else if (view == "andes") {
        home();
        choice = 5;
    } else if (view == "seafloor") {
        atlas();
        layer = 3;
        cam.lon = -31;
        cam.lat = 15;
        cam.altitude = cam.target = 1.38f;
        mouse = {width * .53f, height * .6f};
    } else if (view == "atlas")
        atlas();
    else if (view == "survey" || view == "hex") {
        mouse = {594, 365};
        atlas();
        cam.lon = 14.75;
        cam.lat = 46.3;
        cam.altitude = cam.target = view == "hex" ? .042f : .009f;
        grid = view == "hex" ? 2 : 1;
    } else {
        start();
        if (view == "world")
            world();
        if (view == "ledger")
            panel = Panel::Ledger;
        if (view == "help")
            panel = Panel::Help;
        if (view == "menu")
            panel = Panel::Menu;
        if (view == "defeat") {
            while (!game.over)
                game.endTurn();
            panel = Panel::Result;
        }
        if (view == "trade") {
            focus(1);
            order(Order::Settle);
            focus(0);
            order(Order::Market);
            advance();
            focus(4);
        }
    }
}
void App::benchmark(int frames) {
    gpu.sync(false);
    int w, h;
    SDL_GetWindowSizeInPixels(window, &w, &h);
    std::cout << w << " x " << h << " VSync " << (gpu.vsync ? "on" : "off") << '\n';
    for (string_view scene :
         {"atlas", "campaign", "survey", "hover", "pan", "hex", "realm", "politics", "corps"}) {
        sample(scene == "pan" ? "survey" : scene);
        int step = 0;
        auto draw = [&] {
            if (scene == "hover")
                mouse = {width * .32f + float(step++ % 620), height * .52f};
            else if (scene == "pan")
                cam.lon = std::remainder(cam.lon + .11f, 360.f);
            else if (mode == Mode::Atlas)
                cam.lon = std::remainder(cam.lon + cam.altitude * .14f, 360.f);
            else
                cam.lon += .028f;
            frame(1.f / 120);
        };
        for (int i = 0; i < 180; i++)
            draw();
        gpu.wait();
        std::vector<double> times;
        times.reserve(frames);
        int submitted = gpu.submitted;
        auto start = Clock::now(), last = start;
        for (int i = 0; i < frames; i++) {
            draw();
            auto now = Clock::now();
            times.push_back(std::chrono::duration<double, std::milli>(now - last).count());
            last = now;
        }
        gpu.wait();
        if (gpu.submitted - submitted != frames)
            throw std::runtime_error("Swapchain unavailable during benchmark");
        double total = std::chrono::duration<double>(Clock::now() - start).count();
        std::ranges::sort(times);
        std::cout << std::format(
            "{} | {} frames | {:.1f} fps | mean {:.3f} ms | p95 submit {:.3f} ms | p99 {:.3f} ms\n", scene,
            frames, frames / total, total * 1000 / frames, times[frames * 95 / 100],
            times[frames * 99 / 100]);
    }
}
void App::smoke() {
    auto require = [](bool pass, string_view what) {
        if (!pass)
            throw std::runtime_error(std::string("UI test: ") + std::string(what));
    };
    auto press = [&](float x, float y) {
        SDL_Event e{};
        e.type = SDL_EVENT_MOUSE_BUTTON_DOWN;
        e.button.button = SDL_BUTTON_LEFT;
        e.button.x = x * scale;
        e.button.y = y * scale;
        e.button.clicks = 1;
        event(e);
        frame(.016f);
    };
    frame(.016f);
    require(idleTimeout() < 0, "idle menu waits for input");
    message("Idle timeout check");
    require(idleTimeout() > 0, "transient notices only wake on expiry");
    noticeUntil = 0;
    for (int era : {1, 2, 0}) {
        press(width * .063f + 57 + 121.f * era, height / 2 - 15);
        require(panel == Panel::Create && openingYear == std::array{1444, 1836, 1936}[era], "era shortcut");
        key(SDLK_ESCAPE);
        frame(.016f);
    }
    press(width * .063f + 167, height / 2 - 67);
    require(panel == Panel::Create, "grand campaign setup");
    key(SDLK_ESCAPE);
    frame(.016f);
    press(width * .063f + 167, height / 2 + 164);
    require(mode == Mode::Campaign, "begin campaign");
    auto riga = cam.project(map.ports[1]);
    require(bool(riga), "Riga visible");
    press(riga->x, riga->y);
    require(selected == 1, "click Riga marker");
    press(110, 260);
    require(game.ports[1].owner == 0 && game.nations[0].gold == 53, "settle Riga");
    press(89, 498);
    require(selected == 0, "return via connected port");
    press(110, 260);
    require(game.ports[0].market == 1 && game.actions == 0, "build market");
    press(width - 100, height - 55);
    require(game.year == 1501 && game.nations[0].gold == 51, "collect income");
    press(width - 150, 35);
    require(panel == Panel::Ledger, "standings");
    key(SDLK_ESCAPE);
    key(SDLK_R);
    frame(.016f);
    require(cam.project(normal(18.06, 59.33)).has_value() && cam.project(normal(18.42, -33.92)).has_value(),
            "world view");
    auto before = cam.project(map.ports[0]);
    require(bool(before), "Gdansk visible from world view");
    mouse = *before;
    SDL_Event wheel{};
    wheel.type = SDL_EVENT_MOUSE_WHEEL;
    wheel.wheel.y = 3;
    event(wheel);
    for (int i = 0; i < 18; i++)
        frame(.05f);
    auto after = cam.project(map.ports[0]);
    require(after && glm::distance(*before, *after) < 2, "wheel zoom stays on Gdansk");
    key(SDLK_H);
    frame(.016f);
    key(SDLK_ESCAPE);
    key(SDLK_ESCAPE);
    frame(.016f);
    key(SDLK_ESCAPE);
    require(map.elevation({-150, 0}) < -2500 && map.elevation({86.9f, 28.f}) > 3800,
            "GEBCO orientation and units");
    require(map.isLand(Hex::at({21.01f, 52.23f})) && !map.isLand(Hex::at({-147.f, 0.f})),
            "land and ocean masks");
    // Exercise reuse, invalidation, wrapped reads, and near-pole clamping.
    if (gpu.fullDetail) {
        sample("survey");
        frame(.016f);
        for (auto point : {vec2(179.96f, 0), vec2(-179.92f, 89.98f), vec2(-35, -89.98f)}) {
            cam.lon = point.x;
            cam.lat = point.y;
            frame(.016f);
            auto deadline = SDL_GetTicks() + 5000;
            while (gpu.streaming() && SDL_GetTicks() < deadline) {
                SDL_Delay(1);
                frame(.016f);
            }
            require(gpu.fullDetail && !gpu.streaming(), "stream terrain patch");
            frame(.016f);
        }
    }
    for (auto view : {"survey", "hex", "atlas", "seafloor", "trade", "world", "title"}) {
        sample(view);
        frame(.016f);
    }
#ifndef GLOBE_OFFLINE
    demoRoom(true);
    require(!client->mayAct() && game.ports[13].market == 1, "hosted game turn");
    home();
    sample("council");
    require(sim && sim->planet.ticks == Planet::month && !offlineWorld && sim->strategy.strength() == 24,
            "hosted council");
    key(SDLK_SPACE);
    openEditor();
    require(!editor && sim->planet.speed == 15, "council clock and editor are server-controlled");
    home();
    require(!sim && !online(), "council cleanup");
    hostYear = 0;
#endif
    showSetup();
    useEarth = false;
    createWorld();
    require(sim && sim->planet.speed == 15, "paused sandbox");
    frame(.016f);
    sim->planet.speed = 0;
    require(idleTimeout() == 1000 && idleTimeout(43) == 957, "slow clock deadline");
    idleClock(.375);
    require(!sim->planet.ticks && idleTimeout() == 625, "fractional clock wait");
    idleClock(.625);
    require(sim->planet.ticks == 1, "one second at minimum speed");
    sim->planet.speed = 14;
    require(idleTimeout() == 16, "clock-only redraw rate");
    panel = Panel::WorldMenu;
    idleClock(1.);
    require(sim->planet.ticks == 1, "paused menu");
    panel = Panel::None;
    sim->planet.speed = 15;
    action(Planet::Action::School);
    require(sim->planet.cells[sim->selected].school, "build school");
    changeSpeed(0);
    frame(.05f);
    require(sim->planet.ticks > 0, "simulation clock");
    for (int id = 0; id < 5; id++) {
        key(SDLK_G);
        frame(.016f);
    }
    command(Strategy::Command::Recruit);
    require(sim->strategy.army.strength == 24, "recruitment");
    key(SDLK_TAB);
    frame(.016f);
    require(panel == Panel::Census, "country ledger");
    key(SDLK_ESCAPE);
    openEditor();
    frame(.016f);
    auto previousHeight = editor->heights;
    editor->brush = Editor::Brush::Lower;
    paintAt(cam.center);
    require(editor->heights != previousHeight && editor->undo() && editor->heights == previousHeight,
            "edit and undo");
    require(editor->redo(), "redo");
    buildMap();
    require(!editor && sim && !sim->original.empty(), "build custom world");
    frame(.016f);
    home();
    useEarth = true;
    createWorld();
    require(sim && sim->planet.cells[Planet::index(285, 53)].land(), "Earth simulation");
    frame(.016f);
    home();
    gpu.wait();
    sample("winds");
    frame(.016f);
    press(width * .5f + 193, height - 100);
    require(vectors == 2, "current overlay");
    press(width * .5f - 12, height - 100);
    require(vectors == 0, "weather only");
    home();
    sample("migration");
    frame(.016f);
    require(!sim->society.movement.empty() && migrations, "population movement overlay");
    press(width * .5f + 150, height - 100);
    require(!migrations, "toggle migration");
    home();
    sample("watershed");
    frame(.016f);
    int river = -1;
    for (int id = 0; id < Planet::size; ++id)
        if (sim->planet.cells[id].land() && sim->planet.cells[id].river &&
            sim->planet.cells[id].downstream >= 0) {
            river = id;
            break;
        }
    require(river >= 0, "river basin");
    place(river);
    frame(.016f);
    int next = sim->planet.cells[river].downstream;
    press(width - 112, 586);
    require(sim->selected == next, "drainage navigation");
    home();
    sample("surface");
    frame(.016f);
    auto startPin = surveyed();
    require(grid == 2 && Hex::at(startPin).id() == Hex::at({14.75f, 46.30f}).id(), "earth survey pin");
    auto newPin = cam.pick(cam.center + vec2(-60, 26));
    require(newPin.has_value(), "survey pick");
    press(cam.center.x - 60, cam.center.y + 26);
    require(glm::distance(surveyed(), coords(*newPin)) < .001f && cellAt(surveyed()) == sim->selected,
            "survey selection");
    press(width - 168, 541);
    require(cam.target == .76f, "regional scale");
    press(width - 75, 541);
    require(cam.target == .032f, "survey scale");
    key(SDLK_L);
    require(!grid, "survey close");
    key(SDLK_L);
    key(SDLK_L);
    require(grid == 2, "survey cycle");
    home();
    sample("realm");
    frame(.016f);
    press(width - 114, 490);
    require(borderDraft && sim != offlineWorld.get(), "border preview");
    int free = -1;
    for (int id : sim->planet.centers) {
        const auto& cell = sim->planet.cells[id];
        if (cell.land() && cell.owner < 0 && id > Planet::w * 20 && id < (Planet::h - 20) * Planet::w) {
            free = id;
            break;
        }
    }
    require(free >= 0, "available province");
    place(free);
    frame(.016f);
    press(cam.center.x, cam.center.y);
    require(sim->changedProvinces() == 1 && sim->planet.cells[free].owner == 0 &&
                offlineWorld->planet.cells[free].owner < 0,
            "paint preview");
    press(width - 420, 30);
    require(sim->changedProvinces() == 0 && sim->planet.cells[free].owner < 0, "border undo");
    press(width - 323, 30);
    require(sim->changedProvinces() == 1, "border redo");
    key(SDLK_ESCAPE);
    require(!borderDraft && sim == offlineWorld.get() && sim->planet.cells[free].owner < 0,
            "discard founding edits");
    openBorders();
    frame(.016f);
    press(cam.center.x, cam.center.y);
    key(SDLK_RETURN);
    require(!borderDraft && sim == offlineWorld.get() && sim->planet.cells[free].owner == 0, "apply draft");
    frame(.016f);
    press(width - 114, 445);
    require(panel == Panel::Census, "country selector");
    key(SDLK_ESCAPE);
    auto& p = sim->planet;
    int newCapital = p.countries[1].capital;
    place(newCapital);
    frame(.016f);
    auto tab = [&](int i) {
        press(74 + i * 104.f, 90);
        require(desk == i, "desk change");
    };
    tab(4);
    press(238, 297);
    require(p.countries[0].capital == newCapital && sim->canChoose(), "switch country");
    tab(2);
    press(84, 385);
    require(sim->society.states[0].cabinet[2] && !sim->canChoose(), "add merchants");
    press(236, 546);
    require(sim->society.states[0].bill == 3, "school bill");
    for (int i = 0; i < 5; i++)
        press(width - 66, height - 47);
    require(sim->petition.remaining == 4 && desk == 7, "dispatch arrival");
    press(151, 350);
    require(!sim->petition.remaining, "decision");
    tab(3);
    press(240, 527);
    require(sim->dynasty.courts[0].focus == 1, "court focus");
    press(160, 570);
    require(panel == Panel::Lineage && kinSelection == 2, "inspect heir");
    press((width - 1080) * .5f + 159, (height - 656) * .5f + 194);
    require(kinSelection == 0, "select sovereign");
    key(SDLK_ESCAPE);
    frame(.016f);
    require(panel == Panel::None && desk == 3, "leave family tree");
    tab(5);
    press(88, 361);
    require(sim->strategy.strength() == 24, "raise troops via military desk");
    tab(6);
    press(250, 258);
    require(sim->strategy.studying, "start research");
    tab(1);
    press(240, 503);
    require(sim->provinces.regions[p.cells[sim->selected].region].development == 1, "develop province");
    tab(8);
    press(99, 457);
    require(sim->treasury.tax == 2, "tax policy");
    int heldCell = sim->selected;
    press(width - 219 + 197 * .75f, height - 201 + 49);
    require(std::abs(cam.lon - 90) < .1f && std::abs(cam.lat) < .1f && sim->selected == heldCell,
            "navigate without issuing an order");
    home();
    sample("corps");
    frame(.016f);
    press(185, 607);
    require(logisticsMap(), "supply map");
    frame(.016f);
    press(width * .5f - 322 + 106 + 44, height - 46);
    require(!logisticsMap() && sim->layer == 1, "restore political layer");
    press(82, 443);
    require(sim->strategy.selectedForce == 1 && sim->strategy.army.model == 2, "armour and multiple corps");
    home();
    sample("columns");
    frame(.016f);
    press(cam.center.x + 81, cam.center.y + 8);
    require(sim->strategy.selectedForce == 1 && desk == 5, "pick a stacked corps");
    home();
    sample("goods");
    frame(.016f);
    key(SDLK_N);
    key(SDLK_T);
    require(!labels && !routes, "map visibility switches");
    key(SDLK_N);
    key(SDLK_T);
    home();
    sample("inland");
    frame(.016f);
    home();
    gpu.wait();
    std::cout << "Interactive checks passed\n";
}
// App bundles and native packages can be read-only. Source checkouts keep
// their original portable saves, installed copies use per-user storage.
std::filesystem::path gamePaths(bool test) {
    namespace fs = std::filesystem;
#if !defined(SDL_PLATFORM_ANDROID)
    auto base = SDL_GetBasePath();
    if (!base)
        throw std::runtime_error(SDL_GetError());
    fs::current_path(fs::path(reinterpret_cast<const char8_t*>(base)));
    if (test)
        return {};
#if !defined(__APPLE__) && !defined(_WIN32)
    if (!fs::exists(".data/installed"))
        return {};
#endif
#endif
    std::unique_ptr<char, decltype(&SDL_free)> pref(SDL_GetPrefPath("Gyerchak", "Globe"), SDL_free);
    if (!pref)
        throw std::runtime_error(SDL_GetError());
    auto root = fs::path(reinterpret_cast<const char8_t*>(pref.get()));
#if defined(SDL_PLATFORM_ANDROID)
    // APK assets are streams. Materialize files used by std::ifstream and
    // FreeType once per release, publishing the version marker last.
    auto data = root / "runtime";
    std::array<char, 1048576 / 8> chunk;
    auto extract = [&](const char* name) {
        std::unique_ptr<SDL_IOStream, decltype(&SDL_CloseIO)> in(SDL_IOFromFile(name, "rb"), SDL_CloseIO);
        if (!in)
            throw std::runtime_error(std::string("APK asset ") + name + " unavailable");
        auto path = data / name;
        fs::create_directories(path.parent_path());
        auto tmp = path.string() + ".tmp";
        std::ofstream out(tmp, std::ios::binary);
        auto left = SDL_GetIOSize(in.get());
        if (left <= 0)
            throw std::runtime_error("Missing APK data");
        while (left > 0) {
            auto n = SDL_ReadIO(in.get(), chunk.data(), std::min<size_t>(left, chunk.size()));
            if (!n || !out.write(chunk.data(), n))
                throw std::runtime_error("Unable to extract APK data");
            left -= n;
        }
        out.close();
        if (!out)
            throw std::runtime_error("Insufficient storage");
        fs::rename(tmp, path);
    };
    char* version = static_cast<char*>(SDL_LoadFile(".data/installed", nullptr));
    if (!version)
        throw std::runtime_error("Missing build version");
    std::string expected(version), current;
    SDL_free(version);
    std::getline(std::ifstream(data / ".data/installed"), current);
    constexpr const char* files[] = {
        ".data/earth.map",           ".shaders/planet.frag.spv", ".shaders/planet.vert.spv",
        ".shaders/ui.frag.spv",      ".shaders/ui.vert.spv",     "assets/fonts/Regular.ttf",
        "assets/fonts/Bold.ttf",     "assets/fonts/Serif.ttf",   "assets/fonts/Mono.ttf",
        "assets/art/landscapes.png", ".data/installed"};
    if (current != expected ||
        std::ranges::any_of(files, [&](auto name) { return !fs::exists(data / name); })) {
        for (auto name : files)
            extract(name);
    }
    fs::current_path(data);
#endif
    return root;
}
} // namespace globe

int main(int argc, char** argv) {
    try {
        std::string view = "title", shot;
        int w = 1440, h = 864, frames = 0;
        bool debug = false, smoke = false, multiplayer = false;
        std::filesystem::path join;
        int profile = 0;
        for (int i = 1; i < argc; i++) {
            std::string a = argv[i];
            if (a == "--multiplayer")
                multiplayer = true;
            else if (a == "--join-file" && i + 1 < argc)
                join = std::filesystem::absolute(argv[++i]);
            else if (a == "--profile" && i + 1 < argc) {
                profile = std::stoi(argv[++i]);
                if (profile < 1 || profile > 6)
                    throw std::invalid_argument("Choose a profile from 1 to 6");
            } else if (a == "--validate")
                debug = true;
            else if (a == "--smoke")
                smoke = true;
            else if (a == "--benchmark" && i + 1 < argc)
                frames = std::clamp(std::stoi(argv[++i]), 50, 5000);
            else if (a == "--capture" && i + 2 < argc) {
                view = argv[++i];
                shot = std::filesystem::absolute(argv[++i]).string();
            } else if (a == "--size" && i + 2 < argc) {
                w = std::clamp(std::stoi(argv[++i]), 960, 7680);
                h = std::clamp(std::stoi(argv[++i]), 540, 4320);
            } else
                throw std::runtime_error("Usage: Globe [--multiplayer | --join-file PATH] [--profile N] "
                                         "[--validate] [--size W H] [--smoke | --benchmark "
                                         "frames | --capture view out.png]");
        }
        auto initStart = globe::Clock::now();
        bool test = smoke || frames || !shot.empty();
        if (!SDL_Init(SDL_INIT_VIDEO))
            throw std::runtime_error(SDL_GetError());
        struct Cleanup {
            ~Cleanup() { SDL_Quit(); }
        } cleanup;
        auto storage = globe::gamePaths(test);
        SDL_SetHint(SDL_HINT_TOUCH_MOUSE_EVENTS, "0");
        SDL_SetHint(SDL_HINT_MOUSE_TOUCH_EVENTS, "0");
#ifdef __APPLE__
        SDL_WindowFlags flags = SDL_WINDOW_METAL;
#else
        SDL_WindowFlags flags = SDL_WINDOW_VULKAN;
#endif
#if defined(SDL_PLATFORM_IOS) || defined(SDL_PLATFORM_ANDROID)
        flags |= SDL_WINDOW_FULLSCREEN;
#else
        flags |= SDL_WINDOW_RESIZABLE;
#endif
        if (test)
            flags |= SDL_WINDOW_NOT_FOCUSABLE | SDL_WINDOW_BORDERLESS;
        std::unique_ptr<SDL_Window, decltype(&SDL_DestroyWindow)> window(
            SDL_CreateWindow("Globe  /  Crowns & Countries", w, h, flags), SDL_DestroyWindow);
        if (!window)
            throw std::runtime_error(SDL_GetError());
        SDL_SetWindowMinimumSize(window.get(), 960, 540);
        globe::App app(window.get(), debug, test, storage);
        if (profile)
            app.profile /= "player-" + std::to_string(profile);
        if (!test) {
            if (!join.empty())
                app.joinFile(join);
            else if (multiplayer)
                app.multiplayer();
        }
        if (smoke) {
            app.smoke();
            return 0;
        }
        if (frames) {
            app.frame(0);
            std::cout << std::format(
                "Startup to first submit {:.1f} ms\n",
                std::chrono::duration<double, std::milli>(globe::Clock::now() - initStart).count());
            app.benchmark(frames);
            return 0;
        }
        if (!shot.empty()) {
            app.sample(view);
            for (int i = 0; i < 6; i++) {
                SDL_PumpEvents();
                app.frame(.016f);
                SDL_Delay(12);
            }
            auto deadline = SDL_GetTicks() + 5000;
            while (app.streaming() && SDL_GetTicks() < deadline) {
                SDL_Delay(1);
                app.frame(0);
            }
            app.frame(0, shot);
            return 0;
        }
        using namespace std::chrono;
        auto previous = globe::Clock::now(), sample = previous;
        int count = 0;
        bool first = true;
        while (!app.quit) {
            SDL_Event e;
            const bool networkChanged = app.network();
            auto sinceFrame = duration_cast<milliseconds>(globe::Clock::now() - previous).count();
            if (int timeout = app.idleTimeout(int(std::min<int64_t>(sinceFrame, 1000)));
                !first && !networkChanged && timeout != 0) {
                // Check the socket while idle without redrawing the whole board on every poll.
                bool polling = app.online() && (timeout < 0 || timeout > 25);
                if (polling)
                    timeout = 25;
                bool minimized = SDL_GetWindowFlags(window.get()) & SDL_WINDOW_MINIMIZED;
                bool input = timeout < 0 ? SDL_WaitEvent(&e) : SDL_WaitEventTimeout(&e, timeout);
                if (!input && polling)
                    continue;
                auto woke = globe::Clock::now();
                if (!minimized)
                    app.idleClock(duration<double>(woke - previous).count());
                previous = woke;
                if (input)
                    app.event(e);
            }
            auto begin = globe::Clock::now();
            while (SDL_PollEvent(&e))
                app.event(e);
            if (SDL_GetWindowFlags(window.get()) & SDL_WINDOW_MINIMIZED) {
                if (SDL_WaitEventTimeout(&e, app.online() ? 25 : 250))
                    app.event(e);
                previous = globe::Clock::now();
                continue;
            }
            float dt = std::min(duration<float>(begin - previous).count(), .075f);
            previous = begin;
            app.frame(dt);
            first = false;
            ++count;
            if (auto t = duration<float>(begin - sample).count(); t >= .5f) {
                app.fps = count / t;
                count = 0;
                sample = begin;
            }
            int limit = SDL_GetWindowFlags(window.get()) & SDL_WINDOW_INPUT_FOCUS ? app.cap : 10;
            if (limit) {
                auto sleep =
                    1000000000LL / limit - duration_cast<nanoseconds>(globe::Clock::now() - begin).count();
                if (sleep > 0)
                    SDL_DelayPrecise(sleep);
            }
        }
        return 0;
    } catch (const std::exception& e) {
        std::cerr << "Globe: " << e.what() << '\n';
        return 1;
    }
}
