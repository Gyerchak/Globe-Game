#pragma once
#include "ink.hpp"
#include "geography.hpp"
#include "../world_map.hpp"
#include "../detail.hpp"
#include <iosfwd>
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
    bool operator==(const Scene&) const = default;
};
class Gpu {
    SDL_Window* window{};
    SDL_GPUDevice* dev{};
    SDL_GPUTexture *earth{}, *provinces{}, *glyphs{}, *detail{}, *hexes{}, *simulation{}, *landscapes{},
        *overview{};
    SDL_GPUGraphicsPipeline *globe{}, *overlay{};
    SDL_GPUSampler *linear{}, *point{};
    // Cache only when consecutive frames have identical map inputs.
    Scene previous{};
    SDL_GPUTexture* background{};
    bool reusable = false;
    SDL_GPUBuffer* vbo{};
    SDL_GPUTransferBuffer* transfer{};
    SDL_GPUTextureFormat format{};
    Uint32 capacity = 0;
    SDL_GPUTransferBuffer *surveyTransfer{}, *mapTransfer{};
    Detail heights{"assets/earth/detail.pack", "assets/earth/detail.bin"};
    std::vector<MapRect> mapCopies;
    void uploadMap(SDL_GPUCopyPass*);
    std::future<bool> pending;
    vec2 patch{-1, -1}, requested{};
    SDL_GPUGraphicsPipeline* pipeline(bool ui);
    SDL_GPUTexture* texture(SDL_GPUTextureFormat f, Uint32 w, Uint32 h, bool mips = false,
                            bool target = false);
    void upload(SDL_GPUTexture* tex, void const* bytes, Uint32 w, Uint32 h, Uint32 bytesPerPixel);
    void uploadEarth(std::istream& input);
    bool updateDetail(Scene& scene, const Camera& cam);

  public:
    bool fullDetail = false, vsync = true;
    std::string name;
    Gpu(SDL_Window*, Ink&, Geography&, bool debug);
    Gpu(const Gpu&) = delete;
    ~Gpu();
    void sync(bool enable);
    void draw(Scene scene, const Camera& cam, const Ink& ui, const std::string& shot);
    void putOverview(const Planet& p);
    void putMap(const std::vector<uint8_t>& pixels);
    void putMap(const std::vector<uint8_t>& pixels, std::span<const MapRect> patches,
                std::span<const uint8_t> features = {});
    void wait();
    int submitted = 0;
    bool streaming() const { return pending.valid(); }
};
} // namespace globe
