#include "app.hpp"
#include "world_map.hpp"
#include <algorithm>
#include <fstream>
#include <format>
#include <iostream>
#include <stdexcept>
#include <numbers>
namespace globe {
using std::format;
using std::string;
using std::to_string;
App::App(SDL_Window* w, bool debug, bool test, net::Path root)
    : window(w), storage(std::move(root)), autosave(storage / "saves/voyage.sav"),
      manualsave(storage / "saves/charter.sav"), hosted(storage / "saves/hosted"),
      lastInvitation(storage / "saves/last-invite.txt"), map(game), gpu(w, ui, map, debug), quiet(test) {
    profile = storage / "saves/online";
    if (!quiet) {
        std::filesystem::create_directories(storage / "saves");
        canResume = std::filesystem::exists(autosave);
        hasSave = std::filesystem::exists(manualsave);
        settings(false);
        if (SDL_InitSubSystem(SDL_INIT_AUDIO)) {
            SDL_AudioSpec spec{SDL_AUDIO_F32, 1, 48000};
            audio = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, nullptr, nullptr);
            if (audio)
                SDL_ResumeAudioStreamDevice(audio);
        }
    }
    pointer = SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_POINTER);
    normalCursor = SDL_GetDefaultCursor();
}
App::~App() {
    if (borderDraft)
        finishBorders(false);
    if (offlineWorld && sim->changed && !quiet)
        saveWorld(true);
    if (!quiet)
        settings(true);
    if (audio)
        SDL_DestroyAudioStream(audio);
    if (pointer)
        SDL_DestroyCursor(pointer);
}
void App::settings(bool write) {
    if (write) {
        std::ofstream out(storage / "settings.cfg");
        out << cap << " " << gpu.vsync << " " << relief << " " << routes << " " << labels << '\n';
    } else {
        bool sync = true;
        if (std::ifstream(storage / "settings.cfg") >> cap >> sync >> relief >> routes >> labels) {
            relief = std::clamp(relief, 0.f, 6.f);
            if (cap != 60 && cap != 120 && cap != 0)
                cap = 0;
            if (!sync)
                gpu.sync(false);
        }
    }
}
void App::sound(bool resolve) {
    if (!audio || SDL_GetAudioStreamQueued(audio) > 24000)
        return;
    std::array<float, 7200> data{};
    for (int i = 0; i < int(data.size()); i++) {
        float t = i / 48000.f;
        data[i] = .12f * std::sin((resolve ? 2900.f : 4900.f) * t + 2 * std::sin(t * 620.f)) *
                  std::exp(-t * (resolve ? 36.f : 95.f));
    }
    SDL_PutAudioStreamData(audio, data.data(), sizeof(data));
}
void App::message(string s) {
    notice = std::move(s);
    noticeUntil = SDL_GetTicks() + 3000;
}
void App::gridMode() {
    if (sim && sim->grand() && !borderDraft && !editor) {
        grid = (grid + 1) % 3;
        surveyPin.reset();
        if (grid == 1)
            message("Strategic hexes   /   Press L again for survey");
        if (grid == 2)
            message("Select a point to survey   /   Double-click for detail");
        return;
    }
    grid = (grid + 1) % 3;
    if (grid == 1)
        message("Survey grid   /   Zoom in to see individual cells");
    if (grid == 2)
        message("Legacy hexes   /   Zoom in to inspect land and sea IDs");
}
void App::focus(int id, bool move) {
    selected = id;
    if (!move)
        return;
    wheelAnchor.reset();
    auto& p = game.ports[id];
    cam.lon = p.lon;
    cam.lat = p.lat;
    cam.pan = {};
    cam.roll = 0;
    cam.altitude = cam.target = .44f;
}
void App::world() {
    cam = Camera{};
    if (sim) {
        int id = sim->planet.countries[0].capital;
        cam.lon = (id % Planet::w + .5f) * 360 / Planet::w - 180;
        cam.lat = std::clamp(90 - (id / Planet::w + .5f) * 180 / Planet::h, -35.f, 35.f);
        cam.altitude = cam.target = 2.57f;
    }
    wheelAnchor.reset();
}
void App::home() {
    if (borderDraft)
        finishBorders(false);
    if (offlineWorld && sim->changed && !quiet) {
        saveWorld();
        if (sim->changed) {
            sim->planet.speed = 15;
            panel = Panel::None;
            return;
        }
    }
    editor.reset();
    sim = nullptr;
    supplyLayer = false;
    offlineWorld.reset();
    overviewDirty = true;
    leaveRoom();
    mode = Mode::Title;
    panel = Panel::None;
    hidden = false;
    grid = 0;
    layer = 0;
    world();
    noticeUntil = 0;
}
void App::start() {
    game = Game(choice);
    mode = Mode::Campaign;
    panel = Panel::None;
    hidden = false;
    layer = 1;
    grid = 0;
    focus(game.nations[choice].home);
    save(false);
}
void App::atlas() {
    mode = Mode::Atlas;
    panel = Panel::None;
    world();
    hidden = false;
    layer = 0;
    grid = 0;
}
void App::save(bool manual) {
    if (quiet || client || mode != Mode::Campaign)
        return;
    if (!game.save(manual ? manualsave : autosave)) {
        message("Could not save your campaign");
        return;
    }
    if (manual) {
        hasSave = true;
        message("Campaign saved   /   F9 to restore");
    } else
        canResume = true;
}
void App::load(bool manual) {
    if (client)
        return;
    if (!game.load(manual ? manualsave : autosave)) {
        message("Save missing or unreadable");
        return;
    }
    mode = Mode::Campaign;
    panel = game.over ? Panel::Result : Panel::None;
    hidden = false;
    layer = 1;
    choice = game.human;
    int id = game.nations[choice].home;
    if (game.ports[id].owner != choice)
        for (int i = 0; i < int(game.ports.size()); i++)
            if (game.ports[i].owner == choice) {
                id = i;
                break;
            }
    focus(id);
    message("Campaign restored");
    if (manual)
        save(false);
}
void App::cycle(int dir) {
    int n = int(game.ports.size());
    for (int i = 1; i <= n; i++) {
        int id = (selected + dir * i + n) % n;
        if (game.ports[id].owner == game.human) {
            focus(id);
            break;
        }
    }
}
void App::order(Order id) {
    if (client) {
        if (!client->submit((selected + 1) * 10 + int(id)))
            message("Wait for your turn");
        return;
    }
    if (game.act(selected, id)) {
        message(game.log.front());
        save(false);
        if (game.over)
            panel = Panel::Result;
    }
}
void App::advance() {
    if (game.over)
        return;
    if (client) {
        if (!client->submit(Match::pass))
            message("Wait for your turn");
        return;
    }
    game.endTurn();
    sound(true);
    if (game.over)
        panel = Panel::Result;
    else if (game.ports[selected].owner >= 0 && game.ports[selected].owner != game.human &&
             game.log.front().find("took") != string::npos)
        message(game.log.front());
    else
        message(format("{}   /   {} gold in the treasury", game.year, game.nations[game.human].gold));
    save(false);
}
void App::key(SDL_Keycode k) {
    if (k == SDLK_F || k == SDLK_F11) {
        SDL_SetWindowFullscreen(window, !(SDL_GetWindowFlags(window) & SDL_WINDOW_FULLSCREEN));
        return;
    }
    if (k == SDLK_F3) {
        diagnostics = !diagnostics;
        return;
    }
    if (panel == Panel::Lineage) {
        if (k == SDLK_ESCAPE || k == SDLK_TAB)
            panel = Panel::None;
        return;
    }
    if (panel == Panel::Create || panel == Panel::WorldMenu || panel == Panel::Census) {
        if (k == SDLK_ESCAPE || (k == SDLK_TAB && panel == Panel::Census))
            panel = Panel::None;
        else if (k == SDLK_RETURN && panel == Panel::Create)
            createWorld();
        return;
    }
    if (borderDraft) {
        if (k == SDLK_ESCAPE)
            finishBorders(false);
        else if (k == SDLK_RETURN)
            finishBorders(true);
        else if (k == SDLK_Z && (SDL_GetModState() & SDL_KMOD_CTRL))
            reverseBorder(false);
        else if (k == SDLK_Y && (SDL_GetModState() & SDL_KMOD_CTRL))
            reverseBorder(true);
        else if (k == SDLK_L)
            grid = !grid;
        else if (k == SDLK_R)
            world();
        return;
    }
    if (editor) {
        if (k == SDLK_ESCAPE) {
            editor.reset();
            sim->dirty = true;
            painting = false;
            return;
        }
        if (k == SDLK_Z && (SDL_GetModState() & SDL_KMOD_CTRL)) {
            editor->undo();
            brushDirty = true;
        }
        if (k == SDLK_Y && (SDL_GetModState() & SDL_KMOD_CTRL)) {
            editor->redo();
            brushDirty = true;
        }
        if (k == SDLK_R)
            world();
        if (k == SDLK_L)
            grid = !grid;
        if (k >= SDLK_1 && k <= SDLK_6)
            editor->brush = Editor::Brush(k - SDLK_1);
        return;
    }
    if (sim) {
        if (k == SDLK_TAB) {
            panel = Panel::Census;
            return;
        }
        if (k == SDLK_B && (SDL_GetModState() & SDL_KMOD_CTRL)) {
            openBorders();
            return;
        }
        if (k == SDLK_E && (SDL_GetModState() & SDL_KMOD_CTRL)) {
            openEditor();
            return;
        }
        if (k == SDLK_ESCAPE || k == SDLK_H) {
            if (hidden)
                hidden = false;
            else
                panel = Panel::WorldMenu;
            return;
        }
        if (k == SDLK_F2)
            hidden = !hidden;
        if (sim->grand() && k >= SDLK_1 && k <= SDLK_9 && (SDL_GetModState() & SDL_KMOD_SHIFT)) {
            desk = int(k - SDLK_1);
            return;
        }
        if (sim->grand() && k == SDLK_RETURN)
            advanceMonth();
        if (k == SDLK_HOME)
            place(sim->planet.countries[0].capital);
        if (k == SDLK_SPACE)
            changeSpeed(0);
        if (k == SDLK_EQUALS || k == SDLK_KP_PLUS)
            changeSpeed(1);
        if (k == SDLK_MINUS || k == SDLK_KP_MINUS)
            changeSpeed(-1);
        if (k == SDLK_R)
            world();
        if (k == SDLK_L) {
            if (sim->grand())
                gridMode();
            else
                grid = !grid;
        }
        if (k == SDLK_N)
            labels = !labels;
        if (k == SDLK_T)
            routes = !routes;
        if (k == SDLK_G) {
            supplyLayer = false;
            sim->layer = (sim->layer + 1) % 5;
            sim->dirty = sim->changed = true;
        }
        if (k == SDLK_F5)
            saveWorld();
        if (k >= SDLK_1 && k <= SDLK_7)
            action(Planet::Action(k - SDLK_1));
        return;
    }
    if (panel == Panel::Online) {
        if (k == SDLK_ESCAPE)
            home();
        else if (k == SDLK_V && (SDL_GetModState() & SDL_KMOD_CTRL) && !client)
            pasteInvite();
        else if (k == SDLK_RETURN && client && client->connected)
            client->setReady(!(client->ready & (1u << client->seat)));
        return;
    }
    if (k == SDLK_ESCAPE) {
        if (panel != Panel::None) {
            panel = Panel::None;
            return;
        }
        if (hidden) {
            hidden = false;
            return;
        }
        if (mode == Mode::Atlas) {
            home();
            return;
        }
        panel = Panel::Menu;
        return;
    }
    if (k == SDLK_H || k == SDLK_F1) {
        panel = panel == Panel::Help ? Panel::None : Panel::Help;
        return;
    }
    if (k == SDLK_TAB && mode == Mode::Campaign) {
        panel = panel == Panel::Ledger ? Panel::None : Panel::Ledger;
        return;
    }
    if (panel != Panel::None)
        return;
    if (mode == Mode::Title) {
        if (k == SDLK_B || k == SDLK_RETURN) {
            showSetup();
            return;
        }
        if (k == SDLK_M) {
            multiplayer();
            return;
        }
        if (k == SDLK_V) {
            if (canResume)
                load(false);
            else
                start();
        }
        if (k == SDLK_LEFT || k == SDLK_RIGHT)
            choice = (choice + (k == SDLK_LEFT ? 5 : 1)) % 6;
        return;
    }
    if (k == SDLK_R)
        world();
    if (k == SDLK_L)
        gridMode();
    if (k == SDLK_G)
        layer = (layer + 1) % 4;
    if (k == SDLK_T)
        routes = !routes;
    if (k == SDLK_N)
        labels = !labels;
    if (k == SDLK_F2)
        hidden = !hidden;
    if (mode != Mode::Campaign)
        return;
    if (k == SDLK_HOME)
        focus(selected);
    if (k == SDLK_LEFT || k == SDLK_RIGHT)
        cycle(k == SDLK_LEFT ? -1 : 1);
    if (k == SDLK_SPACE || k == SDLK_RETURN)
        advance();
    if (k == SDLK_F5)
        save(true);
    if (k == SDLK_F9)
        load(true);
    if (k >= SDLK_1 && k <= SDLK_4) {
        auto orders = game.orders(selected);
        if (k - SDLK_1 < orders.size())
            order(orders[k - SDLK_1].id);
    }
}
void App::click(int count) {
    for (auto it = spots.rbegin(); it != spots.rend(); ++it)
        if (it->box.has(mouse)) {
            if (it->fire) {
                sound();
                it->fire();
            }
            return;
        }
    if (panel != Panel::None || mode == Mode::Title)
        return;
    if (borderDraft) {
        lastPaint = -1;
        paintBorder(mouse);
        return;
    }
    if (editor) {
        paintAt(mouse);
        return;
    }
    if (mode == Mode::Campaign && !hidden) {
        for (auto it = markers.rbegin(); it != markers.rend(); ++it)
            if (it->first.has(mouse)) {
                focus(it->second, count > 1);
                sound();
                return;
            }
    }
    if (auto p = cam.pick(mouse)) {
        auto ll = coords(*p);
        if (sim) {
            selectCell(ll, count > 1);
            return;
        }
        auto cell = map.at(ll);
        if (mode == Mode::Campaign && !hidden && cell.land > 127) {
            focus(cell.port, count > 1);
            sound();
        } else if (count > 1) {
            cam.lon = ll.x;
            cam.lat = ll.y;
            cam.pan = {};
            cam.zoom(-.88f);
        } else if (!hidden)
            message(location());
    }
}
void App::touch(const SDL_TouchFingerEvent& e) {
    auto p = vec2(e.x, e.y) * canvas - inset;
    auto& a = fingers[0];
    auto& b = fingers[1];
    if (e.type == SDL_EVENT_FINGER_DOWN) {
        if (!a.down) {
            a = {e.fingerID, p, p, true};
            dragged = multiGesture = false;
            mouse = p;
        } else if (!b.down) {
            if (editor && painting) {
                editor->end();
                painting = false;
            }
            b = {e.fingerID, p, p, true};
            dragged = multiGesture = true;
        }
        return;
    }
    auto& f = (a.down && e.fingerID == a.id) ? a : b;
    if (!f.down || f.id != e.fingerID)
        return;
    if (e.type != SDL_EVENT_FINGER_MOTION) {
        if (borderDraft)
            painting = false;
        if (editor && painting) {
            editor->end();
            painting = false;
        }
        bool tap = !dragged && e.type == SDL_EVENT_FINGER_UP && glm::distance(p, f.start) < 10;
        f.down = false;
        if (!a.down && b.down) {
            a = b;
            b.down = false;
        }
        if (tap) {
            mouse = p;
            click(1);
        }
        mouse = {-100, -100};
        return;
    }
    vec2 delta = p - f.at;
    float oldSpan = glm::distance(a.at, b.at);
    f.at = p;
    dragged |= glm::distance(p, f.start) > 9;
    if (!dragged || mode == Mode::Title || panel != Panel::None)
        return;
    mouse = {-100, -100};
    if ((editor || borderDraft) && multiGesture && !b.down)
        return;
    if (borderDraft && !b.down && !centerTool &&
        !std::ranges::any_of(spots, [&](auto& spot) { return spot.box.has(a.start); })) {
        if (!painting) {
            painting = true;
            lastPaint = -1;
            paintBorder(a.start);
        }
        mouse = p;
        paintBorder(p);
        return;
    }
    if (editor && !b.down && !std::ranges::any_of(spots, [&](auto& spot) { return spot.box.has(a.start); })) {
        if (!painting) {
            editor->begin();
            painting = true;
            paintAt(a.start);
        }
        mouse = p;
        paintAt(p);
        return;
    }
    if (b.down) {
        if (editor || borderDraft)
            cam.rotate(vec2(-delta.x, delta.y) * .5f);
        float span = glm::distance(a.at, b.at);
        if (span > 8 && oldSpan > 8) {
            wheelAnchor = (a.at + b.at) * .5f;
            cam.zoom(std::log(oldSpan / span));
        }
    } else
        cam.rotate({-delta.x, delta.y});
}
void App::event(const SDL_Event& e) {
    switch (e.type) {
    case SDL_EVENT_FINGER_DOWN:
    case SDL_EVENT_FINGER_UP:
    case SDL_EVENT_FINGER_MOTION:
    case SDL_EVENT_FINGER_CANCELED:
        touch(e.tfinger);
        break;
    case SDL_EVENT_QUIT:
    case SDL_EVENT_WINDOW_CLOSE_REQUESTED:
        quit = true;
        break;
    case SDL_EVENT_KEY_DOWN:
        if (!e.key.repeat)
            key(e.key.key);
        break;
    case SDL_EVENT_WINDOW_MOUSE_LEAVE:
        if (borderDraft)
            painting = false;
        if (editor && painting) {
            editor->end();
            painting = false;
        }
        mouse = {-100, -100};
        break;
    case SDL_EVENT_MOUSE_BUTTON_DOWN:
        mouse = vec2(e.button.x, e.button.y) / scale - inset;
        if (e.button.button == SDL_BUTTON_LEFT) {
            if (borderDraft)
                painting = !centerTool && cam.pick(mouse) &&
                           !std::ranges::any_of(spots, [&](auto& spot) { return spot.box.has(mouse); });
            if (editor && cam.pick(mouse) &&
                !std::ranges::any_of(spots, [&](auto& spot) { return spot.box.has(mouse); })) {
                editor->begin();
                painting = true;
            }
            click(e.button.clicks);
        }
        break;
    case SDL_EVENT_MOUSE_BUTTON_UP:
        if (borderDraft && e.button.button == SDL_BUTTON_LEFT)
            painting = false;
        if (editor && painting && e.button.button == SDL_BUTTON_LEFT) {
            editor->end();
            painting = false;
        }
        break;
    case SDL_EVENT_MOUSE_MOTION: {
        mouse = vec2(e.motion.x, e.motion.y) / scale - inset;
        if (panel != Panel::None || mode == Mode::Title)
            break;
        if (borderDraft && painting && (e.motion.state & SDL_BUTTON_LMASK)) {
            paintBorder(mouse);
            break;
        }
        if (editor && painting && (e.motion.state & SDL_BUTTON_LMASK)) {
            paintAt(mouse);
            break;
        }
        vec2 d = vec2(e.motion.xrel, e.motion.yrel) / scale;
        bool right = e.motion.state & SDL_BUTTON_RMASK;
        if ((e.motion.state & SDL_BUTTON_MMASK) || (right && (SDL_GetModState() & SDL_KMOD_SHIFT)))
            cam.pan += d / height;
        else if (right)
            cam.rotate({-d.x, d.y});
        break;
    }
    case SDL_EVENT_MOUSE_WHEEL:
        if (mode != Mode::Title && panel == Panel::None) {
            wheelAnchor = mouse;
            if (std::ranges::any_of(spots, [&](auto& spot) { return spot.box.has(mouse); }))
                wheelAnchor.reset();
            cam.zoom(-e.wheel.y * .085f * (e.wheel.direction == SDL_MOUSEWHEEL_FLIPPED ? -1.f : 1.f));
        }
        break;
    default:
        break;
    }
}
int App::idleTimeout(int sinceFrameMs) const {
    if (diagnostics || streaming())
        return 0;
    if (mode != Mode::Title && panel == Panel::None) {
        if (cam.altitude != cam.target)
            return 0;
        auto keys = SDL_GetKeyboardState(nullptr);
        for (auto k : {SDL_SCANCODE_W, SDL_SCANCODE_A, SDL_SCANCODE_S, SDL_SCANCODE_D, SDL_SCANCODE_Q,
                       SDL_SCANCODE_E, SDL_SCANCODE_Z, SDL_SCANCODE_X})
            if (keys[k])
                return 0;
    }
    int delay = -1;
    if (offlineWorld && sim && panel == Panel::None && !editor && !borderDraft) {
        const int next = sim->planet.nextTickMs();
        // Keep input event-driven. A fast clock alone needs at most one
        // redraw per 16 ms. A slow clock sleeps until its next 10-minute tick.
        if (next >= 0)
            delay = std::max(0, std::max(16, next) - sinceFrameMs);
    }
    if (!noticeUntil)
        return delay;
    auto now = SDL_GetTicks();
    int noticeDelay = noticeUntil > now ? int(noticeUntil - now) : 0;
    return delay < 0 ? noticeDelay : std::min(delay, noticeDelay);
}
void App::idleClock(double seconds) {
    // Apply the wait at the old rate before processing a pause or speed
    // change. Do not accrue suspended, minimized or multiplayer time.
    if (offlineWorld && sim && !borderDraft && !editor && panel == Panel::None && sim->planet.speed != 15)
        sim->update(seconds);
}
void App::move(float dt) {
    if (mode == Mode::Title || panel != Panel::None)
        return;
    if (!quiet) {
        auto keys = SDL_GetKeyboardState(nullptr);
        float speed = (SDL_GetModState() & SDL_KMOD_SHIFT) ? 3 : 1;
        vec2 d =
            vec2(keys[SDL_SCANCODE_D] - keys[SDL_SCANCODE_A], keys[SDL_SCANCODE_W] - keys[SDL_SCANCODE_S]) *
            (dt * speed * .48f);
        if (SDL_GetModState() & SDL_KMOD_CTRL) {
            cam.pan -= vec2(d.x, -d.y);
        } else
            cam.rotate(d * height);
        cam.roll += dt * speed * (keys[SDL_SCANCODE_Q] - keys[SDL_SCANCODE_E]);
        cam.pan = glm::clamp(cam.pan, vec2(-.43f), vec2(.43f));
        if ((!editor && !borderDraft) || !(SDL_GetModState() & SDL_KMOD_CTRL))
            cam.zoom((keys[SDL_SCANCODE_X] - keys[SDL_SCANCODE_Z]) * dt * speed * .76f);
    }
    // Preserve the geographic point under the wheel while a zoom settles.
    if (wheelAnchor && cam.altitude != cam.target) {
        auto anchor = cam.pick(*wheelAnchor);
        auto middle = cam.center - cam.pan * height;
        cam.update(dt);
        if (anchor)
            for (int i = 0; i < 3; i++) {
                cam.frame(middle, height);
                auto now = cam.pick(*wheelAnchor);
                if (!now)
                    break;
                vec2 error = coords(*anchor) - coords(*now);
                cam.lat = std::clamp(cam.lat + error.y, -89.99f, 89.99f);
                cam.lon = std::remainder(cam.lon + error.x, 360.f);
            }
        if (cam.altitude == cam.target)
            wheelAnchor.reset();
    } else
        cam.update(dt);
}
string App::location() const {
    if (!Box{0, 0, width, height}.has(mouse))
        return "";
    auto p = cam.pick(mouse);
    if (!p)
        return "";
    auto ll = coords(*p);
    auto cell = map.at(ll);
    auto hex = grid == 2 ? Hex::at(ll) : Hex{};
    string name = grid == 2         ? format("{} #{}", map.isLand(hex) ? "Land" : "Sea", hex.id())
                  : cell.land > 127 ? game.ports[cell.port].name + " region"
                                    : string(seas[cell.sea].name);
    if (layer == 3)
        name = format("GEBCO  {:+} m", map.elevation(ll));
    return format("{}   /   {:.2f}{}  {:.2f}{}", name, std::abs(ll.y), ll.y >= 0 ? 'N' : 'S', std::abs(ll.x),
                  ll.x >= 0 ? 'E' : 'W');
}
void App::frame(float dt, const string& shot) {
    int w, h;
    SDL_GetWindowSize(window, &w, &h);
    if (w < 1 || h < 1)
        return;
    SDL_Rect safe{0, 0, w, h};
#if defined(SDL_PLATFORM_ANDROID) || defined(SDL_PLATFORM_IOS)
    if (!SDL_GetWindowSafeArea(window, &safe) || safe.w <= 0 || safe.h <= 0)
        safe = {0, 0, w, h};
#endif
    scale = std::min(safe.w / 1210.f, safe.h / 754.f);
    inset = vec2(safe.x, safe.y) / scale;
    canvas = vec2(w, h) / scale;
    width = safe.w / scale;
    height = safe.h / scale;
    if (noticeUntil && SDL_GetTicks() >= noticeUntil)
        noticeUntil = 0;
    move(dt);
    vec2 middle(width * .5f, height * .5f);
    if (mode == Mode::Title) {
        middle.x = width * .682f;
        auto& homePort = game.ports[game.nations[choice].home];
        cam.lon = choice == 0 ? 20 : homePort.lon + 6;
        cam.lat = choice == 0 ? 19 : homePort.lat * .6f;
        cam.altitude = cam.target =
            std::sqrt(1 + std::pow(1.32f * height / std::min(height * .411f, width * .293f), 2.f)) - 1;
    } else if (sim && !hidden)
        middle += vec2(65, 0);
    else if (mode == Mode::Campaign && !hidden)
        middle += vec2(57, 2);
    cam.frame(middle, height);
    if (editor) {
        if (brushDirty) {
            editor->preview(sim->pixels);
            gpu.putMap(sim->pixels);
            brushDirty = false;
        }
    } else if (sim) {
        if (panel == Panel::None && offlineWorld)
            sim->update(dt);
        if (offlineWorld && !borderDraft && sim->changed && sim->planet.ticks &&
            SDL_GetTicks() >= checkpointAfter)
            checkpoint();
        // Selection and the weather clock do not change the political atlas.
        // Capitals, conquest, founding edits and AI expansion do.
        if (sim->dirty && sim->grand() && !borderDraft) {
            auto& p = sim->planet;
            if (overviewOwners.size() != p.centers.size()) {
                overviewDirty = true;
                overviewOwners.resize(p.centers.size());
            }
            for (size_t i = 0; i < p.centers.size(); ++i) {
                int id = p.emblem(p.cells[p.centers[i]].owner);
                if (overviewOwners[i] != id) {
                    overviewDirty = true;
                    overviewOwners[i] = id;
                }
            }
        }
        if (overviewDirty && sim->grand() && !borderDraft && !hidden && grid != 2) {
            gpu.putOverview(sim->planet);
            overviewDirty = false;
        }
        auto view = cam;
        view.center += inset;
        auto& forces = sim->strategy;
        auto forecast = forces.supplyProfile(forces.formation(forces.selectedForce), true);
        auto patches = tiles.update(sim->planet, logisticsMap() ? 5 : sim->layer, sim->selected, view, canvas,
                                    sim->pixels, sim->dirty, forecast);
        gpu.putMap(sim->pixels, patches, tiles.features());
        sim->dirty = false;
    }
    Scene scene{};
    scene.screen = {canvas, 0, 0};
    scene.lens = {cam.center + inset, cam.focal, cam.altitude};
    scene.display = {sim          ? 3
                     : layer == 3 ? 4
                                  : layer,
                     grid, relief,
                     sim && !editor ? (logisticsMap() ? 5 : sim->layer) + (sim->earth ? 8 : 0) : 0};
    scene.east = {cam.east, 0};
    scene.north = {cam.north, 0};
    scene.outward = {cam.out, sim && !editor && !logisticsMap() && sim->layer <= 1 ? 1.f : 0.f};
    scene.east.w = scene.north.w = -1;
    if (grid == 2 && sim && sim->earth && !editor && !borderDraft) {
        auto hex = Hex::at(surveyed());
        scene.east.w = hex.x;
        scene.north.w = hex.y;
    } else if (grid == 2 && Box{0, 0, width, height}.has(mouse)) {
        if (auto p = cam.pick(mouse)) {
            auto hex = Hex::at(coords(*p));
            scene.east.w = hex.x;
            scene.north.w = hex.y;
        }
    }
    if (layer == 1)
        for (size_t i = 0; i < game.ports.size(); ++i) {
            auto f = game.ports[i].owner;
            auto c = flag(f);
            scene.site[i] = {map.ports[i], 0};
            scene.region[i] = {vec3(c >> 24, (c >> 16) & 255, (c >> 8) & 255) / 255.f, f < 0 ? 0.f : .51f};
            if (mode == Mode::Campaign && i == size_t(selected) && !hidden)
                scene.region[i].w = .64f;
        }
    ui.vertices.clear();
    panelCount = 0;
    spots.clear();
    markers.clear();
    hint.clear();
    if (borderDraft)
        borderUI();
    else if (editor)
        editorUI();
    else if (!hidden && sim)
        inspectWorld();
    else if (!hidden) {
        if (mode != Mode::Atlas)
            ports();
        if (mode == Mode::Title)
            title();
        else {
            if (mode == Mode::Campaign)
                campaign();
            toolbar();
        }
    }
    if (panel == Panel::Lineage)
        lineage();
    else if (panel == Panel::Census)
        census();
    else if (panel == Panel::Create || panel == Panel::WorldMenu)
        worldDialog();
    else if (panel == Panel::Online)
        onlinePanel();
    else if (panel != Panel::None)
        overlay();
    if (noticeUntil != 0 && panel == Panel::None && !hidden) {
        float len = ui.width(Body, notice) + 32;
        float y = sim && sim->grand() ? 142 : mode == Mode::Campaign || sim ? 95 : height - 100;
        ui.rect({(width - len) * .5f, y - 18, len, 37}, alpha(ink, 238));
        ui.text(Body, {width / 2, y}, notice, sea, .5);
    }
    if (!hint.empty()) {
        float len = ui.width(Body, hint) + 26;
        vec2 pt(std::clamp(mouse.x + 12, 5.f, width - len - 5),
                mouse.y > height - 64 ? mouse.y - 50 : mouse.y + 22);
        ui.rect({pt.x, pt.y, len, 34}, ink);
        ui.stroke({pt.x, pt.y, len, 34}, lineColor);
        ui.text(Body, pt + vec2(13, 17), hint);
    }
    if (diagnostics)
        ui.text(Mono, {width / 2, height - 95},
                format("{:.0f} FPS   {:.2f} ms   {}", fps, 1000.f / std::max(1.f, fps), gpu.name), paper,
                .5f);
    bool hover = false;
    for (auto it = spots.rbegin(); it != spots.rend(); ++it)
        if (it->box.has(mouse)) {
            hover = bool(it->fire);
            break;
        }
    if (pointer && normalCursor && !quiet && hover != pointing) {
        SDL_SetCursor(hover ? pointer : normalCursor);
        pointing = hover;
    }
    if (inset.x || inset.y)
        for (auto& vertex : ui.vertices)
            vertex.p += inset;
    // The strategic pass has no ports. Reuse its unused site slots for
    // opaque UI bounds, inset to protect filter samples at their edges.
    if (sim && !editor) {
        for (int i = 0; i < panelCount; ++i) {
            auto b = opaquePanels[i];
            scene.site[i] = {b.x + inset.x + 2, b.y + inset.y + 2, b.x + inset.x + b.w - 2,
                             b.y + inset.y + b.h - 2};
        }
    }
    gpu.draw(scene, cam, ui, shot);
}
} // namespace globe
