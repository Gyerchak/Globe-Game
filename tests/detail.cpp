#include "detail.hpp"
#include <algorithm>
#include <chrono>
#include <fstream>
#include <iostream>
#include <limits>
#include <random>
#include <stdexcept>
#include <vector>

namespace {
using namespace globe::detail_format;
using globe::Detail;
using Bytes = std::vector<uint8_t>;
namespace fs = std::filesystem;
using Clock = std::chrono::steady_clock;

void check(bool value, const char* message) {
    if (!value)
        throw std::runtime_error(message);
}
void put32(uint8_t* dst, uint32_t v) {
    for (int i = 0; i < 4; ++i)
        dst[i] = uint8_t(v >> (8 * i));
}

void fixtures(const fs::path& raw) {
    // All tiles are constant except the first. Its 8x8 blocks include every bit width.
    constexpr int first = 2 * (pixels / 64) + 8 * (1 + 2 + 3 + 4 + 5 + 6 + 7 + 8);
    Bytes file(dataOffset + first + count - 1, 0);
    std::copy(header.begin(), header.end(), file.begin());
    auto* entry = file.data() + header.size();
    auto* payload = file.data() + dataOffset;
    int pos = 0;
    for (int bits = 1; bits <= 8; ++bits) {
        payload[pos++] = 0;
        payload[pos++] = uint8_t(bits);
        std::fill_n(payload + pos, 8 * bits, 255);
        pos += 8 * bits;
    }
    put32(entry, first);
    put32(entry + 4, checksum(payload, first));
    for (int id = 1; id < count; ++id) {
        auto* p = payload + first + id - 1;
        *p = uint8_t(id);
        put32(entry + 8 * id, 1);
        put32(entry + 8 * id + 4, checksum(p, 1));
    }
    const auto path = fs::temp_directory_path() /
                      ("globe-detail-" + std::to_string(Clock::now().time_since_epoch().count()));
    auto write = [&] {
        std::ofstream out(path, std::ios::binary);
        check(bool(out.write(reinterpret_cast<char*>(file.data()), file.size())), "fixture write failed");
    };
    write();
    Bytes patch(1536 * 1536);
    {
        Detail d(path, {});
        check(d.available() && d.packed(), "valid pack refused");
        check(!d.readPatch(0, 0, 1, nullptr) && !d.readPatch(0, 0, 0, patch.data()) &&
                  !d.readPatch(0, 0, extent + 1, patch.data()),
              "invalid patch accepted");
        check(d.readPatch(0, 0, 1536, patch.data()), "seam patch failed");
        check(patch[767] == 127 && patch[768] == 1 && patch[768 + 7 * 8] == 255 && patch[768 + 8 * 8] == 0,
              "north or seam sample mismatch");
        auto bytes = d.bytesRead();
        check(d.readPatch(0, 0, 1536, patch.data()) && d.bytesRead() == bytes,
              "cache miss on identical patch");
        check(
            d.readPatch(std::numeric_limits<int>::min(), std::numeric_limits<int>::max(), 1, patch.data()) &&
                patch[0] == 128,
            "extreme coordinate failed");
    }
    check(!Detail({}, path).available(), "short raw accepted");
    payload[0]++;
    write();
    check(!Detail(path, {}).readPatch(0, 0, 1, patch.data()), "bad checksum accepted");
    if (!raw.empty()) {
        Detail fallback(path, raw), original({}, raw);
        Bytes expected(patch.size());
        check(fallback.packed() && fallback.readPatch(0, 0, 1536, patch.data()) && !fallback.packed() &&
                  original.readPatch(0, 0, 1536, expected.data()) && patch == expected,
              "bad full-patch fallback");
    }
    payload[1] = 9;
    put32(entry + 4, checksum(payload, first));
    write();
    check(!Detail(path, {}).readPatch(0, 0, 1, patch.data()), "invalid bit width accepted");
    // A plausible bit width with too few bytes to decode the last row.
    payload[1] = 2;
    put32(entry + 4, checksum(payload, first));
    write();
    check(!Detail(path, {}).readPatch(0, 0, 1, patch.data()), "malformed block length accepted");
    auto saved = file.back();
    file.pop_back();
    write();
    check(!Detail(path, {}).available(), "truncated pack accepted");
    file.push_back(saved);
    put32(entry, 0xffffffffu);
    write();
    check(!Detail(path, {}).available(), "invalid length accepted");
    put32(entry, first);
    file[header.size() - 1]++;
    write();
    check(!Detail(path, {}).available(), "unknown version accepted");
    fs::remove(path);
}

void real(const fs::path& raw, const fs::path& pack) {
    constexpr int side = 1536;
    Detail a({}, raw), b(pack, {});
    check(a.available() && !a.packed() && b.packed(), "expected raw and packed maps");
    Bytes x(side * side), y(side * side);
    auto compare = [&](int cx, int cy, int n) {
        check(a.readPatch(cx, cy, n, x.data()) && b.readPatch(cx, cy, n, y.data()), "read failed");
        check(std::equal(x.begin(), x.begin() + n * n, y.begin()), "patch bytes differ");
    };
    for (int i : {0, 1, extent - 1, extent, -321})
        for (int j : {0, extent / 2, extent - 1, extent})
            compare(i, j, side);
    std::mt19937 rng(42);
    for (int i = 0; i < 80; ++i)
        compare(int(rng() % extent), int(rng() % extent), i % 2 ? side : int(rng() % side) + 1);
    // Warm OS cache from comparisons. Report actual bytes requested from
    // the file rather than physical disk activity or GPU upload cost.
    for (int step : {0, 321}) {
        for (bool packed : {false, true}) {
            Detail d(packed ? pack : fs::path{}, raw);
            check(d.readPatch(18000, 7000, side, x.data()), "warm-up failed");
            const auto before = d.bytesRead();
            const auto start = Clock::now();
            constexpr int samples = 64;
            for (int i = 1; i <= samples; ++i) {
                int dx = (i % 32 <= 16 ? i % 32 : 32 - i % 32) * step;
                check(d.readPatch(18000 + dx, 7000, side, x.data()), "benchmark read failed");
            }
            auto elapsed = std::chrono::duration<double, std::micro>(Clock::now() - start).count();
            check(d.packed() == packed, "unexpected fallback");
            std::cout << (packed ? "pack" : "raw") << " step " << step << ", mean " << elapsed / samples
                      << " us, " << (d.bytesRead() - before) / samples << " bytes/patch\n";
        }
    }
}
} // namespace

int main(int argc, char** argv) {
    try {
        check(argc == 1 || argc == 3, "Usage: detail-tests [RAW PACK]");
        fixtures(argc == 3 ? argv[1] : "");
        if (argc == 3)
            real(argv[1], argv[2]);
        std::cout << "Detail tests passed\n";
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
