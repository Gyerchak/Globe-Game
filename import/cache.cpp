// Build immutable spatial lookups and decode the source raster once per asset change.
#include "../src/render/geography.hpp"
#include <png.h>
#include <span>
#include <thread>
#include <fstream>
#include <iostream>
#include <future>
#include <cmath>
#include <bit>
namespace globe {
namespace {
std::vector<uint8_t> loadAtlas() {
    png_image img{};
    img.version = PNG_IMAGE_VERSION;
    if (!png_image_begin_read_from_file(&img, "assets/earth/atlas.png"))
        throw std::runtime_error(std::string("Earth data: ") + img.message);
    img.format = PNG_FORMAT_RGBA;
    if (img.width != Geography::atlasW || img.height != Geography::atlasH) {
        png_image_free(&img);
        throw std::runtime_error("Expected 8192 x 4096 Earth atlas");
    }
    std::vector<uint8_t> pixels(PNG_IMAGE_SIZE(img));
    if (!png_image_finish_read(&img, nullptr, pixels.data(), 0, nullptr))
        throw std::runtime_error(img.message);
    return pixels;
}
uint8_t closest(std::span<const vec3> sites, vec3 p, uint8_t* runner = nullptr) {
    float best = -2, second = -2;
    uint8_t id = 0;
    for (size_t j = 0; j < sites.size(); j++) {
        auto v = glm::dot(p, sites[j]);
        if (v > best) {
            if (runner)
                *runner = id;
            second = best;
            best = v;
            id = j;
        } else if (runner && v > second) {
            second = v;
            *runner = j;
        }
    }
    return id;
}
} // namespace
void buildLookups(Geography& map, const Game& game) {
    auto& land = map.land;
    auto& ports = map.ports;
    auto& cells = map.cells;
    constexpr int w = Geography::w, h = Geography::h;
    std::ifstream runs("assets/earth/land.txt");
    int countLand = 0, previous = 0;
    for (int id, len; runs >> id >> len;) {
        if (id <= previous || len <= 0 || len > Hex::cols * Hex::rows || id > Hex::cols * Hex::rows - len + 1)
            throw std::runtime_error("Invalid range in land.txt");
        previous = id + len - 1;
        countLand += len;
        for (int i = id - 1; i < previous; i++) {
            Hex hex{i % Hex::cols, i / Hex::cols};
            land[hex.byte()] |= hex.bit();
        }
    }
    if (countLand != 8035692)
        throw std::runtime_error("Expected 8035692 land provinces in assets/earth/land.txt");
    if (game.ports.size() > 128 || game.ports.size() < 2)
        throw std::runtime_error("Unsupported port count");
    for (auto& port : game.ports)
        ports.push_back(normal(port.lon, port.lat));
    std::vector<vec3> water;
    for (auto s : seas)
        water.push_back(normal(s.lon, s.lat));
    // Voronoi partition on the unit sphere. Longitude wraps without a seam.

    int count = std::clamp(std::thread::hardware_concurrency(), 1u, 6u);
    std::vector<std::jthread> workers;
    for (int i = 0; i < count; i++)
        workers.emplace_back([&, i] {
            for (int y = i; y < h; y += count)
                for (int x = 0; x < w; x++) {
                    auto p = normal((x + .5f) * 360 / w - 180, 90 - (y + .5f) * 180 / h);
                    auto& cell = cells[y * w + x];
                    cell.port = closest(ports, p, &cell.second);
                    cell.sea = closest(water, p);
                }
        });
}
// GEBCO 2024, 20 x 20 source cells per five-arc-minute mean. The
// signed metres are biased by 32768 to preserve them in a gray16 PNG.
void ocean(Geography& map, std::vector<uint8_t>& pixels) {
    static_assert(std::endian::native == std::endian::little);
    png_image img{};
    img.version = PNG_IMAGE_VERSION;
    if (!png_image_begin_read_from_file(&img, "assets/earth/gebco.png"))
        throw std::runtime_error(img.message);
    img.format = PNG_FORMAT_LINEAR_Y;
    if (img.width != map.reliefW || img.height != map.reliefH) {
        png_image_free(&img);
        throw std::runtime_error("Expected a 4320 x 2160 GEBCO grid");
    }
    if (!png_image_finish_read(&img, nullptr, map.relief.data(), 0, nullptr))
        throw std::runtime_error(img.message);
    // Catch byte order, transfer curve and vertical orientation errors.
    if (map.elevation({-150, 0}) >= -2500 || map.elevation({86.9f, 28.f}) < 3800 ||
        map.elevation({21, 52}) <= 0)
        throw std::runtime_error("Relief sample check failed");
    for (int y = 0; y < map.atlasH; y++) {
        float sy = (y + .5f) * map.reliefH / map.atlasH - .5f;
        int iy = int(std::floor(sy)), top = std::max(0, iy), bottom = std::min(map.reliefH - 1, iy + 1);
        for (int x = 0; x < map.atlasW; x++) {
            auto offset = (y * map.atlasW + x) * 4;
            if (pixels[offset + 2] == 255) {
                pixels[offset + 1] = 0;
                continue;
            }
            float sx = (x + .5f) * map.reliefW / map.atlasW - .5f;
            int ix = int(std::floor(sx));
            int left = (ix + map.reliefW) % map.reliefW, right = (left + 1) % map.reliefW;
            auto sample = [&](int row) {
                return std::lerp(float(map.relief[row * map.reliefW + left]),
                                 float(map.relief[row * map.reliefW + right]), sx - ix);
            };
            float depth = 32768.f - std::lerp(sample(top), sample(bottom), sy - iy);
            pixels[offset + 1] = uint8_t(std::round(std::sqrt(std::clamp(depth / 11000.f, 0.f, 1.f)) * 255));
        }
    }
}
void bake() {
    auto atlas = std::async(std::launch::async, loadAtlas);
    Geography map;
    buildLookups(map, Game{});
    auto pixels = atlas.get();
    ocean(map, pixels);
    for (int y = 0; y < map.h; y++)
        for (int x = 0; x < map.w; x++) {
            auto p = &pixels[((y * 4 + 2) * map.atlasW + x * 4 + 2) * 4];
            auto& cell = map.cells[y * map.w + x];
            cell.land = p[2];
        }

    auto tmp = std::string(map.path) + ".tmp";
    std::ofstream file(tmp, std::ios::binary);
    file.exceptions(std::ios::failbit | std::ios::badbit);
    file.write(map.version, sizeof(map.version));
    auto write = [&](auto& data) {
        file.write(reinterpret_cast<const char*>(data.data()), data.size() * sizeof(data[0]));
    };
    write(map.cells);
    write(map.land);
    write(map.relief);
    write(pixels);
    file.close();
    std::filesystem::rename(tmp, map.path);
}
} // namespace globe
int main() {
    try {
        globe::bake();
    } catch (const std::exception& e) {
        std::cerr << "Map build failed: " << e.what() << '\n';
        return 1;
    }
}
