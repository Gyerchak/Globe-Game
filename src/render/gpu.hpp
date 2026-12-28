#pragma once
#include "ink.hpp"
#include "../game/game.hpp"
#include <SDL3/SDL.h>
#include <future>
#include <memory>

namespace globe {
struct Scene {
    vec4 east, north, outward, screen;
    vec4 lens;    // center xy, focal length, altitude
    vec4 display; // map mode, grid, terrain strength, time
    vec4 detail;  // patch center in texels, width, enabled
    vec4 region[128]{}, site[128]{};
};
struct Geography {
    static constexpr int w = 2048, h = 1024;
    struct Cell {
        uint8_t port, sea, land, second;
    };
    std::vector<Cell> cells;
    std::vector<uint8_t> land;
    bool isLand(Hex hex) const { return land[hex.byte()] & hex.bit(); }
    std::vector<vec3> ports;
    explicit Geography(const Game& game);
    Cell at(vec2 lonlat) const;
};
class Gpu {
    SDL_Window* window{};
    SDL_GPUDevice* dev{};
    SDL_GPUTexture *earth{}, *provinces{}, *glyphs{}, *detail{}, *hexes{};
    SDL_GPUGraphicsPipeline *globe{}, *overlay{};
    SDL_GPUSampler *linear{}, *point{};
    SDL_GPUBuffer* vbo{};
    SDL_GPUTransferBuffer* transfer{};
    SDL_GPUTextureFormat format{};
    Uint32 capacity = 0;
    struct Tile {
        int x, y;
        std::vector<uint8_t> bytes;
    };
    std::future<Tile> pending;
    vec2 patch{-1, -1};
    SDL_GPUGraphicsPipeline* pipeline(bool ui);
    SDL_GPUTexture* texture(SDL_GPUTextureFormat f, Uint32 w, Uint32 h, bool mips = false,
                            bool target = false);
    void upload(SDL_GPUTexture* tex, void const* bytes, Uint32 w, Uint32 h, Uint32 bytesPerPixel,
                bool mips = false);
    void updateDetail(Scene& scene, const Camera& cam);

  public:
    bool fullDetail = false, vsync = true;
    std::string name;
    Gpu(SDL_Window*, Ink&, Geography&, bool debug);
    Gpu(const Gpu&) = delete;
    ~Gpu();
    void sync(bool enable);
    void draw(Scene scene, const Camera& cam, const Ink& ui, const std::string& shot);
    void wait();
    int submitted = 0;
    bool streaming() const { return pending.valid(); }
};
} // namespace globe
