#pragma once
#include "match.hpp"
#include <memory>
#include <optional>
#include <string>
namespace globe::net {
constexpr int defaultPort = 38765;
using Path = std::filesystem::path;
std::vector<std::string> addresses();
std::string readInvite(const Path&);
void writeInvite(const Path&, const std::string&);
std::string destination(std::string_view invite);

// A single owner of all mutations, usable from a headless process or the host's game.
class Host {
    struct Impl;
    std::unique_ptr<Impl> impl;

  public:
    Host(const std::string& bind, int port, const Path& room, int opening = 0);
    ~Host();
    std::string invite(const std::string& address) const;
    int port() const;
    void poll(int timeoutMs = 0);
};

class Client {
    struct Impl;
    std::unique_ptr<Impl> impl;

  public:
    Client(const std::string& invite, int preferred, const Path& profile);
    ~Client();
    int seat = -1, opening = 0;
    unsigned present = 0, ready = 0;
    bool connected = false;
    std::optional<Match> match;
    std::string status = "Connecting...";
    // Returns true only for visible state changes, not for heartbeat replies.
    bool poll();
    void choose(int faction);
    void setReady(bool value);
    void leave();
    bool mayAct() const;
    bool submit(int code);
    std::string endpoint() const;
};
} // namespace globe::net
