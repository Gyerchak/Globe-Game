#include "editor.hpp"
#include <algorithm>
#include <array>
#include <charconv>
#include <cmath>
#include <fstream>
#include <stdexcept>

namespace globe {
namespace {
constexpr int w = Planet::w, h = Planet::h, count = Planet::size;
constexpr std::size_t historyLimit = 32; // four MiB of height snapshots
using Byte = std::uint8_t;
using Wide = std::int64_t;

// Fixed-point sine of n*pi/(2*w), using Bhaskara's rational approximation.
// Integer rounding makes the same recorded stroke portable across platforms.
constexpr auto sine = [] {
    std::array<Wide, w + 1> table{};
    for (Wide n = 0; n <= w; ++n) {
        Wide term = n * (2 * w - n);
        table[n] = 32768 * 16 * term / (20 * w * w - 4 * term);
    }
    return table;
}();
constexpr Wide square(Wide n) {
    return n * n;
}
int longitude(int cell) {
    return 2 * (cell % w) + ((cell / w) & 1);
}

// Squared chord distance on the sphere. A circular brush near a pole spans
// many more columns than at the equator. Longitude wraps at the date line.
template <class F> void footprint(int cell, int radius, F visit) {
    if (cell < 0 || cell >= count)
        return;
    if (radius <= 0) {
        visit(cell, 256);
        return;
    }
    int r = std::min(radius, 48), y0 = cell / w, x0 = longitude(cell);
    Wide limit = square(sine[2 * r + 1]);
    for (int y = std::max(0, y0 - r); y <= std::min(h - 1, y0 + r); ++y) {
        Wide latitude = square(sine[2 * std::abs(y - y0)]);
        Wide scale = sine[4 * y + 2 <= w ? 4 * y + 2 : 4 * (h - y) - 2] *
                     sine[4 * y0 + 2 <= w ? 4 * y0 + 2 : 4 * (h - y0) - 2];
        for (int x = 0; x < w; ++x) {
            int dx = std::abs(2 * x + (y & 1) - x0);
            Wide distance = latitude + scale * square(sine[std::min(dx, 2 * w - dx)]) / square(32768);
            if (distance < limit)
                visit(y * w + x, int(256 * (limit - distance) / limit));
        }
    }
}

int average(const std::vector<Byte>& before, int cell) {
    int x = cell % w, y = cell / w;
    int sum = 2 * before[cell] + before[Planet::index(x - 1, y)] + before[Planet::index(x + 1, y)];
    int n = 4;
    for (int row : {y - 1, y + 1}) {
        if (row < 0 || row >= h)
            continue;
        int right = x + (y & 1);
        sum += before[Planet::index(right - 1, row)] + before[Planet::index(right, row)];
        n += 2;
    }
    return (sum + n / 2) / n;
}
} // namespace

Editor::Editor(int level) : heights(count), seaLevel(std::clamp(level, 0, 255)) {}
Editor::Editor(const Planet& p) : Editor(p.seaLevel) {
    if (p.cells.size() != count)
        throw std::invalid_argument("Incomplete planet");
    for (int i = 0; i < count; ++i)
        heights[i] = Byte(p.cells[i].elevation);
}

void Editor::begin() {
    end();
    drawing = true;
}
void Editor::end() {
    drawing = recorded = false;
    previous = -1;
}
void Editor::remember() {
    if (drawing && recorded)
        return;
    past.push_back({heights, seaLevel});
    if (past.size() > historyLimit)
        past.pop_front();
    future.clear();
    recorded = drawing;
}
bool Editor::transfer(std::deque<State>& from, std::deque<State>& to) {
    end();
    if (from.empty())
        return false;
    to.push_back({std::move(heights), seaLevel});
    heights = std::move(from.back().heights);
    seaLevel = from.back().seaLevel;
    from.pop_back();
    return true;
}
bool Editor::undo() {
    return transfer(past, future);
}
bool Editor::redo() {
    return transfer(future, past);
}
bool Editor::clear() {
    end();
    if (std::all_of(heights.begin(), heights.end(), [](Byte v) { return v == 0; }))
        return false;
    remember();
    std::fill(heights.begin(), heights.end(), 0);
    return true;
}

bool Editor::stamp(int cell) {
    std::vector<Byte> before;
    if (brush == Brush::Blend)
        before = heights;
    bool changed = false;
    int power = std::clamp(strength, 1, 64);
    footprint(cell, radius, [&](int i, int weight) {
        int value = heights[i], target = value;
        switch (brush) {
        case Brush::Raise:
            target += power;
            break;
        case Brush::Lower:
            target -= power;
            break;
        case Brush::Sea:
            target = seaLevel - 35;
            break;
        case Brush::Land:
            target = seaLevel + 15;
            break;
        case Brush::Hills:
            target = seaLevel + 80;
            break;
        case Brush::Blend:
            target = average(before, i);
            break;
        }
        target = std::clamp(target, 0, 255);
        if (brush == Brush::Sea || brush == Brush::Land || brush == Brush::Hills)
            weight = std::min(256, weight * 3);
        int next = (value * (256 - weight) + target * weight + 128) / 256;
        if (next != value) {
            if (!changed)
                remember();
            heights[i] = Byte(next);
            changed = true;
        }
    });
    return changed;
}

bool Editor::paint(int cell) {
    if (cell < 0 || cell >= count || heights.size() != count) {
        previous = -1;
        return false;
    }
    if (!drawing)
        return stamp(cell);
    int start = previous;
    previous = cell;
    if (start < 0)
        return stamp(cell);
    // Fill skipped drag samples along the shorter longitude arc.
    int dx = (cell % w - start % w + w + w / 2) % w - w / 2;
    int dy = cell / w - start / w;
    int steps = std::max(std::abs(dx), std::abs(dy));
    bool changed = false;
    for (int k = 1; k <= steps; ++k) {
        int x = start % w + (dx * k + (dx < 0 ? -1 : 1) * (steps / 2)) / steps;
        int y = start / w + (dy * k + (dy < 0 ? -1 : 1) * (steps / 2)) / steps;
        changed |= stamp(Planet::index(x, y));
    }
    return changed;
}

namespace {
constexpr std::string_view levelTag = "# Globe sea-level ";
bool parseHeader(std::string_view text, int& level) {
    constexpr std::string_view space = " \t\r\n\v\f";
    if (!text.starts_with("P5") || text.size() < 3 || space.find(text[2]) == space.npos)
        return false;
    text.remove_prefix(2);
    for (int expected : {w, h, 255}) {
        for (;;) {
            auto pos = text.find_first_not_of(space);
            if (pos == text.npos)
                return false;
            text.remove_prefix(pos);
            if (text.front() != '#')
                break;
            auto stop = text.find_first_of("\r\n");
            if (stop == text.npos)
                return false;
            if (text.starts_with(levelTag)) {
                auto value = text.substr(levelTag.size(), stop - levelTag.size());
                auto [ptr, error] = std::from_chars(value.data(), value.data() + value.size(), level);
                if (error != std::errc{} || ptr != value.data() + value.size() || level < 0 || level > 255)
                    return false;
            }
            text.remove_prefix(stop);
        }
        auto end = text.find_first_of(space);
        if (end == text.npos)
            return false;
        int n;
        auto [ptr, error] = std::from_chars(text.data(), text.data() + end, n);
        if (error != std::errc{} || ptr != text.data() + end || n != expected)
            return false;
        text.remove_prefix(end);
    }
    // Never consume leading raster bytes as whitespace or comments.
    return text.size() == 1 || text == "\r\n";
}
} // namespace

bool Editor::save(const std::filesystem::path& path) const {
    if (heights.size() != count || seaLevel < 0 || seaLevel > 255)
        return false;
    auto tmp = path;
    tmp += ".tmp";
    std::ofstream out(tmp, std::ios::binary);
    if (!out)
        return false;
    out << "P5\n" << levelTag << std::to_string(seaLevel) << "\n512 256\n255\n";
    out.write(reinterpret_cast<const char*>(heights.data()), count);
    out.close();
    if (!out)
        return false;
    std::error_code ec;
    std::filesystem::rename(tmp, path, ec);
    return !ec;
}

bool Editor::load(const std::filesystem::path& path) {
    std::ifstream in(path, std::ios::binary | std::ios::ate);
    if (!in)
        return false;
    auto length = std::streamoff(in.tellg());
    if (length <= count || length > count + 4096)
        return false;
    std::string header(std::size_t(length - count), '\0');
    in.seekg(0);
    int level = seaLevel;
    if (!in.read(header.data(), header.size()) || !parseHeader(header, level))
        return false;
    std::vector<Byte> raster(count);
    if (!in.read(reinterpret_cast<char*>(raster.data()), count) || in.peek() != std::char_traits<char>::eof())
        return false;
    end();
    if (raster != heights || level != seaLevel) {
        remember();
        heights = std::move(raster);
        seaLevel = level;
    }
    return true;
}

void Editor::preview(std::span<Byte> rgba, int hovered) const {
    if (heights.size() != count || rgba.size() < 4 * count)
        throw std::invalid_argument("Incomplete editor texture");
    struct Stop {
        int height, r, g, b;
    };
    // Two distinct stops straddle sea level so even the lowest islands read as land.
    constexpr Stop ramp[] = {{-255, 7, 24, 49},    {-65, 9, 39, 68},    {-12, 21, 94, 122},
                             {0, 53, 146, 151},    {1, 200, 190, 119},  {10, 112, 149, 76},
                             {29, 55, 111, 71},    {60, 160, 137, 88},  {82, 149, 123, 102},
                             {112, 227, 233, 231}, {255, 255, 255, 248}};
    int level = std::clamp(seaLevel, 0, 255);
    for (int i = 0; i < count; ++i) {
        int x = i % w, y = i / w;
        int z = heights[i] - level;
        int j = 1;
        while (ramp[j].height < z)
            ++j;
        auto a = ramp[j - 1], b = ramp[j];
        int slope = heights[Planet::index(x + 1, y)] - heights[Planet::index(x - 1, y)] +
                    heights[Planet::index(x, y + 1)] - heights[Planet::index(x, y - 1)];
        int light = 128 + std::clamp(slope, -32, 32);
        auto shade = [&](int low, int high) {
            int value = low + (high - low) * (z - a.height) / (b.height - a.height);
            return Byte(std::min(255, value * light / 128));
        };
        rgba[4 * i] = shade(a.r, b.r);
        rgba[4 * i + 1] = shade(a.g, b.g);
        rgba[4 * i + 2] = shade(a.b, b.b);
        rgba[4 * i + 3] = 255;
    }
    footprint(hovered, radius, [&](int i, int weight) {
        int opacity = i == hovered ? 256 : weight * std::clamp(radius, 1, 48) < 450 ? 200 : 22;
        int k = i * 4;
        for (int channel : {255, 238, 181}) {
            rgba[k] = Byte((rgba[k] * (256 - opacity) + channel * opacity) / 256);
            ++k;
        }
    });
}
} // namespace globe
