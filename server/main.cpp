#include "../src/net/online.hpp"
#include <csignal>
#include <charconv>
#include <iostream>

namespace {
volatile std::sig_atomic_t stopped = 0;
void stop(int) {
    stopped = 1;
}
} // namespace
int main(int argc, char** argv) {
    try {
        std::string bind = "127.0.0.1", advertise;
        int port = globe::net::defaultPort, opening = 0;
        std::filesystem::path dir = "rooms/default";
        for (int i = 1; i < argc; ++i) {
            std::string arg = argv[i];
            if (arg == "--help") {
                std::cout << "GlobeServer [--bind IPv4] [--advertise HOST] [--port TCP_PORT] [--room DIR] "
                             "[--council 1444|1836|1936]\n";
                return 0;
            }
            if (++i >= argc)
                throw std::invalid_argument("Missing value for " + arg);
            if (arg == "--bind")
                bind = argv[i];
            else if (arg == "--advertise")
                advertise = argv[i];
            else if (arg == "--room")
                dir = argv[i];
            else if (arg == "--council") {
                std::string_view text = argv[i];
                if (text != "1444" && text != "1836" && text != "1936")
                    throw std::invalid_argument("Council year must be 1444, 1836 or 1936");
                opening = std::stoi(std::string(text));
            } else if (arg == "--port") {
                std::string_view text = argv[i];
                auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), port);
                if (error != std::errc{} || end != text.data() + text.size() || port < 0 || port > 65535)
                    throw std::invalid_argument("Invalid TCP port");
            } else
                throw std::invalid_argument("Unknown option " + arg);
        }
        if (dir.empty())
            throw std::invalid_argument("Specify a room directory");
        if (advertise.empty()) {
            if (bind == "0.0.0.0")
                throw std::invalid_argument("Provide --advertise when binding all interfaces");
            advertise = bind;
        }
        std::signal(SIGINT, stop);
        std::signal(SIGTERM, stop);
        globe::net::Host server(bind, port, dir, opening);
        auto file = dir / "invite.txt";
        globe::net::writeInvite(file, server.invite(advertise));
        std::cout << "Globe server listening on " << bind << ":" << server.port()
                  << " TCP\nPrivate invitation written to " << file << std::endl;
        while (!stopped)
            server.poll(100);
        return 0;
    } catch (const std::exception& e) {
        std::cerr << "GlobeServer: " << e.what() << '\n';
        return 1;
    }
}
