#include "map.hpp"
#include <charconv>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>
using globe::Hex;

void check(bool valid, const char* message) {
    if (!valid)
        throw std::runtime_error(message);
}

globe::vec2 lonlat(double x, double y) {
    return {float(x * (360. / 65536) - 180.), float(90. - y * (180. / 32768))};
}

void compareLand(const char* compact, const char* original) {
    std::ifstream ranges(compact), archive(original);
    std::string line;
    int previous = 0, records = 0, runs = 0;
    for (int first, length; ranges >> first >> length;) {
        check(first > previous && length > 0 && length <= Hex::cols * Hex::rows &&
                  first <= Hex::cols * Hex::rows - length + 1,
              "bad land range");
        ++runs;
        for (int id = first; id < first + length; ++id) {
            check(bool(std::getline(archive, line)), "short archive");
            int old = 0;
            auto [end, ec] = std::from_chars(line.data(), line.data() + line.size(), old);
            check(ec == std::errc{} && end != line.data() + line.size() && *end == ';' && old == id,
                  "archived land ID differs");
            check((id - 1) % 6309 <= 6306 && (id - 1) / 6309 <= 3641, "land assigned to padding");
            ++records;
            previous = id;
        }
    }
    check(ranges.eof() && !std::getline(archive, line) && archive.eof() && records == 8035692 &&
              runs == 41096,
          "land range count or input failure");
    std::cout << runs << " ranges match " << records << " archived land IDs\n";
}

int main(int argc, char** argv) {
    if (argc == 3)
        compareLand(argv[1], argv[2]);
    else
        check(argc == 1, "usage: survey [land.txt landprovinces.txt]");
    static_assert(Hex::cols == 6309 && Hex::rows == 3643 && Hex::stride == 789);
    check(Hex::at(lonlat(0, 0)).id() == 1 && Hex::at(lonlat(65535, 0)).id() == 6307,
          "first and last northern source samples must differ");
    check(Hex::at(lonlat(0, 32767)).id() == 22971070 && Hex::at(lonlat(65535, 32767)).id() == 22977376,
          "southern edge cells");
    for (float lat : {-90.f, -58.1f, 0.f, 74.9f, 90.f})
        check(Hex::at({-180.f, lat}).id() == Hex::at({180.f, lat}).id(), "two IDs for the date line");
    int centers = 0, clipped = 0;
    for (int row = 0; row <= 3641; ++row) {
        for (int col = 0; col <= 6306; ++col) {
            // Generator rounds centres before marking in-bounds pixels.
            const int cx = std::round(6. * std::sqrt(3.) * (col + .5 * (row & 1))), cy = row * 9;
            if (cx < 65536 && cy < 32768)
                ++centers;
            else
                ++clipped;
            const auto v = Hex::at(lonlat(std::min(65535, cx), std::min(32767, cy)));
            const int id = 1 + row * 6309 + col;
            check(v.id() == id && v.x == col && v.y == row && v.byte() == row * 789 + col / 8 &&
                      v.bit() == (1 << (col % 8)),
                  "ID, clipped centre or bit address differs");
        }
    }
    std::cout << centers << " centre flags, " << clipped << " edge cells without centres, "
              << 6309 * 3643 - centers - clipped << " padding IDs\n";
    check(centers == 22961967 && clipped == 8127, "unexpected centre counts");
    for (int y : {0, 16384, 32767}) {
        auto west = Hex::at(lonlat(0, y));
        auto east = Hex::at(lonlat(65535, y));
        check(west.x == 0 && east.x == 6306, "source seam incorrectly merged");
    }
}
