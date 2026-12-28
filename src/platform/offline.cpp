// Mobile bundles without the desktop network runtime only expose solo modes.
#include "../net/online.hpp"
#include <stdexcept>
namespace globe::net {
namespace {
[[noreturn]] void unavailable() {
    throw std::runtime_error("Hosted play requires the desktop edition");
}
} // namespace
struct Host::Impl {};
struct Client::Impl {};
Host::Host(const std::string&, int, const Path&) {
    unavailable();
}
Host::~Host() = default;
void Host::poll(int) {
    unavailable();
}
int Host::port() const {
    unavailable();
}
std::string Host::invite(const std::string&) const {
    unavailable();
}
Client::Client(const std::string&, int, const Path&) {
    unavailable();
}
Client::~Client() = default;
std::string Client::endpoint() const {
    unavailable();
}
void Client::leave() {}
bool Client::poll() {
    return false;
}
void Client::choose(int) {
    unavailable();
}
void Client::setReady(bool) {
    unavailable();
}
bool Client::mayAct() const {
    return false;
}
bool Client::submit(int) {
    return false;
}
void writeInvite(const Path&, const std::string&) {
    unavailable();
}
std::string readInvite(const Path&) {
    unavailable();
}
std::string destination(std::string_view) {
    unavailable();
}
std::vector<std::string> addresses() {
    return {};
}
} // namespace globe::net
