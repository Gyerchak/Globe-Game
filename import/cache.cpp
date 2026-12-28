// Build immutable spatial lookups and decode the source raster once per asset change.
#include "../src/render/geography.hpp"
#include <png.h>
#include <span>
#include <thread>
#include <fstream>
#include <iostream>
#include <future>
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
void bake() {
    auto atlas = std::async(std::launch::async, loadAtlas);
    Geography map;
    buildLookups(map, Game{});
    auto pixels = atlas.get();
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
