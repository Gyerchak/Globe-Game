#include "online.hpp"
#include <zmq.h>
#include <sodium.h>
#include <array>
#include <cctype>
#include <chrono>
#include <algorithm>
#include <bit>
#include <charconv>
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <system_error>
#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#include <iphlpapi.h>
#include <sddl.h>
#else
#include <fcntl.h>
#include <unistd.h>
#include <ifaddrs.h>
#include <arpa/inet.h>
#include <net/if.h>
#include <sys/file.h>
#endif

namespace globe::net {
using std::string;
using std::string_view;
using std::to_string;
namespace {
using Clock = std::chrono::steady_clock;
using namespace std::chrono_literals;
constexpr string_view protocol = "GLOBE2";
constexpr size_t limit = 8192;
constexpr size_t stateLimit = 512 * 1024 + 1024;
bool validYear(int year) {
    return year == 1444 || year == 1836 || year == 1936;
}
int lobbyOpening(std::string_view text) {
    for (int year : {1444, 1836, 1936})
        if (text == "council " + to_string(year))
            return year;
    return 0;
}
constexpr auto timeout = 8s;
constexpr auto grace = 60s;
bool validHost(string_view host) {
    return !host.empty() && host.size() <= 253 &&
           host.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-.") ==
               string_view::npos;
}
bool hex(string_view text, size_t size) {
    return text.size() == size && text.find_first_not_of("0123456789abcdef") == string_view::npos;
}
string randomId() {
    std::array<unsigned char, 16> bytes;
    randombytes_buf(bytes.data(), bytes.size());
    char text[33];
    sodium_bin2hex(text, sizeof text, bytes.data(), bytes.size());
    return text;
}
struct Invite {
    string endpoint, server, room;
};
Invite parse(string_view url) {
    auto error = []() { throw std::invalid_argument("Paste a complete Globe invitation"); };
    if (url.size() > 400 || !url.starts_with("globe://"))
        error();
    url.remove_prefix(8);
    auto slash = url.find('/');
    if (slash == string_view::npos || url.size() != slash + 1 + 64 + 1 + 32 || url[slash + 65] != '/')
        error();
    auto hostPort = url.substr(0, slash);
    auto colon = hostPort.find(':');
    if (colon == string_view::npos || !validHost(hostPort.substr(0, colon)))
        error();
    int port = 0;
    auto digits = hostPort.substr(colon + 1);
    auto [ptr, ec] = std::from_chars(digits.data(), digits.data() + digits.size(), port);
    if (ec != std::errc{} || ptr != digits.data() + digits.size() || port < 1 || port > 65535)
        error();
    Invite result{string(hostPort), string(url.substr(slash + 1, 64)), string(url.substr(slash + 66))};
    if (!hex(result.server, 64) || !hex(result.room, 32))
        error();
    return result;
}
void storePrivate(const Path& path, string_view data) {
    if (path.has_parent_path())
        std::filesystem::create_directories(path.parent_path());
    Path tmp = path;
    tmp += "." + randomId() + ".tmp";
#ifdef _WIN32
    // A protected DACL grants access to the owner even in a shared room directory.
    PSECURITY_DESCRIPTOR descriptor = nullptr;
    if (!ConvertStringSecurityDescriptorToSecurityDescriptorW(L"D:P(A;;FA;;;OW)", SDDL_REVISION_1,
                                                              &descriptor, nullptr))
        throw std::system_error(GetLastError(), std::system_category(), "Private room permissions");
    SECURITY_ATTRIBUTES security{sizeof(SECURITY_ATTRIBUTES), descriptor, FALSE};
    HANDLE file =
        CreateFileW(tmp.c_str(), GENERIC_WRITE, 0, &security, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
    auto error = GetLastError();
    LocalFree(descriptor);
    if (file == INVALID_HANDLE_VALUE)
        throw std::system_error(error, std::system_category(), "Cannot create private room data");
    DWORD written = 0;
    bool ok = WriteFile(file, data.data(), DWORD(data.size()), &written, nullptr) && written == data.size();
    if (!CloseHandle(file) || !ok) {
        DeleteFileW(tmp.c_str());
        throw std::runtime_error("Cannot save room data");
    }
#else
    int fd = open(tmp.c_str(), O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC, 0600);
    if (fd < 0)
        throw std::runtime_error("Cannot create private room data");
    bool ok = write(fd, data.data(), data.size()) == ssize_t(data.size());
    if (close(fd) != 0 || !ok)
        throw std::runtime_error("Cannot save room data");
#endif
    std::filesystem::rename(tmp, path);
}
string readFile(const Path& path, size_t bytes = limit) {
    std::ifstream file(path, std::ios::binary | std::ios::ate);
    if (!file || file.tellg() <= 0 || file.tellg() > std::streampos(bytes))
        throw std::runtime_error("Unreadable room file");
    string data(size_t(file.tellg()), '\0');
    file.seekg(0);
    if (!file.read(data.data(), data.size()))
        throw std::runtime_error("Incomplete room file");
    return data;
}
void check(int value) {
    if (value < 0)
        throw std::runtime_error(zmq_strerror(zmq_errno()));
}
struct Key {
    char pub[41]{}, secret[41]{};
    Key() { check(zmq_curve_keypair(pub, secret)); }
    ~Key() { sodium_memzero(secret, sizeof(secret)); }
};
struct Context {
    void* ptr = zmq_ctx_new();
    Context() {
        if (!ptr || !zmq_has("curve") || sodium_init() < 0)
            throw std::runtime_error("ZeroMQ with CURVE support required");
    }
    ~Context() { zmq_ctx_term(ptr); }
};
struct Socket {
    Context context;
    void* s;
    template <class T> void set(int option, T value) {
        check(zmq_setsockopt(s, option, &value, sizeof(value)));
    }
    void key(int option, const char* value) { check(zmq_setsockopt(s, option, value, 41)); }
    std::vector<char> buf;
    explicit Socket(int type)
        : s(zmq_socket(context.ptr, type)), buf(type == ZMQ_ROUTER ? limit : stateLimit) {
        if (!s)
            throw std::runtime_error("Cannot create network socket");
        set(ZMQ_LINGER, 0);
        set(ZMQ_SNDHWM, 24);
        set(ZMQ_RCVHWM, 24);
        set(ZMQ_MAXMSGSIZE, int64_t(buf.size()));
        set(ZMQ_HANDSHAKE_IVL, 5000);
        set(ZMQ_HEARTBEAT_IVL, 2000);
        set(ZMQ_HEARTBEAT_TIMEOUT, 6000);
    }
    Socket(const Socket&) = delete;
    ~Socket() { zmq_close(s); }
    bool send(string_view text, int flags = 0) {
        return zmq_send(s, text.data(), text.size(), flags | ZMQ_DONTWAIT) >= 0;
    }
    // A ROUTER receives one opaque routing frame before the application data.
    bool receive(string* route, string& body) {
        int n = 0, more = 0;
        bool valid = true;
        do {
            int len = zmq_recv(s, buf.data(), buf.size(), ZMQ_DONTWAIT);
            if (len < 0)
                return false;
            if (size_t(len) > buf.size())
                valid = false;
            else if (n == 0 && route)
                route->assign(buf.data(), len);
            else if (n == int(route != nullptr))
                body.assign(buf.data(), len);
            ++n;
            size_t size = sizeof(more);
            check(zmq_getsockopt(s, ZMQ_RCVMORE, &more, &size));
        } while (more);
        if (n != 1 + int(route != nullptr) || !valid)
            body.clear();
        return true;
    }
};
struct Lock {
#ifdef _WIN32
    HANDLE file = INVALID_HANDLE_VALUE;
    void acquire(const Path& dir) {
        std::filesystem::create_directories(dir);
        file = CreateFileW((dir / "server.lock").c_str(), GENERIC_READ | GENERIC_WRITE, 0, nullptr,
                           OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (file == INVALID_HANDLE_VALUE)
            throw std::system_error(GetLastError(), std::system_category(),
                                    "Room directory unavailable or already in use");
    }
    ~Lock() {
        if (file != INVALID_HANDLE_VALUE)
            CloseHandle(file);
    }
#else
    int fd = -1;
    void acquire(const Path& dir) {
        std::filesystem::create_directories(dir);
        fd = open((dir / "server.lock").c_str(), O_RDWR | O_CREAT | O_CLOEXEC, 0600);
        if (fd < 0 || flock(fd, LOCK_EX | LOCK_NB) != 0)
            throw std::runtime_error("Room directory unavailable or already in use");
    }
    ~Lock() {
        if (fd >= 0)
            close(fd);
    }
#endif
};
} // namespace
std::vector<string> addresses() {
    std::vector<string> out;
#ifdef _WIN32
    ULONG size = 15 * 1024;
    std::vector<unsigned char> buffer(size);
    for (int attempt = 0; attempt < 3; ++attempt) {
        buffer.resize(size);
        auto* list = reinterpret_cast<IP_ADAPTER_ADDRESSES*>(buffer.data());
        auto result = GetAdaptersAddresses(
            AF_INET, GAA_FLAG_SKIP_ANYCAST | GAA_FLAG_SKIP_MULTICAST | GAA_FLAG_SKIP_DNS_SERVER, nullptr,
            list, &size);
        if (result == ERROR_BUFFER_OVERFLOW)
            continue;
        if (result != NO_ERROR)
            break;
        for (auto* it = list; it; it = it->Next) {
            if (it->OperStatus != IfOperStatusUp || it->IfType == IF_TYPE_SOFTWARE_LOOPBACK)
                continue;
            for (auto* ip = it->FirstUnicastAddress; ip; ip = ip->Next) {
                auto* addr = reinterpret_cast<sockaddr_in*>(ip->Address.lpSockaddr);
                char host[INET_ADDRSTRLEN];
                if (addr && addr->sin_family == AF_INET &&
                    InetNtopA(AF_INET, &addr->sin_addr, host, sizeof host))
                    out.emplace_back(host);
            }
        }
        break;
    }
#else
    ifaddrs* list = nullptr;
    if (getifaddrs(&list) == 0) {
        for (auto* it = list; it; it = it->ifa_next) {
            if (!it->ifa_addr || it->ifa_addr->sa_family != AF_INET || !(it->ifa_flags & IFF_UP) ||
                (it->ifa_flags & IFF_LOOPBACK))
                continue;
            char host[INET_ADDRSTRLEN];
            if (inet_ntop(AF_INET, &reinterpret_cast<sockaddr_in*>(it->ifa_addr)->sin_addr, host,
                          sizeof host))
                out.emplace_back(host);
        }
        freeifaddrs(list);
    }
#endif
    out.emplace_back("127.0.0.1");
    return out;
}
string destination(string_view invite) {
    return parse(invite).endpoint;
}
void writeInvite(const Path& path, const string& invite) {
    parse(invite);
    storePrivate(path, invite + "\n");
}
string readInvite(const Path& path) {
    auto s = readFile(path);
    while (!s.empty() && std::isspace(static_cast<unsigned char>(s.back())))
        s.pop_back();
    parse(s);
    return s;
}
struct Host::Impl {
    struct Player {
        string id, route;
        Clock::time_point last{};
        bool ready = false;
    };
    Socket sock{ZMQ_ROUTER};
    Lock lock;
    Key keys;
    string room = randomId();
    Path file;
    int port;
    std::array<Player, 6> players;
    std::optional<Match> match;
    int opening = 0, encodedRevision = -1;
    string snapshot;
    const string& record() {
        if (!match)
            snapshot = opening ? "council " + to_string(opening) : "lobby";
        else if (encodedRevision != match->revision()) {
            snapshot = match->encode();
            encodedRevision = match->revision();
        }
        return snapshot;
    }
    Clock::time_point idleSince{};
    unsigned connected() const {
        unsigned bits = 0;
        for (int i = 0; i < 6; ++i)
            if (!players[i].route.empty())
                bits |= 1u << i;
        return bits;
    }
    unsigned prepared() const {
        unsigned bits = 0;
        for (int i = 0; i < 6; ++i)
            if (players[i].ready)
                bits |= 1u << i;
        return bits;
    }
    void save() {
        if (file.empty())
            return;
        string data = string(protocol) + " " + keys.secret + " " + room;
        for (auto& p : players)
            data += " " + (match && !p.id.empty() ? p.id : "-");
        storePrivate(file, data + "\n" + record() + "\n");
    }
    void restore() {
        auto data = readFile(file, stateLimit);
        std::istringstream input(data);
        string version, secret, session;
        if (!(input >> version >> secret >> room) || version != protocol || secret.size() != 40 ||
            !hex(room, 32))
            throw std::runtime_error("Invalid server checkpoint");
        std::copy(secret.begin(), secret.end(), keys.secret);
        check(zmq_curve_public(keys.pub, keys.secret));
        unsigned mask = 0;
        for (int i = 0; i < 6; ++i) {
            auto& id = players[i].id;
            if (!(input >> id))
                throw std::runtime_error("Incomplete server checkpoint");
            if (id == "-")
                id.clear();
            else if (hex(id, 32))
                mask |= 1u << i;
            else
                throw std::runtime_error("Invalid seat data");
        }
        input.ignore(1);
        if (!std::getline(input, session))
            throw std::runtime_error("Missing campaign journal");
        opening = lobbyOpening(session);
        if (!opening && session != "lobby") {
            match = Match::decode(session);
            opening = match->opening();
        }
        if (mask != (match ? match->mask() : 0u))
            throw std::runtime_error("Seat mismatch");
    }
    Impl(const string& bind, int number, const Path& dir, int year) : port(number), opening(year) {
        if (year && !validYear(year))
            throw std::invalid_argument("Choose 1444, 1836 or 1936");
        if (number < 0 || number > 65535 || !validHost(bind))
            throw std::invalid_argument("Invalid bind address or port");
        if (!dir.empty()) {
            lock.acquire(dir);
            file = dir / "room.dat";
            if (std::filesystem::exists(file))
                restore();
        }
        sock.set(ZMQ_CURVE_SERVER, 1);
        sock.key(ZMQ_CURVE_SECRETKEY, keys.secret);
        sock.set(ZMQ_ROUTER_MANDATORY, 1);
        auto address = "tcp://" + bind + ":" + (port ? to_string(port) : "*");
        check(zmq_bind(sock.s, address.c_str()));
        char endpoint[512];
        size_t len = sizeof(endpoint);
        check(zmq_getsockopt(sock.s, ZMQ_LAST_ENDPOINT, endpoint, &len));
        string ep(endpoint);
        port = std::stoi(ep.substr(ep.rfind(':') + 1));
        if (!file.empty() && !std::filesystem::exists(file))
            save();
    }
    void reply(const string& route, const string& text) {
        if (sock.send(route, ZMQ_SNDMORE))
            sock.send(text);
    }
    void update(int i) {
        reply(players[i].route, "STATE " + to_string(i) + " " + to_string(connected()) + " " +
                                    to_string(prepared()) + " " + record());
    }
    void broadcast() {
        for (int i = 0; i < 6; ++i)
            if (!players[i].route.empty())
                update(i);
    }
    void disconnect(int i) {
        if (match)
            players[i].route.clear();
        else
            players[i] = {};
    }
    void receive(const string& route, const string& text) {
        std::istringstream in(text);
        string version, access, id, cmd;
        int preferred;
        if (!(in >> version >> access >> id >> preferred >> cmd))
            return;
        auto error = [&](string_view reason) { reply(route, "ERROR " + string(reason)); };
        if (version != protocol)
            return error("Incompatible game version");
        if (access != room || !hex(id, 32) || preferred < 0 || preferred >= 6)
            return error("Invitation rejected");
        int seat = -1;
        for (int i = 0; i < 6; i++) {
            if (players[i].route == route && players[i].id != id)
                return error("Connection already assigned");
            if (players[i].id == id)
                seat = i;
        }
        bool changed = false;
        if (seat < 0) {
            if (cmd != "SYNC")
                return error("Join the room first");
            if (match)
                return error("Match started. Rejoin using your original profile");
            for (int j = 0; j < 6; ++j) {
                int f = (preferred + j) % 6;
                if (players[f].id.empty()) {
                    seat = f;
                    break;
                }
            }
            if (seat < 0)
                return error("Room is full");
            players[seat].id = id;
            changed = true;
        }
        auto& user = players[seat];
        auto now = Clock::now();
        if (user.route != route) {
            if (cmd != "SYNC")
                return error("Reconnect first");
            if (!user.route.empty() && now - user.last < timeout)
                return error("This profile is already connected");
            user.route = route;
            changed = true;
        }
        user.last = now;
        if (cmd == "LEAVE") {
            disconnect(seat);
            broadcast();
            return;
        }
        if (cmd == "SYNC") {
            int rev = -1;
            unsigned known = 0;
            if (changed)
                broadcast();
            else if (match && match->cooperative() && (in >> rev >> known) && rev == match->revision() &&
                     known == connected())
                reply(route, "CURRENT " + to_string(rev));
            else
                update(seat);
            return;
        }
        if (cmd == "PICK" && !match) {
            int target;
            if (!(in >> target) || target < 0 || target >= 6 || !players[target].id.empty())
                return error("Power unavailable");
            user.ready = false;
            std::swap(user, players[target]);
        } else if (cmd == "READY" && !match) {
            int value;
            if (!(in >> value) || (value != 0 && value != 1))
                return error("Invalid ready state");
            user.ready = value;
            auto mask = connected();
            if (std::popcount(mask) >= 2 && mask == prepared()) {
                match.emplace(mask, opening);
                save();
            }
        } else if (cmd == "PLAY" && match) {
            int revision, code;
            if (!(in >> revision >> code) || !match->submit(seat, revision, code))
                return error("Order refused. Check your turn and resources");
            idleSince = {};
            save();
        } else
            return error("Command unavailable");
        broadcast();
    }
    void poll(int timeoutMs) {
        if (timeoutMs > 0) {
            zmq_pollitem_t item{sock.s, 0, ZMQ_POLLIN, 0};
            if (zmq_poll(&item, 1, timeoutMs) < 0 && zmq_errno() != EINTR)
                check(-1);
        }
        string route, data;
        for (int i = 0; i < 48 && sock.receive(&route, data); ++i)
            if (!data.empty())
                receive(route, data);
        auto now = Clock::now();
        bool changed = false;
        for (int i = 0; i < 6; i++)
            if (!players[i].route.empty() && now - players[i].last >= timeout) {
                disconnect(i);
                changed = true;
            }
        if (match && match->active() >= 0 && players[match->active()].route.empty() &&
            (connected() & match->living())) {
            if (idleSince == Clock::time_point{})
                idleSince = now;
            if (now - idleSince >= grace) {
                match->submit(match->active(), match->revision(), Match::pass);
                save();
                changed = true;
                idleSince = {};
            }
        } else
            idleSince = {};
        if (changed)
            broadcast();
    }
};
Host::Host(const string& bind, int port, const Path& dir, int opening)
    : impl(std::make_unique<Impl>(bind, port, dir, opening)) {}
Host::~Host() = default;
int Host::port() const {
    return impl->port;
}
string Host::invite(const string& addr) const {
    if (!validHost(addr))
        throw std::invalid_argument("Invalid advertised hostname");
    // A hexadecimal public identity stays intact through chat URL formatting.
    unsigned char bytes[32];
    char identity[65];
    if (!zmq_z85_decode(bytes, impl->keys.pub))
        throw std::runtime_error("Server identity unavailable");
    sodium_bin2hex(identity, sizeof(identity), bytes, sizeof(bytes));
    return "globe://" + addr + ":" + to_string(port()) + "/" + identity + "/" + impl->room;
}
void Host::poll(int timeoutMs) {
    impl->poll(timeoutMs);
}

struct Client::Impl {
    Socket sock{ZMQ_DEALER};
    Invite invite;
    string prefix, lastState;
    Clock::time_point next{}, response = Clock::now(), sent{};
    bool outstanding = false, closed = false;
    Impl(const string& url, int preferred, const Path& profile) : invite(parse(url)) {
        if (preferred < 0 || preferred >= 6)
            throw std::invalid_argument("Invalid faction");
        Key keys;
        unsigned char identity[32];
        if (sodium_hex2bin(identity, sizeof(identity), invite.server.data(), invite.server.size(), nullptr,
                           nullptr, nullptr) != 0)
            throw std::runtime_error("Invalid server identity");
        check(zmq_setsockopt(sock.s, ZMQ_CURVE_SERVERKEY, identity, sizeof(identity)));
        sock.key(ZMQ_CURVE_PUBLICKEY, keys.pub);
        sock.key(ZMQ_CURVE_SECRETKEY, keys.secret);
        sock.set(ZMQ_IMMEDIATE, 1);
        sock.set(ZMQ_CONNECT_TIMEOUT, 4000);
        sock.set(ZMQ_RECONNECT_IVL, 500);
        sock.set(ZMQ_LINGER, 100);
        string id = randomId();
        if (!profile.empty()) {
            auto path = profile / (invite.server + ".seat");
            if (std::filesystem::exists(path))
                id = readFile(path);
            else
                storePrivate(path, id);
            if (!hex(id, 32))
                throw std::runtime_error("Invalid player profile");
        }
        prefix = string(protocol) + " " + invite.room + " " + id + " " + to_string(preferred) + " ";
        check(zmq_connect(sock.s, ("tcp://" + invite.endpoint).c_str()));
    }
    bool send(const string& cmd) { return !closed && sock.send(prefix + cmd); }
};
Client::Client(const string& url, int preferred, const Path& profile)
    : impl(std::make_unique<Impl>(url, preferred, profile)) {}
Client::~Client() {
    leave();
}
string Client::endpoint() const {
    return impl->invite.endpoint;
}
void Client::choose(int faction) {
    if (connected && !match)
        impl->send("PICK " + to_string(faction));
}
void Client::setReady(bool value) {
    if (connected && !match)
        impl->send(value ? "READY 1" : "READY 0");
}
void Client::leave() {
    if (!impl->closed) {
        if (connected)
            impl->send("LEAVE");
        impl->closed = true;
    }
}
bool Client::mayAct() const {
    return connected && match && match->active() == seat && !impl->outstanding;
}
bool Client::submit(int code) {
    if (!mayAct())
        return false;
    if (!impl->send("PLAY " + to_string(match->revision()) + " " + to_string(code)))
        return false;
    impl->outstanding = true;
    impl->sent = Clock::now();
    return true;
}
bool Client::poll() {
    auto& io = *impl;
    if (io.closed)
        return false;
    auto now = Clock::now();
    bool changed = false;
    if (now >= io.next) {
        bool queued = io.send(connected && match && match->cooperative() && !io.outstanding
                                  ? "SYNC " + to_string(match->revision()) + " " + to_string(present)
                                  : "SYNC");
        io.next = now + (queued ? 1500ms : 150ms);
    }
    string data;
    for (int count = 0; count < 32 && io.sock.receive(nullptr, data); ++count) {
        if (data.starts_with("ERROR ")) {
            status = data.substr(6, 100);
            io.outstanding = false;
            if (seat < 0 && status != "This profile is already connected")
                io.closed = true;
            changed = true;
            continue;
        }
        if (match && connected && data == "CURRENT " + to_string(match->revision())) {
            io.response = now;
            continue;
        }
        if (!data.starts_with("STATE "))
            continue;
        io.response = now;
        if (io.lastState == data && connected)
            continue;
        std::istringstream input(data.substr(6));
        int mine;
        unsigned mask, rdy;
        string journal;
        if (!(input >> mine >> mask >> rdy) || mine < 0 || mine >= 6 || mask > 63 || rdy > 63 ||
            !(mask & (1u << mine)))
            throw std::runtime_error("Invalid lobby state");
        input.ignore(1);
        std::getline(input, journal);
        int start = lobbyOpening(journal);
        if (journal != "lobby" && !start) {
            if (!match) {
                match = Match::decode(journal);
                io.outstanding = false;
            } else if (match->update(journal))
                io.outstanding = false;
            if (!(match->mask() & (1u << mine)))
                throw std::runtime_error("Invalid faction assignment");
            opening = match->opening();
        } else {
            if (match)
                throw std::runtime_error("Room returned to lobby");
            opening = start;
        }
        io.lastState = data;
        seat = mine;
        present = mask;
        ready = rdy;
        connected = true;
        status = match     ? "Connected"
                 : opening ? "Council of Aster, " + to_string(opening) + "   /   Choose a seat and mark ready"
                           : "Choose a power and mark ready";
        changed = true;
    }
    if (!io.closed && now - io.response > timeout && (connected || status == "Connecting...")) {
        connected = false;
        status = "No response. Retrying the server...";
        changed = true;
    }
    if (io.outstanding && now - io.sent > timeout) {
        status = "Order unconfirmed. Checking the server...";
        io.outstanding = false;
        io.lastState.clear();
        io.next = {};
        changed = true;
    }
    return changed;
}
} // namespace globe::net
