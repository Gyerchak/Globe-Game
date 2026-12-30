#include "world_map.hpp"
#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace globe {
namespace {
using Cell = Planet::Cell;
struct Tone {
    float r, g, b;
    constexpr Tone(float red, float green, float blue) : r(red), g(green), b(blue) {}
    constexpr Tone(std::uint32_t hex) : r(hex >> 16), g((hex >> 8) & 255), b(hex & 255) {}
    Tone operator*(float f) const { return {r * f, g * f, b * f}; }
};
float unit(float f) {
    return std::clamp(f, 0.f, 1.f);
}
Tone blend(Tone a, Tone b, float weight) {
    float t = unit(weight);
    return {a.r + t * (b.r - a.r), a.g + t * (b.g - a.g), a.b + t * (b.b - a.b)};
}
std::uint8_t channel(float v) {
    return static_cast<std::uint8_t>(std::clamp(v + .5f, 0.f, 255.f));
}

Tone ground(const Cell& c, int height) {
    using Biome = Planet::Biome;
    float trees = .01f * c.forest, soil = .01f * c.soil;
    Tone base = 0x99a757;
    switch (c.biome) {
    case Biome::Ice:
        return blend(0xb9d3dd, 0xf9f6e8, .38f + height / 120.f);
    case Biome::Tundra:
        base = blend(0xb9b599, 0x72886a, soil);
        break;
    case Biome::Desert:
        base = blend(0xe9c786, 0xbe8858, height / 70.f);
        break;
    case Biome::Grassland:
        base = blend(0xc0ad62, 0x638d4d, soil + .45f * trees);
        break;
    case Biome::Woodland:
        base = blend(0x728f4f, 0x225d48, trees);
        break;
    case Biome::Rainforest:
        base = blend(0x357649, 0x124b3f, trees);
        break;
    case Biome::Alpine:
        base = 0x988570;
        break;
    case Biome::Ocean:
        break;
    }
    base = blend(base, 0x95816a, (height - 29) / 58.f);
    return blend(base, 0xf6f3e5, (height - 82) / 33.f);
}

Tone water(int depth) {
    Tone base = blend(0x105279, 0x071e3c, depth / 70.f);
    return blend(base, 0x379796, 1.f - depth / 18.f);
}

Tone climate(const Cell& c) {
    using Weather = Planet::Weather;
    int t = c.temperature;
    Tone air = t < 0    ? blend(0x504486, 0x78bce2, (t + 35) / 35.f)
               : t < 20 ? blend(0x78bce2, 0xeac96b, t / 20.f)
                        : blend(0xeac96b, 0xdc5236, (t - 20) / 14.f);
    if (!c.land())
        air = blend(air, 0x082b44, .54f);
    float intensity = .23f + .006f * c.rain;
    switch (c.weather) {
    case Weather::Clear:
        return air;
    case Weather::Cloudy:
        return blend(air, 0xc8d7dc, .004f * c.cloud);
    case Weather::Rain:
        return blend(air, 0x24d4dd, intensity);
    case Weather::Snow:
        return blend(air, 0xf3faff, intensity);
    case Weather::Storm:
        return blend(air, 0x7544aa, intensity);
    }
    return air;
}

Tone goods(const Cell& c) {
    Tone earth = blend(0x786447, 0x83c35c, c.soil / 85.f);
    using Resource = Planet::Resource;
    switch (c.resource) {
    case Resource::Fish:
        return blend(earth, 0x52cbe9, .92f);
    case Resource::Grain:
        return blend(earth, 0xffca53, .69f);
    case Resource::Timber:
        return blend(earth, 0x087458, .84f);
    case Resource::Iron:
        return 0x8994ba;
    case Resource::Copper:
        return 0xf47843;
    case Resource::Salt:
        return 0xfff5df;
    case Resource::None:
        return earth;
    }
    return earth;
}

Tone society(const Cell& c) {
    // Compressed population scale keeps villages visible beside capital cities.
    float p = c.population / (c.population + 95.f);
    float k = unit(c.knowledge / 55.f);
    Tone base = blend(0x293d46, 0xffb03f, p);
    return blend(base, blend(0x46d5df, 0xfff4ce, p), k);
}
} // namespace

