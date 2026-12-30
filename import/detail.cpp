#include "detail.hpp"
#include <algorithm>
#include <bit>
#include <cstring>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string_view>
#include <vector>

namespace {
using namespace globe::detail_format;
namespace fs = std::filesystem;
using Bytes = std::vector<uint8_t>;

void put32(uint8_t* p, uint32_t value) {
    if constexpr (std::endian::native == std::endian::big)
        value = std::byteswap(value);
    std::memcpy(p, &value, 4);
}

int encode(const uint8_t* src, uint8_t* out) {
    if (std::all_of(src + 1, src + pixels, [first = *src](auto x) { return x == first; })) {
        *out = *src;
        return 1;
    }
    int n = 0;
    for (int y = 0; y < tile; y += block) {
        for (int x = 0; x < tile; x += block) {
            const uint8_t* p = src + y * tile + x;
            uint8_t low = 255, high = 0;
            for (int j = 0; j < block; ++j) {
                for (int i = 0; i < block; ++i) {
                    low = std::min(low, p[j * tile + i]);
                    high = std::max(high, p[j * tile + i]);
                }
            }
            const int bits = std::bit_width(unsigned(high - low));
            if (n + 2 + bits * block >= pixels) {
                std::memcpy(out, src, pixels);
                return pixels;
            }
            out[n++] = low;
            out[n++] = uint8_t(bits);
            for (int j = 0; j < block; ++j) {
                uint64_t row = 0;
                for (int i = 0; i < block; ++i)
                    row |= uint64_t(p[j * tile + i] - low) << (i * bits);
                if constexpr (std::endian::native == std::endian::big)
                    row = std::byteswap(row);
                std::memcpy(out + n, &row, bits);
                n += bits;
            }
        }
    }
    return n;
}

void process(const fs::path& raw, const fs::path& path, bool build) {
    if (fs::file_size(raw) != extent * extent)
        throw std::runtime_error("Expected exactly 32768 x 32768 bytes");
    std::ifstream in(raw, std::ios::binary);
    in.exceptions(std::ios::failbit | std::ios::badbit);
    std::ofstream out;
    Bytes index(dataOffset);
    std::copy(header.begin(), header.end(), index.begin());
    globe::Detail reader(build ? fs::path{} : path, {});
    if (build) {
        out.exceptions(std::ios::failbit | std::ios::badbit);
        out.open(path, std::ios::binary | std::ios::noreplace);
        out.write(reinterpret_cast<char*>(index.data()), index.size());
    } else if (!reader.packed())
        throw std::runtime_error("Invalid pack or directory");

    Bytes strip(extent * tile), original(pixels), payload(pixels);
    for (int y = 0; y < extent; y += tile) {
        in.read(reinterpret_cast<char*>(strip.data()), strip.size());
        for (int x = 0; x < extent; x += tile) {
            for (int k = 0; k < tile; ++k)
                std::memcpy(original.data() + k * tile, strip.data() + k * extent + x, tile);
            if (build) {
                int n = encode(original.data(), payload.data());
                uint8_t* entry = index.data() + header.size() + 8 * (y / tile * across + x / tile);
                put32(entry, n);
                put32(entry + 4, checksum(payload.data(), n));
                out.write(reinterpret_cast<char*>(payload.data()), n);
            } else if (!reader.readPatch(x + tile / 2, y + tile / 2, tile, payload.data()) ||
                       payload != original) {
                throw std::runtime_error("Unreadable or mismatched tile at " + std::to_string(x) + "," +
                                         std::to_string(y));
            }
        }
    }
    if (build) {
        out.seekp(0).write(reinterpret_cast<char*>(index.data()), index.size());
        out.close();
    }
    std::cout << (build ? "Wrote " : "Verified ") << count << " tiles, " << fs::file_size(path) << " bytes\n";
}
} // namespace
int main(int argc, char** argv) {
    if (argc != 4 || (std::string_view(argv[1]) != "build" && std::string_view(argv[1]) != "verify")) {
        std::cerr << "Usage: detail build|verify RAW PACK\n";
        return 2;
    }
    try {
        process(argv[2], argv[3], std::string_view(argv[1]) == "build");
    } catch (const std::exception& e) {
        std::cerr << "Detail pack: " << e.what() << '\n';
        return 1;
    }
}
