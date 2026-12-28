#include "app.hpp"
#include <algorithm>
#include <bit>
#include <chrono>
#include <cctype>
#include <format>
#include <stdexcept>
namespace globe {
using std::format;
using std::string;
namespace fs = std::filesystem;
void App::multiplayer() {
#ifdef GLOBE_OFFLINE
    message("Hosted play requires the desktop edition");
    return;
#endif
    panel = Panel::Online;
    netNotice.clear();
    interfaces = quiet ? std::vector<string>{"127.0.0.1"} : net::addresses();
    selectedInterface = 0;
    lastRoom.clear();
    if (quiet)
        return;
    std::error_code ec;
    lastInvite = fs::exists(lastInvitation, ec);
    if (fs::is_directory(hosted, ec)) {
        for (const auto& entry :
             fs::directory_iterator(hosted, fs::directory_options::skip_permission_denied, ec)) {
            if (entry.is_directory(ec) && fs::exists(entry.path() / "room.dat", ec) &&
                entry.path() > lastRoom)
                lastRoom = entry.path();
        }
    }
}
void App::leaveRoom() {
    if (client) {
        client.reset();
        game = Game(choice);
    }
    server.reset();
    invitation.clear();
    savedLink = false;
    onlineRevision = -1;
}
void App::joinRoom(string url) {
    auto connection = std::make_unique<net::Client>(url, choice, quiet ? net::Path{} : profile);
    invitation = std::move(url);
    client = std::move(connection);
    onlineRevision = -1;
    netNotice.clear();
}
void App::joinFile(const net::Path& path) {
    multiplayer();
    try {
        joinRoom(net::readInvite(path));
    } catch (const std::exception& e) {
        netNotice = e.what();
    }
}
void App::pasteInvite() {
    auto* content = SDL_GetClipboardText();
    string url = content ? content : "";
    SDL_free(content);
    while (!url.empty() && std::isspace(static_cast<unsigned char>(url.back())))
        url.pop_back();
    try {
        joinRoom(std::move(url));
    } catch (const std::exception& e) {
        netNotice = e.what();
    }
}
void App::hostRoom(bool resume) {
    try {
        string bind = interfaces.at(selectedInterface);
        auto now = std::chrono::system_clock::now().time_since_epoch().count();
        auto dir = quiet ? fs::path{} : resume ? lastRoom : hosted / std::to_string(now);
        server = std::make_unique<net::Host>(bind, quiet ? 0 : net::defaultPort, dir);
        auto link = server->invite(bind);
        if (!quiet)
            net::writeInvite(dir / "invite.txt", link);
        joinRoom(std::move(link));
    } catch (const std::exception& e) {
        leaveRoom();
        netNotice = string("Could not host. ") + e.what();
    }
}
void App::copyInvite() {
    if (!server)
        return;
    netNotice = SDL_SetClipboardText(invitation.c_str()) ? "Invite copied. Share it privately."
                                                         : "Clipboard unavailable";
    if (mode == Mode::Campaign) {
        panel = Panel::None;
        message(netNotice);
    }
}
bool App::network() {
    if (!client)
        return false;
    try {
        if (server)
            server->poll();
        if (!client->poll())
            return false;
        netNotice.clear();
        if (!client->connected) {
            if (mode == Mode::Campaign)
                message(client->status);
            return true;
        }
        if (!quiet && !server && !savedLink) {
            net::writeInvite(lastInvitation, invitation);
            savedLink = true;
        }
        choice = client->seat;
        if (!client->match) {
            mode = Mode::Title;
            panel = Panel::Online;
            onlineRevision = -1;
            return true;
        }
        auto& m = *client->match;
        bool joining = onlineRevision < 0;
        if (onlineRevision != m.revision()) {
            auto next = m.view(choice);
            bool passed = !joining && game.year != next.year;
            bool nextTurn = !joining && (game.actions == 0 && client->mayAct());
            game = std::move(next);
            onlineRevision = m.revision();
            if (joining) {
                mode = Mode::Campaign;
                panel = Panel::None;
                hidden = false;
                layer = 1;
                grid = 0;
                int id = game.nations[choice].home;
                if (game.ports[id].owner != choice)
                    for (int i = 0; i < int(game.ports.size()); ++i)
                        if (game.ports[i].owner == choice) {
                            id = i;
                            break;
                        }
                focus(id);
            } else if (!game.over) {
                if (passed || nextTurn)
                    message(format("{}   /   {}", game.year,
                                   client->mayAct() ? string("Your turn")
                                                    : game.nations[m.active()].name + " to play"));
                else
                    message(game.log.front());
                if (client->mayAct())
                    sound(true);
            }
            if (game.over)
                panel = Panel::Result;
        } else if (client->status != "Connected")
            message(client->status);
        return true;
    } catch (const std::exception& e) {
        home();
        multiplayer();
        netNotice = string("Network error. ") + e.what();
        return true;
    }
}
void App::onlinePanel() {
    spots.clear();
    markers.clear();
    hint.clear();
    registerBox({0, 0, width, height});
    ui.rect({0, 0, width, height}, 0x000913c5);
    float w = 716, h = 582, x = (width - w) * .5f, y = (height - h) * .5f;
    panelBox({x, y, w, h});
    ui.compass({x + 46, y + 48}, 26, gold);
    ui.text(Heading, {x + 88, y + 46}, client ? "Campaign lobby" : "Multiplayer", paper);
    button({x + w - 70, y + 27, 41, 38}, "X", [this] { home(); });
    ui.rect({x + 30, y + 89, w - 60, 1}, lineColor);
    float l = x + 32;
    if (!client) {
        ui.text(Small, {l, y + 123}, "HOST ON THIS COMPUTER", gold, 0, 1.8);
        ui.text(Body, {l, y + 154},
                "Choose a local network address for your friends to reach. Keep the game open.", paper);
        ui.text(Mono, {l, y + 201},
                interfaces.at(selectedInterface) + "   /   TCP " + std::to_string(net::defaultPort), sea);
        button({x + 496, y + 181, 188, 40}, "Change address", [this] {
            selectedInterface = (selectedInterface + 1) % interfaces.size();
            netNotice.clear();
        });
        button(
            {l, y + 242, 317, 49}, "Host new game", [this] { hostRoom(false); },
            "Start a new private server on this address", true);
        button(
            {l + 334, y + 242, 318, 49}, "Resume hosting", [this] { hostRoom(true); },
            "Open the last game hosted on this computer", false, !lastRoom.empty());
        ui.rect({l, y + 323, w - 64, 1}, lineColor);
        ui.text(Small, {l, y + 355}, "JOIN A SERVER", gold, 0, 1.8);
        ui.text(Body, {l, y + 386}, "Copy the full invitation from your host. Paste it here to connect.",
                paper);
        button({l, y + 418, 317, 46}, "Paste invite and join", [this] { pasteInvite(); }, "Ctrl + V");
        button(
            {l + 334, y + 418, 318, 46}, "Rejoin last server", [this] { joinFile(lastInvitation); },
            "Uses your saved seat on this device", false, lastInvite);
        ui.text(Body, {l, y + 510},
                netNotice.empty() ? "2-6 players   /   Unclaimed powers are controlled by the computer."
                                  : netNotice,
                netNotice.empty() ? dim : gold, 0, 0, w - 64);
        ui.text(Mono, {l, y + 548}, "Esc   Back     /     M   Multiplayer     /     Ctrl + V   Join", dim);
        return;
    }
    ui.text(Mono, {l, y + 119}, (server ? "HOSTING   " : "SERVER   ") + client->endpoint(), sea, 0, 0, 375);
    ui.text(Small, {x + w - 32, y + 119}, format("{} OF 6 CONNECTED", std::popcount(client->present)), dim, 1,
            1.2);
    ui.text(Body, {l, y + 158}, netNotice.empty() ? client->status : netNotice, gold, 0, 0, w - 72);
    for (int f = 0; f < 6; f++) {
        bool mine = f == client->seat;
        bool taken = client->present & (1u << f);
        bool ready = client->ready & (1u << f);
        Box b{l + (f % 2) * 334.f, y + 190 + (f / 2) * 80.f, 318, 68};
        bool hot = client->connected && !taken && b.has(mouse);
        ui.rect(b, mine ? rgb(0x163f42) : hot ? rgb(0x22404b) : rgb(0x102632));
        ui.stroke(b, mine ? sea : hot ? gold : lineColor);
        ui.diamond({b.x + 19, b.y + 24}, 5, flag(f));
        ui.text(Label, {b.x + 36, b.y + 23}, game.nations[f].name, flag(f));
        ui.text(Small, {b.x + 36, b.y + 47}, game.ports[game.nations[f].home].name, dim, 0, .4f);
        ui.text(Small, {b.x + b.w - 15, b.y + 34},
                mine    ? ready ? "YOU  /  READY" : "YOU"
                : taken ? ready ? "READY" : "JOINED"
                        : "OPEN",
                ready   ? sea
                : taken ? gold
                        : dim,
                1, 1.1);
        if (client->connected && !taken)
            registerBox(b, [this, f] { client->choose(f); });
    }
    ui.text(Body, {l, y + 452}, "The game starts when at least two people join and everyone is ready.", dim);
    if (server)
        button({l, y + 497, 200, 48}, "Copy invite", [this] { copyInvite(); });
    else
        button({l, y + 497, 200, 48}, "Disconnect", [this] { home(); });
    bool isReady = client->seat >= 0 && (client->ready & (1u << client->seat));
    button(
        {x + w - 274, y + 497, 242, 48}, isReady ? "Cancel ready" : "Ready to play",
        [this, isReady] { client->setReady(!isReady); }, "Enter   /   Toggle readiness", true,
        client->connected);
}
void App::demoRoom(bool play) {
    if (!quiet)
        throw std::logic_error("Preview requires isolated mode");
    multiplayer();
    hostRoom(false);
    if (!client || !server)
        throw std::runtime_error("Preview host unavailable");
    net::Client peer(invitation, 1, {});
    auto await = [&](auto predicate) {
        auto deadline = SDL_GetTicks() + 5000;
        while (!predicate() && SDL_GetTicks() < deadline) {
            network();
            peer.poll();
            SDL_Delay(2);
            if (!client)
                throw std::runtime_error("Preview disconnected");
        }
        if (!predicate())
            throw std::runtime_error("Preview synchronization failed");
    };
    await([&] { return client->connected && peer.connected && std::popcount(client->present) == 2; });
    peer.setReady(true);
    await([&] { return client->ready != 0; });
    if (!play) {
        frame(.016f);
        return;
    }
    key(SDLK_RETURN);
    await([&] { return mode == Mode::Campaign && client->mayAct() && peer.match; });
    focus(1);
    order(Order::Settle);
    await([&] { return game.ports[1].owner == 0 && peer.match->revision() == 1; });
    advance();
    await([&] { return peer.mayAct() && game.actions == 0; });
    if (!peer.submit(142))
        throw std::runtime_error("Peer order failed");
    await([&] { return game.ports[13].market == 1; });
}
} // namespace globe
