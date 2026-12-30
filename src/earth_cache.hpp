#pragma once
namespace globe {
// The last bytes of GlobeMap02 hold the packed, north-first RGBA atlas.
// This layout is also used by the headless simulation without a renderer.
struct EarthCache {
    static constexpr int atlasW = 8192, atlasH = 4096;
    static constexpr char path[] = ".data/earth.map";
};
} // namespace globe
