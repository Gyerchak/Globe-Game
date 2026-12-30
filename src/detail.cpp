#include "detail.hpp"
#include <algorithm>
#include <bit>
#include <cstring>
#include <fstream>
#ifndef _WIN32
#include <cerrno>
#include <fcntl.h>
#include <unistd.h>
#endif

namespace globe {
using namespace detail_format;

uint32_t detail_format::checksum(const uint8_t* p, int size) {
    uint32_t a = 1, b = 0;
    while (size > 0) {
        const int n = std::min(size, 4096);
        for (int i = 0; i < n; ++i) {
            a += *p++;
            b += a;
        }
        a %= 65521;
        b %= 65521;
        size -= n;
    }
    return b << 16 | a;
}

namespace {
struct File {
#ifdef _WIN32
    std::ifstream stream;
    bool open(const std::filesystem::path& path) {
        stream.open(path, std::ios::binary);
        return stream.good();
    }
    bool read(int at, int n, uint8_t* dst) {
        return bool(stream.seekg(at).read(reinterpret_cast<char*>(dst), n));
    }
#else
    int fd = -1;
    ~File() {
        if (fd >= 0)
            close(fd);
    }
    bool open(const std::filesystem::path& path) {
        fd = ::open(path.c_str(), O_RDONLY | O_CLOEXEC);
        return fd >= 0;
    }
    bool read(int at, int n, uint8_t* dst) {
        while (n > 0) {
            auto k = pread(fd, dst, n, at);
            if (k < 0 && errno == EINTR)
                continue;
            if (k <= 0)
                return false;
            dst += k;
            at += int(k);
            n -= int(k);
        }
        return true;
    }
#endif
};

uint32_t le32(const uint8_t* p) {
    uint32_t word;
    std::memcpy(&word, p, 4);
    if constexpr (std::endian::native == std::endian::big)
        word = std::byteswap(word);
    return word;
}

// An 8×8 block stores its minimum and width, then 8 rows. Each row
// holds eight little-endian residuals in exactly 'width' bytes.
template <int bits> void expand(const uint8_t* p, uint8_t* dst, uint8_t base) {
    for (int y = 0; y < block; ++y) {
        uint64_t row = 0;
        std::memcpy(&row, p, bits);
        if constexpr (std::endian::native == std::endian::big)
            row = std::byteswap(row);
        for (int x = 0; x < block; ++x)
            dst[y * tile + x] = uint8_t(base + ((row >> (bits * x)) & ((1u << bits) - 1)));
        p += bits;
    }
}

bool unpack(const uint8_t* p, int n, uint8_t* dst) {
    if (n == 1) {
        std::memset(dst, *p, pixels);
        return true;
    }
    if (n == pixels) {
        std::memcpy(dst, p, pixels);
        return true;
    }
    constexpr decltype(&expand<0>) decoders[] = {expand<0>, expand<1>, expand<2>, expand<3>, expand<4>,
                                                 expand<5>, expand<6>, expand<7>, expand<8>};
    for (int y = 0; y < tile; y += block) {
        for (int x = 0; x < tile; x += block) {
            if (n < 2)
                return false;
            const auto base = *p++, bits = *p++;
            n -= 2;
            if (bits > 8 || n < block * bits)
                return false;
            decoders[bits](p, dst + y * tile + x, base);
            p += block * bits;
            n -= block * bits;
        }
    }
    return n == 0;
}

bool validFile(const std::filesystem::path& path, uintmax_t& size) {
    std::error_code ec;
    if (path.empty() || !std::filesystem::is_regular_file(path, ec))
        return false;
    size = std::filesystem::file_size(path, ec);
    return !ec;
}
} // namespace

struct Detail::State {
    File pack, raw;
    bool usePack = false, useRaw = false;
    uint64_t bytes = 0, clock = 0;
    struct Entry {
        int at, size;
        uint32_t sum;
    };
    std::array<Entry, count> index;
    struct Slot {
        int id = -1;
        uint64_t stamp = 0;
        std::unique_ptr<uint8_t[]> values;
    };
    // A non-aligned 1536² request intersects at most 49 tiles.
    std::array<Slot, 64> cache;
    std::array<uint8_t, pixels> scratch;

