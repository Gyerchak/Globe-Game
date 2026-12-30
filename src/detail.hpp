#pragma once
#include <array>
#include <cstdint>
#include <filesystem>
#include <memory>

namespace globe {
// One reader per worker. The two sources must describe the same Earth.
class Detail {
  public:
    explicit Detail(std::filesystem::path packed, std::filesystem::path raw);
    ~Detail();
    bool available() const;
    bool packed() const;
    // Write side * side bytes. Longitude wraps, latitude clamps at each pole.
    bool readPatch(int xCenter, int yCenter, int side, uint8_t* dst);
    uint64_t bytesRead() const; // source payload, excluding the pack directory

  private:
    struct State;
    std::unique_ptr<State> state;
};

namespace detail_format {
constexpr int extent = 32768, tile = 256, across = extent / tile;
constexpr int count = across * across, pixels = tile * tile;
constexpr int block = 8;
// Version 1, fixed 32K map and 256² tiles. Each row-major directory entry
// contains the payload length and Adler-32 of the payload (both LE uint32).
constexpr std::array<uint8_t, 8> header{'G', 'L', 'B', '3', '2', 'K', 0, 1};
constexpr int dataOffset = header.size() + count * 8;
uint32_t checksum(const uint8_t* p, int size);
} // namespace detail_format
} // namespace globe
