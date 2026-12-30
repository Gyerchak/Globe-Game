#pragma once
#include <glm/glm.hpp>
#include <algorithm>
#include <array>
#include <cmath>
#include <optional>
#include <string_view>

namespace globe {
using glm::vec2;
using glm::vec3;
using glm::vec4;
using std::string_view;

inline vec3 normal(float lon, float lat) {
    auto x = glm::radians(lon), y = glm::radians(lat);
    return {std::sin(x) * std::cos(y), std::sin(y), std::cos(x) * std::cos(y)};
}
inline vec2 coords(vec3 n) {
    return {glm::degrees(std::atan2(n.x, n.z)), glm::degrees(std::asin(std::clamp(n.y, -1.f, 1.f)))};
}
struct Sea {
    string_view name;
    float lon, lat;
};
inline constexpr Sea seas[] = {
    {"Baltic Sea", 19, 57},       {"North Sea", 3, 56},         {"Norwegian Sea", 3, 69},
    {"Black Sea", 34, 43},        {"Mediterranean", 16, 36},    {"Bay of Biscay", -7, 45},
    {"North Atlantic", -37, 37},  {"Caribbean", -72, 15},       {"Gulf of Mexico", -92, 24},
    {"South Atlantic", -16, -26}, {"Gulf of Guinea", 1, 2},     {"Labrador Sea", -54, 57},
    {"Hudson Bay", -85, 59},      {"Arabian Sea", 63, 14},      {"Red Sea", 38, 20},
    {"Bay of Bengal", 89, 12},    {"Indian Ocean", 74, -24},    {"Mozambique Channel", 42, -19},
    {"South China Sea", 113, 15}, {"Sea of Japan", 135, 40},    {"Philippine Sea", 140, 16},
    {"Bering Sea", -177, 57},     {"Coral Sea", 153, -18},      {"Tasman Sea", 160, -41},
    {"Java Sea", 114, -6},        {"North Pacific", -160, 29},  {"South Pacific", -128, -31},
    {"Gulf of Alaska", -143, 54}, {"Eastern Pacific", -108, 1}, {"Arctic Ocean", 90, 88},
    {"Southern Ocean", 17, -62},  {"Drake Passage", -62, -59},  {"Ross Sea", 174, -71},
    {"Caspian Sea", 51, 42},      {"Barents Sea", 43, 72},      {"Pacific Ocean", 179, -8}};
// Same axial rounding and one-based row order as the July 2026 export.
struct Hex {
    static constexpr int cols = 6309, rows = 3643, stride = (cols + 7) / 8;
    int x, y;
    int id() const { return 1 + x + y * cols; }
    int byte() const { return y * stride + x / 8; }
    int bit() const { return 1 << (x % 8); }
    static Hex at(vec2 lonlat) {
        // +180 and -180 are one meridian. The last *pixel* before +180
        // still belongs to the historical eastern column.
        double u = lonlat.x / 360. + .5;
        double x = (u - std::floor(u)) * 65536., y = std::clamp((.5 - lonlat.y / 180.) * 32768., 0., 32767.);
        double r = y / 9., q = x / (6. * std::sqrt(3.)) - r * .5, s = -q - r;
        int i = std::round(q), j = std::round(r), k = std::round(s);
        auto di = std::abs(i - q), dj = std::abs(j - r), dk = std::abs(k - s);
        if (di > dj && di > dk)
            i = -j - k;
        else if (dj > dk)
            j = -i - k;
        return {std::clamp(i + (j - (j & 1)) / 2, 0, cols - 1), std::clamp(j, 0, rows - 1)};
    }
};
// Constant lens. Altitude is changed logarithmically so the same wheel motion
// works from orbital views down to the original 32K survey cells.
struct Camera {
    float lon = 17, lat = 15, roll = 0;
    float altitude = 2.3f, target = 2.3f;
    vec2 pan{};
    vec2 center{};
    float focal = 1;
    vec3 out{}, east{}, north{};
    void frame(vec2 middle, float height) {
        center = middle + pan * height;
        focal = height * 1.32f;
        out = normal(lon, lat);
        auto e = normal(lon + 90, 0);
        auto n = glm::cross(out, e);
        east = e * std::cos(roll) + n * std::sin(roll);
        north = n * std::cos(roll) - e * std::sin(roll);
    }
    void zoom(float d) { target = std::clamp(target * std::exp(d), .0014f, 28.f); }
    void update(float dt) {
        altitude *= std::exp(std::log(target / altitude) * (1 - std::exp(-11.f * dt)));
        if (std::abs(target / altitude - 1.f) < .0001f)
            altitude = target;
    }
    void rotate(vec2 d) {
        float c = std::cos(roll), s = std::sin(roll);
        float speed = glm::degrees(altitude / focal);
        lon = std::remainder(lon + speed * (d.x * c - d.y * s) / std::max(.03f, std::cos(glm::radians(lat))),
                             360.f);
        lat = std::clamp(lat + speed * (d.y * c + d.x * s), -89.99f, 89.99f);
    }
    float radius() const { return focal / std::sqrt(altitude * (altitude + 2)); }
    std::optional<vec2> project(vec3 n) const {
        float z = glm::dot(n, out);
        if (z * (1 + altitude) <= 1)
            return {};
        return center + vec2(glm::dot(n, east), -glm::dot(n, north)) * (focal / (1 + altitude - z));
    }
    std::optional<vec3> pick(vec2 pos) const {
        auto q = (pos - center) / focal;
        float dot = glm::dot(q, q);
        float det = 1 - altitude * (2 + altitude) * dot;
        if (det < 0)
            return {};
        float t = altitude * (2 + altitude) / (1 + altitude + std::sqrt(det));
        return glm::normalize(out * (1 + altitude - t) + (east * q.x - north * q.y) * t);
    }
};
} // namespace globe