void paintWorld(const Planet& world, int layer, std::span<std::uint8_t> rgba, int selected) {
    paintRect(world, layer, rgba, selected, {0, 0, Planet::w, Planet::h});
}
std::uint64_t paintRect(const Planet& world, int layer, std::span<std::uint8_t> rgba, int selected,
                        MapRect rect, std::span<std::uint8_t> features, Strategy::SupplyProfile supply) {
    constexpr int w = Planet::w, h = Planet::h, count = w * h;
    if (world.cells.size() != count || rgba.size() < 4 * count ||
        (!features.empty() && features.size() != 4 * count))
        throw std::invalid_argument("World texture requires a complete 512 x 256 RGBA grid");
    if (rect.x < 0 || rect.y < 0 || rect.w < 1 || rect.h < 1 || rect.w > w - rect.x || rect.h > h - rect.y)
        throw std::invalid_argument("Invalid map bounds");
    std::uint64_t regions = 0;
    auto cells = world.cells.data();
    int focus = selected >= 0 && selected < count ? cells[selected].region : -1;
    for (int y = rect.y; y < rect.y + rect.h; ++y) {
        // Odd rows sit half a hex east. Use the same six neighbors as the simulation,
        // wrapping longitude only. Latitude edges reuse their own height.
        int row = y * w, up = std::max(0, y - 1) * w, down = std::min(h - 1, y + 1) * w;
        for (int x = rect.x; x < rect.x + rect.w; ++x) {
            int i = row + x;
            const auto& c = cells[i];
            regions |= 1ULL << (c.region & 63);
            int west = (x + w - 1) % w, east = (x + 1) % w;
            int a = (y & 1) ? x : west, b = (y & 1) ? east : x;
            int neighbors[]{row + west, row + east, up + a, up + b, down + a, down + b};
            int coast = 0;
            int borders = 0, coastMask = 0, frontierMask = 0, channels = 0;
            int flow = c.river;
            bool province = false;
            for (int edge = 0; edge < 6; ++edge) {
                // A clamped polar elevation sample is not a map neighbour.
                if ((y == 0 && (edge == 2 || edge == 3)) || (y == h - 1 && edge >= 4))
                    continue;
                const auto& n = cells[neighbors[edge]];
                if (n.region != c.region)
                    borders |= 1 << edge;
                if (n.land() != c.land()) {
                    ++coast;
                    coastMask |= 1 << edge;
                } else {
                    province |= n.region != c.region;
                    if (c.owner != n.owner)
                        frontierMask |= 1 << edge;
                }
                // Encode both ends of a river so adjacent cells meet at
                // the same edge midpoint. Never connect across a pole.
                if (!features.empty()) {
                    if ((c.river && c.downstream == neighbors[edge]) || (n.river && n.downstream == i)) {
                        channels |= 1 << edge;
                        flow = std::max<int>(flow, n.river);
                    }
                }
            }
            if (!features.empty()) {
                features[4 * i] = frontierMask | ((c.owner >= 0) << 6) | (int(c.farm) << 7);
                features[4 * i + 1] = coastMask | (int(c.road) << 6) | (int(c.settled) << 7);
                features[4 * i + 2] = channels | (std::min(3, flow / 25) << 6);
                features[4 * i + 3] = c.forest;
            }
            int z = c.elevation - world.seaLevel;
            float dx = cells[row + east].elevation - cells[row + west].elevation;
            float dy = .5f * (cells[down + a].elevation + cells[down + b].elevation -
                              cells[up + a].elevation - cells[up + b].elevation);
            // Northwest light on ridges, softened on steep coastlines and thematic layers.
            float slope = (dx + dy) * .32f / std::sqrt(200.f + dx * dx + dy * dy);
            Tone color = c.land() ? ground(c, z) : water(-z);
            float relief = c.land() ? 1.f : .43f;
            if (layer == 1 && c.land()) {
                // Use a restrained paper wash on unclaimed land. Borders
                // are drawn at print width by the shader, not whole hexes.
                color = blend(color, countryTint(world.emblem(c.owner)) >> 8, c.owner < 0 ? .69f : .86f);
                color = blend(color, c.owner < 0 ? 0xc6975b : 0xc48e45, c.owner < 0 ? .11f : .075f);
                relief = .39f;
            } else if (layer == 2) {
                color = climate(c);
                relief = .32f;
            } else if (layer == 3) {
                if (c.land())
                    color = goods(c);
                else if (c.resource == Planet::Resource::Fish)
                    color = blend(color, 0x329ed0, .66f);
                relief = .52f;
            } else if (layer == 5) {
                int percent = supply.at(c);
                color = percent < 25   ? blend(0x781c32, 0xc44834, percent / 25.f)
                        : percent < 60 ? blend(0xc44834, 0xe4ac4e, (percent - 25) / 35.f)
                        : percent < 82 ? blend(0xe4ac4e, 0x679f6c, (percent - 60) / 22.f)
                                       : blend(0x679f6c, 0x40b8a6, (percent - 82) / 18.f);
                if (!c.land())
                    color = blend(color, water(-z), .76f);
                relief = .38f;
            } else if (layer == 4) {
                color = c.land() ? society(c) : color * .67f;
                relief = .38f;
            }
            color = color * (1.f + slope * relief);
            if (coast && !c.land())
                color = blend(color, layer == 2 ? 0x11283f : 0x72d9c8, std::min(.51f, .16f + .07f * coast));
            if (c.river && layer > 2 && layer != 5)
                color =
                    blend(color, 0x48bfd6, layer == 0 ? .23f + .0055f * c.river : .08f + .0022f * c.river);
            if (c.road && layer != 2)
                color = blend(color, 0xffb856, layer == 4 ? .32f : .065f);
            if (layer == 1 && c.region == focus && focus >= 0)
                color = blend(color, 0xffe6a3, province || coast ? .22f : .12f);
            if (i == selected)
                color = blend(color, 0xfff7ce, layer == 1 ? .29f : .49f);
            rgba[4 * i] = channel(color.r);
            rgba[4 * i + 1] = channel(color.g);
            rgba[4 * i + 2] = channel(color.b);
            // Sovereignty layer packs six province edges, a selection bit and land into alpha.
            rgba[4 * i + 3] =
                layer == 1 ? borders | ((focus >= 0 && c.region == focus) ? 64 : 0) | (c.land() ? 128 : 0)
                           : (c.land() ? 255 : 0);
        }
    }
    return regions;
}
} // namespace globe
