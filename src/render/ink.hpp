#pragma once
#include "../map.hpp"
#include <vector>
#include <cstdint>

namespace globe {
using Color = uint32_t; // RRGGBBAA
constexpr Color rgb(unsigned v) {
    return (v << 8) | 255;
}
constexpr Color alpha(Color v, unsigned a) {
    return (v & 0xffffff00U) | a;
}
constexpr Color paper = rgb(0xfff2d5), gold = rgb(0xe5bc76), dim = rgb(0x9eb5be), sea = rgb(0x72dbcb),
                ink = rgb(0x07141e), lineColor = rgb(0x354854);
constexpr Color flags[] = {rgb(0x55dfc8), rgb(0xff8063), rgb(0xf5c15b),
                           rgb(0xc395fc), rgb(0xeb769c), rgb(0x76b7ff)};
constexpr Color flag(int i) {
    return i < 0 ? rgb(0xe0d5af) : flags[i];
}
struct Box {
    float x, y, w, h;
    bool has(vec2 p) const { return p.x >= x && p.x < x + w && p.y >= y && p.y < y + h; }
    vec2 center() const { return {x + w / 2, y + h / 2}; }
    bool hits(Box b) const { return x + w > b.x && b.x + b.w > x && y + h > b.y && b.y + b.h > y; }
};
enum Face { Small, Mono, Body, Bold, Label, Heading, Title, Display, Count };
struct Glyph {
    vec2 origin, size, uv, extent;
    float advance;
};
struct Font {
    Glyph g[128]{};
    float baseline;
    float width(string_view str, float spacing = 0) const;
};
struct Vertex {
    vec2 p, uv;
    Color color;
};
struct Ink {
    static constexpr int side = 2048;
    std::vector<uint8_t> atlas;
    std::vector<Vertex> vertices;
    Font fonts[Count]{};
    Ink();
    float width(Face f, string_view s, float space = 0) const { return fonts[f].width(s, space); }
    void text(Face f, vec2 p, string_view s, Color c = paper, float align = 0, float space = 0,
              float fit = 10000);
    void triangle(vec2 a, vec2 b, vec2 c, Color tint);
    void rect(Box b, Color c);
    void stroke(Box b, Color c, float weight = 1);
    void line(vec2 a, vec2 b, Color c, float weight = 1);
    void circle(vec2 center, float r, Color c, float weight = 0);
    void diamond(vec2 center, float r, Color c);
    void star(vec2 center, float r, Color c);
    void compass(vec2 center, float r, Color c, float turn = 0);
    void ship(vec2 center, float r, Color c);
};
} // namespace globe
