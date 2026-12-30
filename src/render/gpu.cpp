#include "gpu.hpp"
#include "../planet.hpp"
#include <png.h>
#include <iostream>
#include <fstream>
#include <cstring>
#include <bit>
#include <chrono>
namespace globe {
namespace {
template <typename T> T check(T value) {
    if (!value)
        throw std::runtime_error(std::string("SDL GPU: ") + SDL_GetError());
    return value;
}
constexpr int tileSide = 1536;
#ifdef __APPLE__
constexpr auto shaderFormat = SDL_GPU_SHADERFORMAT_MSL;
constexpr auto driver = "metal";
constexpr auto extension = ".msl";
constexpr auto entrypoint = "main0";
#else
constexpr auto shaderFormat = SDL_GPU_SHADERFORMAT_SPIRV;
constexpr auto driver = "vulkan";
constexpr auto extension = ".spv";
constexpr auto entrypoint = "main";
#endif
constexpr char cacheError[] = "Cannot read .data/earth.map. Rebuild with make -B.";
} // namespace
Geography::Geography(const Game& game) : Geography() {
    for (const auto& port : game.ports)
        ports.push_back(normal(port.lon, port.lat));
}
Geography::Cell Geography::at(vec2 ll) const {
    int x = int((ll.x / 360 + .5f) * w) % w, y = std::clamp(int((.5f - ll.y / 180) * h), 0, h - 1);
    Cell cell = cells[y * w + x];
    auto p = normal(ll.x, ll.y);
    if (glm::dot(ports[cell.port] - ports[cell.second], p) < 0)
        std::swap(cell.port, cell.second);
    return cell;
}
SDL_GPUTexture* Gpu::texture(SDL_GPUTextureFormat f, Uint32 w, Uint32 h, bool mips, bool target) {
    SDL_GPUTextureCreateInfo t{};
    t.type = SDL_GPU_TEXTURETYPE_2D;
    t.format = f;
    t.usage = SDL_GPU_TEXTUREUSAGE_SAMPLER;
    if (target || mips)
        t.usage |= SDL_GPU_TEXTUREUSAGE_COLOR_TARGET;
    t.width = w;
    t.height = h;
    t.layer_count_or_depth = 1;
    t.num_levels = mips ? std::bit_width(std::min(w, h)) : 1;
    return check(SDL_CreateGPUTexture(dev, &t));
}
void Gpu::upload(SDL_GPUTexture* tex, void const* bytes, Uint32 w, Uint32 h, Uint32 bpp) {
    SDL_GPUTransferBufferCreateInfo t{SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD, w * h * bpp, 0};
    auto buf = check(SDL_CreateGPUTransferBuffer(dev, &t));
    std::memcpy(check(SDL_MapGPUTransferBuffer(dev, buf, false)), bytes, t.size);
    SDL_UnmapGPUTransferBuffer(dev, buf);
    auto cmd = check(SDL_AcquireGPUCommandBuffer(dev));
    auto pass = SDL_BeginGPUCopyPass(cmd);
    SDL_GPUTextureTransferInfo source{buf, 0, 0, 0};
    SDL_GPUTextureRegion dest{tex, 0, 0, 0, 0, 0, w, h, 1};
    SDL_UploadToGPUTexture(pass, &source, &dest, true);
    SDL_EndGPUCopyPass(pass);

    check(SDL_SubmitGPUCommandBuffer(cmd));
    SDL_ReleaseGPUTransferBuffer(dev, buf);
}
SDL_GPUGraphicsPipeline* Gpu::pipeline(bool ui) {
    auto shader = [&](bool frag) {
        auto path =
            std::string(".shaders/") + (ui ? "ui" : "planet") + (frag ? ".frag" : ".vert") + extension;
        std::ifstream in(path, std::ios::binary | std::ios::ate);
        if (!in || in.tellg() <= 0)
            throw std::runtime_error("Missing or empty shader " + path);
        std::vector<Uint8> data(in.tellg());
        in.seekg(0);
        if (!in.read(reinterpret_cast<char*>(data.data()), data.size()))
            throw std::runtime_error("Could not read " + path);
        SDL_GPUShaderCreateInfo info{};
        info.code_size = data.size();
        if (shaderFormat == SDL_GPU_SHADERFORMAT_MSL)
            data.push_back(0); // Metal consumes UTF-8 source.
        info.code = data.data();
        info.entrypoint = entrypoint;
        info.format = shaderFormat;
        info.stage = frag ? SDL_GPU_SHADERSTAGE_FRAGMENT : SDL_GPU_SHADERSTAGE_VERTEX;
        info.num_samplers = frag ? (ui ? 3 : 4) : 0;
        info.num_uniform_buffers = frag != ui;
        return check(SDL_CreateGPUShader(dev, &info));
    };
    SDL_GPUGraphicsPipelineCreateInfo p{};
    p.rasterizer_state.enable_depth_clip = true;
    p.vertex_shader = shader(false);
    p.fragment_shader = shader(true);
    SDL_GPUColorTargetDescription color{};
    color.format = format;
    p.target_info.color_target_descriptions = &color;
    p.target_info.num_color_targets = 1;
    SDL_GPUVertexBufferDescription b{0, sizeof(Vertex), SDL_GPU_VERTEXINPUTRATE_VERTEX, 0};
    SDL_GPUVertexAttribute attrs[] = {
        {0, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2, offsetof(Vertex, p)},
        {1, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2, offsetof(Vertex, uv)},
        {2, 0, SDL_GPU_VERTEXELEMENTFORMAT_UBYTE4_NORM, offsetof(Vertex, color)}};
    if (ui) {
        p.vertex_input_state = {&b, 1, attrs, 3};
        auto& blend = color.blend_state;
        blend.enable_blend = true;
        blend.color_blend_op = blend.alpha_blend_op = SDL_GPU_BLENDOP_ADD;
        blend.src_color_blendfactor = SDL_GPU_BLENDFACTOR_SRC_ALPHA;
        blend.dst_color_blendfactor = SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA;
        blend.src_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
        blend.dst_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA;
    }
    auto result = SDL_CreateGPUGraphicsPipeline(dev, &p);
    SDL_ReleaseGPUShader(dev, p.vertex_shader);
    SDL_ReleaseGPUShader(dev, p.fragment_shader);
    return check(result);
}
Gpu::Gpu(SDL_Window* w, Ink& ui, Geography& map, bool debug) : window(w) {
#ifdef SDL_PLATFORM_ANDROID
    // No indirect draws, clip distances, anisotropic filtering or depth
    // clamping are used. Avoid making these optional phone features mandatory.
    auto props = SDL_CreateProperties();
    SDL_SetStringProperty(props, SDL_PROP_GPU_DEVICE_CREATE_NAME_STRING, driver);
    SDL_SetBooleanProperty(props, SDL_PROP_GPU_DEVICE_CREATE_DEBUGMODE_BOOLEAN, debug);
    SDL_SetBooleanProperty(props, SDL_PROP_GPU_DEVICE_CREATE_SHADERS_SPIRV_BOOLEAN, true);
    for (auto option : {SDL_PROP_GPU_DEVICE_CREATE_FEATURE_CLIP_DISTANCE_BOOLEAN,
                        SDL_PROP_GPU_DEVICE_CREATE_FEATURE_DEPTH_CLAMPING_BOOLEAN,
                        SDL_PROP_GPU_DEVICE_CREATE_FEATURE_INDIRECT_DRAW_FIRST_INSTANCE_BOOLEAN,
                        SDL_PROP_GPU_DEVICE_CREATE_FEATURE_ANISOTROPY_BOOLEAN})
        SDL_SetBooleanProperty(props, option, false);
    dev = SDL_CreateGPUDeviceWithProperties(props);
    SDL_DestroyProperties(props);
    check(dev);
#else
    dev = check(SDL_CreateGPUDevice(shaderFormat, debug, driver));
#endif
    check(SDL_ClaimWindowForGPUDevice(dev, w));
    format = SDL_GetGPUSwapchainTextureFormat(dev, w);
    name = SDL_GetStringProperty(SDL_GetGPUDeviceProperties(dev), SDL_PROP_GPU_DEVICE_NAME_STRING, "GPU");
    std::cout << SDL_GetGPUDeviceDriver(dev) << " / " << name << '\n';
    globe = pipeline(false);
    overlay = pipeline(true);
    SDL_GPUSamplerCreateInfo s{};
    s.address_mode_v = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE;
    s.address_mode_u = SDL_GPU_SAMPLERADDRESSMODE_REPEAT;
    s.max_lod = 16;
    point = check(SDL_CreateGPUSampler(dev, &s));
    s.min_filter = s.mag_filter = SDL_GPU_FILTER_LINEAR;
    s.mipmap_mode = SDL_GPU_SAMPLERMIPMAPMODE_LINEAR;
    linear = check(SDL_CreateGPUSampler(dev, &s));
    std::ifstream input(map.path, std::ios::binary | std::ios::ate);
    if (!input || input.tellg() != std::streampos(map.length))
        throw std::runtime_error(cacheError);
    input.seekg(0);
    char magic[sizeof(map.version)];
    if (!input.read(magic, sizeof(magic)) || std::memcmp(magic, map.version, sizeof(magic)))
        throw std::runtime_error(cacheError);
    input.read(reinterpret_cast<char*>(map.cells.data()), map.cells.size() * sizeof(Geography::Cell));
    input.read(reinterpret_cast<char*>(map.land.data()), map.land.size());
    input.read(reinterpret_cast<char*>(map.relief.data()), map.relief.size() * 2);
    if (!input || std::ranges::any_of(map.cells, [&](auto c) {
            return c.port >= map.ports.size() || c.second >= map.ports.size() || c.sea >= std::size(seas);
        }))
        throw std::runtime_error(cacheError);
    earth = texture(SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM, map.atlasW, map.atlasH, true);
    uploadEarth(input);
    provinces = texture(SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM, map.w, map.h);
    upload(provinces, map.cells.data(), map.w, map.h, 4);
    hexes = texture(SDL_GPU_TEXTUREFORMAT_R8_UNORM, Hex::stride, Hex::rows);
    upload(hexes, map.land.data(), Hex::stride, Hex::rows, 1);
    // Each panel samples one of twelve landscape paintings. Artwork is
    // presentation-only and never enters a save or a network message.
    {
        png_image image{};
        image.version = PNG_IMAGE_VERSION;
        if (!png_image_begin_read_from_file(&image, "assets/art/landscapes.png"))
            throw std::runtime_error("Missing or unreadable assets/art/landscapes.png");
        if (image.width != 1254 || image.height != 1254) {
            png_image_free(&image);
            throw std::runtime_error("Unexpected landscape sheet dimensions");
        }
        image.format = PNG_FORMAT_RGBA;
        std::vector<uint8_t> bytes(PNG_IMAGE_SIZE(image));
        if (!png_image_finish_read(&image, nullptr, bytes.data(), 0, nullptr))
            throw std::runtime_error("Cannot decode the landscape illustrations");
        landscapes = texture(SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM, image.width, image.height);
        upload(landscapes, bytes.data(), image.width, image.height, 4);
    }
    overview = texture(SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM, Planet::w / 2, Planet::h / 2);
    glyphs = texture(SDL_GPU_TEXTUREFORMAT_R8_UNORM, ui.side, ui.side);
    upload(glyphs, ui.atlas.data(), ui.side, ui.side, 1);
    ui.atlas.clear();
    ui.atlas.shrink_to_fit();
    fullDetail = heights.available();
    int extent = fullDetail ? tileSide : 1;
    detail = texture(SDL_GPU_TEXTUREFORMAT_R8_UNORM, extent, extent);
}
// Stream the atlas straight into two alternating staging buffers. Never
// cycle the destination image here: all stripes belong to one mip level.
void Gpu::uploadEarth(std::istream& input) {
    constexpr Uint32 rows = 256, w = Geography::atlasW, h = Geography::atlasH;
    static_assert(h % rows == 0);
    SDL_GPUTransferBufferCreateInfo t{SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD, w * rows * 4, 0};
    struct Slot {
        SDL_GPUTransferBuffer* buf;
        SDL_GPUFence* fence;
    };
    Slot slots[2]{};
    auto recycle = [&](Slot& slot) {
        if (!slot.fence)
            return;
        check(SDL_WaitForGPUFences(dev, true, &slot.fence, 1));
        SDL_ReleaseGPUFence(dev, slot.fence);
        slot.fence = nullptr;
    };
    for (Uint32 y = 0; y < h; y += rows) {
        auto& slot = slots[(y / rows) % 2];
        if (!slot.buf)
            slot.buf = check(SDL_CreateGPUTransferBuffer(dev, &t));
        recycle(slot);
        auto dst = check(SDL_MapGPUTransferBuffer(dev, slot.buf, false));
        input.read(static_cast<char*>(dst), t.size);
        SDL_UnmapGPUTransferBuffer(dev, slot.buf);
        if (!input)
            throw std::runtime_error(cacheError);
        auto cmd = check(SDL_AcquireGPUCommandBuffer(dev));
        auto pass = SDL_BeginGPUCopyPass(cmd);
        SDL_GPUTextureTransferInfo src{slot.buf, 0, 0, 0};
        SDL_GPUTextureRegion region{earth, 0, 0, 0, y, 0, w, rows, 1};
        SDL_UploadToGPUTexture(pass, &src, &region, false);
        SDL_EndGPUCopyPass(pass);
        if (y + rows == h)
            SDL_GenerateMipmapsForGPUTexture(cmd, earth);
        slot.fence = check(SDL_SubmitGPUCommandBufferAndAcquireFence(cmd));
    }
    for (auto& slot : slots) {
        recycle(slot);
        SDL_ReleaseGPUTransferBuffer(dev, slot.buf);
    }
}
// Decode the active high-resolution window off the render thread.
bool Gpu::updateDetail(Scene& scene, const Camera& cam) {
    using namespace std::chrono_literals;
    if (!fullDetail || (cam.altitude > .24f && !pending.valid()))
        return false;
    // Pan shifts the optical centre away from the screen centre. Stream the
    // terrain the player can see even when the camera axis is off screen.
    vec2 focus{cam.lon, cam.lat};
    if (cam.altitude <= .24f) {
        auto aim = cam.pick(vec2(scene.screen) * .5f - (vec2(scene.lens) - cam.center));
        if (aim)
            focus = coords(*aim);
    }
    auto uv = vec2(focus.x / 360 + .5f, .5f - focus.y / 180) * 32768.f;
    auto outside = [uv](vec2 center) {
        return center.x < 0 || std::abs(std::remainder(uv.x - center.x, 32768.f)) > 320 ||
               std::abs(uv.y - center.y) > 320;
    };
    bool uploadPatch = false;
    if (pending.valid() && pending.wait_for(0s) == std::future_status::ready) {
        bool ok = pending.get();
        SDL_UnmapGPUTransferBuffer(dev, surveyTransfer);
        if (!ok) {
            fullDetail = false;
            return false;
        }
        // A camera jump may have made this request obsolete. Launch the
        // replacement now, before the event loop can go to sleep.
        if (cam.altitude <= .24f && !outside(requested)) {
            patch = requested;
            uploadPatch = true;
        }
    }
    if (cam.altitude <= .24f) {
        if (!pending.valid() && outside(patch)) {
            if (!surveyTransfer) {
                SDL_GPUTransferBufferCreateInfo t{SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD, tileSide * tileSide, 0};
                surveyTransfer = check(SDL_CreateGPUTransferBuffer(dev, &t));
            }
            auto dst = static_cast<uint8_t*>(check(SDL_MapGPUTransferBuffer(dev, surveyTransfer, true)));
            requested = glm::floor(uv);
            pending = std::async(std::launch::async, &Detail::readPatch, &heights, int(requested.x),
                                 int(requested.y), tileSide, dst);
        }
        if (patch.x >= 0)
            scene.detail = {patch, tileSide, 1};
    }
    return uploadPatch;
}
void Gpu::putOverview(const Planet& p) {
    constexpr int w = Planet::w / 2, h = Planet::h / 2;
    std::array<uint8_t, w * h * 4> atlas;
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            const auto& c = p.cells[(y * 2 + 1) * Planet::w + x * 2];
            Color tint =
                c.land() ? c.owner < 0 ? rgb(0xb9a57a) : countryTint(p.emblem(c.owner)) : rgb(0x15344a);
            int delta = std::clamp((c.elevation - p.seaLevel) / 4, -15, 22);
            for (int channel = 0; channel < 3; channel++)
                atlas[4 * (y * w + x) + channel] =
                    std::clamp(int((tint >> (24 - 8 * channel)) & 255) + delta, 0, 255);
            atlas[4 * (y * w + x) + 3] = 255;
        }
    upload(overview, atlas.data(), w, h, 4);
}
void Gpu::putMap(const std::vector<uint8_t>& pixels) {
    constexpr MapRect all{0, 0, Planet::w, Planet::h};
    putMap(pixels, {&all, 1});
}
void Gpu::putMap(const std::vector<uint8_t>& pixels, std::span<const MapRect> patches,
                 std::span<const uint8_t> features) {
    if (patches.empty())
        return;
    if (pixels.size() != Planet::size * 4 || (!features.empty() && features.size() != pixels.size()))
        throw std::runtime_error("Invalid map size");
    Uint32 bytes = 0;
    for (auto r : patches) {
        if (r.x < 0 || r.y < 0 || r.w < 1 || r.h < 1 || r.w > Planet::w - r.x || r.h > Planet::h - r.y ||
            (bytes += Uint32(r.w * r.h * 4)) > pixels.size())
            throw std::runtime_error("Invalid upload rectangle");
    }
    if (!simulation)
        simulation = texture(SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM, Planet::w, Planet::h * 2);
    if (!mapTransfer) {
        SDL_GPUTransferBufferCreateInfo t{SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD, Planet::size * 8, 0};
        mapTransfer = check(SDL_CreateGPUTransferBuffer(dev, &t));
    }
    auto dst = static_cast<uint8_t*>(check(SDL_MapGPUTransferBuffer(dev, mapTransfer, true)));
    mapCopies.clear();
    auto stage = [&](std::span<const uint8_t> plane, int yOffset) {
        for (auto r : patches) {
            for (int y = 0; y < r.h; ++y) {
                std::memcpy(dst, plane.data() + 4 * ((r.y + y) * Planet::w + r.x), r.w * 4);
                dst += r.w * 4;
            }
            r.y += yOffset;
            mapCopies.push_back(r);
        }
    };
    stage(pixels, 0);
    if (!features.empty())
        stage(features, Planet::h);
    SDL_UnmapGPUTransferBuffer(dev, mapTransfer);
    previous.screen.x = -1;
    reusable = false;
}
void Gpu::uploadMap(SDL_GPUCopyPass* pass) {
    Uint32 offset = 0;
    for (auto r : mapCopies) {
        SDL_GPUTextureTransferInfo source{mapTransfer, offset, Uint32(r.w), Uint32(r.h)};
        SDL_GPUTextureRegion dest{simulation, 0, 0, Uint32(r.x), Uint32(r.y), 0, Uint32(r.w), Uint32(r.h), 1};
        // Cycle the transfer buffer only. Other regions of the texture are still valid.
        SDL_UploadToGPUTexture(pass, &source, &dest, false);
        offset += r.w * r.h * 4;
    }
    mapCopies.clear();
}
void Gpu::sync(bool enable) {
    auto mode = SDL_GPU_PRESENTMODE_VSYNC;
    if (!enable)
        for (auto m : {SDL_GPU_PRESENTMODE_IMMEDIATE, SDL_GPU_PRESENTMODE_MAILBOX})
            if (SDL_WindowSupportsGPUPresentMode(dev, window, m)) {
                mode = m;
                break;
            }
    check(SDL_SetGPUSwapchainParameters(dev, window, SDL_GPU_SWAPCHAINCOMPOSITION_SDR, mode));
    vsync = mode == SDL_GPU_PRESENTMODE_VSYNC;
}
void Gpu::draw(Scene scene, const Camera& cam, const Ink& ui, const std::string& shot) {
    auto cmd = check(SDL_AcquireGPUCommandBuffer(dev));
    SDL_GPUTexture* swap{};
    Uint32 w, h;
    check(SDL_WaitAndAcquireGPUSwapchainTexture(cmd, window, &swap, &w, &h));
    if (!swap) {
        // Keep the CPU residency mask and texture in sync across minimization.
        if (!mapCopies.empty()) {
            auto copy = check(SDL_BeginGPUCopyPass(cmd));
            uploadMap(copy);
            SDL_EndGPUCopyPass(copy);
        }
        check(SDL_SubmitGPUCommandBuffer(cmd));
        return;
    }
    ++submitted;
    bool uploadPatch = (scene.display.x != 3 || scene.display.w >= 8) && updateDetail(scene, cam);
    scene.screen.z = w;
    scene.screen.w = h;
    auto size = Uint32(ui.vertices.size() * sizeof(Vertex));
    if (size > capacity) {
        if (capacity) {
            SDL_ReleaseGPUBuffer(dev, vbo);
            SDL_ReleaseGPUTransferBuffer(dev, transfer);
        }
        capacity = std::bit_ceil(std::max(65536u, size));
        SDL_GPUBufferCreateInfo info{SDL_GPU_BUFFERUSAGE_VERTEX, capacity, 0};
        vbo = check(SDL_CreateGPUBuffer(dev, &info));
        SDL_GPUTransferBufferCreateInfo tx{SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD, capacity, 0};
        transfer = check(SDL_CreateGPUTransferBuffer(dev, &tx));
    }
    if (size) {
        std::memcpy(check(SDL_MapGPUTransferBuffer(dev, transfer, true)), ui.vertices.data(), size);
        SDL_UnmapGPUTransferBuffer(dev, transfer);
    }
    if (size || uploadPatch || !mapCopies.empty()) {
        auto copy = check(SDL_BeginGPUCopyPass(cmd));
        if (!mapCopies.empty())
            uploadMap(copy);
        if (size) {
            SDL_GPUTransferBufferLocation src{transfer, 0};
            SDL_GPUBufferRegion region{vbo, 0, size};
            SDL_UploadToGPUBuffer(copy, &src, &region, true);
        }
        if (uploadPatch) {
            SDL_GPUTextureTransferInfo src{surveyTransfer, 0, 0, 0};
            SDL_GPUTextureRegion region{detail, 0, 0, 0, 0, 0, tileSide, tileSide, 1};
            SDL_UploadToGPUTexture(copy, &src, &region, true);
        }
        SDL_EndGPUCopyPass(copy);
    }
    SDL_GPUColorTargetInfo target{};
    target.texture = shot.empty() ? swap : texture(format, w, h, false, true);
    target.load_op = SDL_GPU_LOADOP_DONT_CARE;
    target.store_op = SDL_GPU_STOREOP_STORE;
    auto planet = [&](SDL_GPURenderPass* pass) {
        SDL_BindGPUGraphicsPipeline(pass, globe);
        SDL_GPUTextureSamplerBinding maps[] = {
            {earth, linear},
            {scene.display.x == 3 ? simulation : provinces, scene.display.x == 3 ? linear : point},
            {detail, linear},
            {hexes, point}};
        SDL_BindGPUFragmentSamplers(pass, 0, maps, 4);
        SDL_PushGPUFragmentUniformData(cmd, 0, &scene, sizeof(scene));
        SDL_DrawGPUPrimitives(pass, 3, 1, 0, 0);
    };
    // Moving views draw directly to the swapchain. Only pay for a cache
    // image when the same planet is needed for a second UI frame.
    bool still = scene == previous;
    if (!still) {
        if (background && (scene.screen.z != previous.screen.z || scene.screen.w != previous.screen.w)) {
            SDL_ReleaseGPUTexture(dev, background);
            background = nullptr;
        }
        previous = scene;
        reusable = false;
    } else {
        if (!reusable) {
            if (!background)
                background = texture(format, w, h, false, true);
            auto cache = target;
            cache.texture = background;
            auto bake = check(SDL_BeginGPURenderPass(cmd, &cache, 1, nullptr));
            planet(bake);
            SDL_EndGPURenderPass(bake);
            reusable = true;
        }
        SDL_GPUBlitInfo copy{};
        copy.source = {background, 0, 0, 0, 0, w, h};
        copy.destination = {target.texture, 0, 0, 0, 0, w, h};
        copy.load_op = SDL_GPU_LOADOP_DONT_CARE;
        SDL_BlitGPUTexture(cmd, &copy);
        target.load_op = SDL_GPU_LOADOP_LOAD;
    }
    auto pass = check(SDL_BeginGPURenderPass(cmd, &target, 1, nullptr));
    if (!still)
        planet(pass);
    if (size) {
        SDL_BindGPUGraphicsPipeline(pass, overlay);
        SDL_GPUBufferBinding vb{vbo, 0};
        SDL_BindGPUVertexBuffers(pass, 0, &vb, 1);
        SDL_GPUTextureSamplerBinding inks[] = {{glyphs, linear}, {landscapes, linear}, {overview, linear}};
        SDL_BindGPUFragmentSamplers(pass, 0, inks, 3);
        SDL_PushGPUVertexUniformData(cmd, 0, &scene.screen, sizeof(vec4));
        SDL_DrawGPUPrimitives(pass, ui.vertices.size(), 1, 0, 0);
    }
    SDL_EndGPURenderPass(pass);
    if (shot.empty()) {
        check(SDL_SubmitGPUCommandBuffer(cmd));
        return;
    }
    SDL_GPUBlitInfo blit{};
    blit.source = {target.texture, 0, 0, 0, 0, w, h};
    blit.destination = {swap, 0, 0, 0, 0, w, h};
    blit.load_op = SDL_GPU_LOADOP_DONT_CARE;
    SDL_BlitGPUTexture(cmd, &blit);
    SDL_GPUTransferBufferCreateInfo tx{SDL_GPU_TRANSFERBUFFERUSAGE_DOWNLOAD, w * h * 4, 0};
    auto read = check(SDL_CreateGPUTransferBuffer(dev, &tx));
    auto copy = SDL_BeginGPUCopyPass(cmd);
    SDL_GPUTextureRegion src{target.texture, 0, 0, 0, 0, 0, w, h, 1};
    SDL_GPUTextureTransferInfo dst{read, 0, 0, 0};
    SDL_DownloadFromGPUTexture(copy, &src, &dst);
    SDL_EndGPUCopyPass(copy);
    auto fence = check(SDL_SubmitGPUCommandBufferAndAcquireFence(cmd));
    check(SDL_WaitForGPUFences(dev, true, &fence, 1));
    SDL_ReleaseGPUFence(dev, fence);
    auto pixels = check(SDL_MapGPUTransferBuffer(dev, read, false));
    png_image pic{};
    pic.version = PNG_IMAGE_VERSION;
    pic.width = w;
    pic.height = h;
    pic.format = format == SDL_GPU_TEXTUREFORMAT_B8G8R8A8_UNORM ? PNG_FORMAT_BGRA : PNG_FORMAT_RGBA;
    bool ok = png_image_write_to_file(&pic, shot.c_str(), false, pixels, 0, nullptr);
    SDL_UnmapGPUTransferBuffer(dev, read);
    SDL_ReleaseGPUTransferBuffer(dev, read);
    SDL_ReleaseGPUTexture(dev, target.texture);
    if (!ok)
        throw std::runtime_error(pic.message);
}
void Gpu::wait() {
    check(SDL_WaitForGPUIdle(dev));
}
Gpu::~Gpu() {
    SDL_WaitForGPUIdle(dev);
    if (pending.valid()) {
        pending.wait();
        SDL_UnmapGPUTransferBuffer(dev, surveyTransfer);
    }
    if (mapTransfer)
        SDL_ReleaseGPUTransferBuffer(dev, mapTransfer);
    if (surveyTransfer)
        SDL_ReleaseGPUTransferBuffer(dev, surveyTransfer);
    if (capacity) {
        SDL_ReleaseGPUBuffer(dev, vbo);
        SDL_ReleaseGPUTransferBuffer(dev, transfer);
    }
    if (background)
        SDL_ReleaseGPUTexture(dev, background);
    if (simulation)
        SDL_ReleaseGPUTexture(dev, simulation);
    for (auto tex : {earth, provinces, glyphs, detail, hexes, landscapes, overview})
        SDL_ReleaseGPUTexture(dev, tex);
    for (auto pipe : {globe, overlay})
        SDL_ReleaseGPUGraphicsPipeline(dev, pipe);
    for (auto s : {point, linear})
        SDL_ReleaseGPUSampler(dev, s);
    SDL_ReleaseWindowFromGPUDevice(dev, window);
    SDL_DestroyGPUDevice(dev);
}
} // namespace globe