    bool loadIndex(const std::filesystem::path& path) {
        uintmax_t size;
        if (!validFile(path, size) || size < dataOffset + count || size > dataOffset + count * pixels ||
            !pack.open(path))
            return false;
        auto dir = std::make_unique_for_overwrite<uint8_t[]>(dataOffset);
        if (!pack.read(0, dataOffset, dir.get()) || std::memcmp(dir.get(), header.data(), header.size()))
            return false;
        const auto* p = dir.get() + header.size();
        int at = dataOffset;
        for (auto& entry : index) {
            const auto n = le32(p);
            if (n != 1 && (n < 2 * (pixels / (block * block)) || n > pixels || n % block))
                return false;
            entry = {at, int(n), le32(p + 4)};
            at += int(n);
            p += 8;
        }
        return uintmax_t(at) == size;
    }

    const uint8_t* get(int id) {
        auto* slot = &cache.front();
        for (auto& s : cache) {
            if (s.id == id) {
                s.stamp = ++clock;
                return s.values.get();
            }
            if (s.stamp < slot->stamp)
                slot = &s;
        }
        const auto [at, n, sum] = index[id];
        if (!pack.read(at, n, scratch.data()))
            return nullptr;
        bytes += n;
        if (checksum(scratch.data(), n) != sum)
            return nullptr;
        if (!slot->values)
            slot->values = std::make_unique_for_overwrite<uint8_t[]>(pixels);
        if (!unpack(scratch.data(), n, slot->values.get()))
            return nullptr;
        slot->id = id;
        slot->stamp = ++clock;
        return slot->values.get();
    }

    bool tiled(int left, int64_t top, int side, uint8_t* dst) {
        for (int row = 0; row < side;) {
            const auto start = top + row;
            const int y = int(std::clamp<int64_t>(start, 0, extent - 1));
            // Outside the raster, repeat one source row for the whole polar strip.
            int rows = side - row;
            int stride = 0;
            if (start < 0)
                rows = int(std::min<int64_t>(rows, -start));
            else if (start < extent) {
                rows = std::min(rows, tile - y % tile);
                stride = tile;
            }
            for (int col = 0; col < side;) {
                const int x = (left + col) % extent;
                const int len = std::min(side - col, tile - x % tile);
                const auto* p = get(y / tile * across + x / tile);
                if (!p)
                    return false;
                p += y % tile * tile + x % tile;
                for (int k = 0; k < rows; ++k)
                    std::memcpy(dst + (row + k) * side + col, p + k * stride, len);
                col += len;
            }
            row += rows;
        }
        return true;
    }
};

Detail::Detail(std::filesystem::path packedPath, std::filesystem::path rawPath)
    : state(std::make_unique<State>()) {
    state->usePack = state->loadIndex(packedPath);
    uintmax_t size;
    state->useRaw = validFile(rawPath, size) && size == extent * extent && state->raw.open(rawPath);
}
Detail::~Detail() = default;
bool Detail::available() const {
    return state->usePack || state->useRaw;
}
bool Detail::packed() const {
    return state->usePack;
}
uint64_t Detail::bytesRead() const {
    return state->bytes;
}

bool Detail::readPatch(int xCenter, int yCenter, int side, uint8_t* dst) {
    if (!dst || side < 1 || side > extent)
        return false;
    const int left = (xCenter % extent + 2 * extent - side / 2) % extent;
    const int64_t top = int64_t(yCenter) - side / 2;
    if (state->usePack) {
        if (state->tiled(left, top, side, dst))
            return true;
        state->usePack = false;
    }
    if (!state->useRaw)
        return false;
    const int first = std::min(side, extent - left);
    int prev = -1;
    for (int row = 0; row < side; ++row, dst += side) {
        const int at = extent * int(std::clamp<int64_t>(top + row, 0, extent - 1));
        if (prev == at) {
            std::memcpy(dst, dst - side, side);
            continue;
        }
        if (!state->raw.read(at + left, first, dst) ||
            (first < side && !state->raw.read(at, side - first, dst + first)))
            return false;
        state->bytes += side;
        prev = at;
    }
    return true;
}
} // namespace globe
