#include "ink.hpp"
#include <ft2build.h>
#include FT_FREETYPE_H
#include <stdexcept>
#include <cstring>

namespace globe {
Ink::Ink() : atlas(side * side) {
    vertices.reserve(64000);
    for (int i = 0; i < 4; i++)
        std::memset(atlas.data() + i * side, 255, 4);
    FT_Library lib;
    if (FT_Init_FreeType(&lib))
        throw std::runtime_error("FreeType initialization failed");
    constexpr const char* bundled[] = {"Regular", "Bold", "Mono", "Serif"};
    constexpr const char* paths[] = {"liberation/LiberationSans-Regular", "liberation/LiberationSans-Bold",
                                     "TTF/DejaVuSansMono", "TTF/Charis-Regular"};
    int x = 8, y = 4, row = 0;
    auto build = [&](Face id, int type, int px) {
        FT_Face face{};
        auto fontPath = std::string("assets/fonts/") + bundled[type] + ".ttf";
        if (FT_New_Face(lib, fontPath.c_str(), 0, &face))
            for (auto path : {paths[type], type == 1 ? "TTF/DejaVuSans-Bold" : "TTF/DejaVuSans"}) {
                auto full = std::string("/usr/share/fonts/") + path + ".ttf";
                if (!FT_New_Face(lib, full.c_str(), 0, &face))
                    break;
            }
        if (!face)
            throw std::runtime_error("Install ttf-dejavu or the preferred fonts listed in README");
        FT_Set_Pixel_Sizes(face, 0, px);
        auto& font = fonts[id];
        font.baseline = px * .36f;
        for (int ch = 32; ch < 127; ch++) {
            if (FT_Load_Char(face, ch, FT_LOAD_RENDER | FT_LOAD_TARGET_LIGHT))
                continue;
            auto gl = face->glyph;
            auto& b = gl->bitmap;
            int w = b.width, h = b.rows;
            if (x + w + 4 >= side) {
                x = 4;
                y += row + 4;
                row = 0;
            }
            if (y + h + 4 >= side)
                throw std::runtime_error("Glyph texture too small");
            for (int j = 0; j < h; j++)
                std::memcpy(&atlas[(j + y) * side + x], b.buffer + j * b.pitch, w);
            font.g[ch] = {{gl->bitmap_left, -gl->bitmap_top},
                          {w, h},
                          vec2(x, y) / float(side),
                          vec2(w, h) / float(side),
                          gl->advance.x / 64.f};
            x += w + 4;
            row = std::max(row, h);
        }
        FT_Done_Face(face);
    };
    build(Small, 1, 13);
    build(Mono, 2, 13);
    build(Body, 0, 16);
    build(Bold, 1, 16);
    build(Label, 1, 18);
    build(Heading, 3, 26);
    build(Title, 3, 39);
    build(Display, 3, 84);
    build(Inscription, 3, 17);
    build(Legend, 3, 21);
    FT_Done_FreeType(lib);
}
static unsigned ascii(unsigned char ch) {
    return ch >= 32 && ch < 127 ? ch : '?';
}
float Font::width(string_view str, float spacing) const {
    float w = 0;
    for (auto ch : str)
        w += g[ascii(ch)].advance + spacing;
    return std::max(0.f, w - spacing);
}
void Ink::text(Face f, vec2 p, string_view s, Color c, float align, float space, float fit) {
    auto& font = fonts[f];
    auto w = font.width(s, space);
    auto scale = std::min(1.f, fit / std::max(w, 1.f));
    p = glm::round(p + vec2(-w * align, font.baseline) * scale);
    // Allocate one quad per character up front, then trim unused space glyphs.
    auto next = vertices.size();
    vertices.resize(next + s.size() * 6);
    for (auto ch : s) {
        auto& g = font.g[ascii(ch)];
        if (ch != ' ') {
            auto a = p + g.origin * scale, b = a + g.size * scale, u = g.uv, v = u + g.extent;
            Vertex tl{a, u, c}, tr{{b.x, a.y}, {v.x, u.y}, c}, bl{{a.x, b.y}, {u.x, v.y}, c}, br{b, v, c};
            vertices[next++] = tl;
            vertices[next++] = bl;
            vertices[next++] = tr;
            vertices[next++] = tr;
            vertices[next++] = bl;
            vertices[next++] = br;
        }
        p.x += (g.advance + space) * scale;
    }
    vertices.resize(next);
}
void Ink::triangle(vec2 a, vec2 b, vec2 d, Color c) {
    constexpr vec2 white = vec2(2.f / side);
    auto start = vertices.size();
    vertices.resize(start + 3);
    vertices[start] = {a, white, c};
    vertices[start + 1] = {b, white, c};
    vertices[start + 2] = {d, white, c};
}
void Ink::rect(Box b, Color c) {
    vec2 p(b.x, b.y), q(b.x + b.w, b.y + b.h), r(q.x, p.y), s(p.x, q.y);
    triangle(p, r, s, c);
    triangle(q, s, r, c);
}
void Ink::stroke(Box b, Color c, float w) {
    rect({b.x, b.y, b.w, w}, c);
    rect({b.x, b.y + b.h - w, b.w, w}, c);
    rect({b.x, b.y, w, b.h}, c);
    rect({b.x + b.w - w, b.y, w, b.h}, c);
}
void Ink::line(vec2 a, vec2 b, Color c, float weight) {
    vec2 d = b - a;
    if (glm::dot(d, d) < .00001f)
        return;
    d = glm::normalize(vec2(-d.y, d.x)) * (weight * .5f);
    triangle(a - d, b - d, b + d, c);
    triangle(b + d, a + d, a - d, c);
}
void Ink::circle(vec2 p, float r, Color c, float w) {
    int n = std::clamp(int(7 * std::sqrt(r)), 10, 160);
    float t = 6.2831853f / n;
    vec2 d(1, 0), rot(std::cos(t), std::sin(t));
    for (int i = 0; i < n; i++) {
        vec2 e(d.x * rot.x - d.y * rot.y, d.y * rot.x + d.x * rot.y);
        if (w == 0)
            triangle(p, p + d * r, p + e * r, c);
        else {
            triangle(p + d * r, p + e * r, p + d * (r - w), c);
            triangle(p + d * (r - w), p + e * r, p + e * (r - w), c);
        }
        d = e;
    }
}
void Ink::diamond(vec2 p, float r, Color c) {
    vec2 a(r, 0), b(0, r);
    triangle(p - a, p - b, p + a, c);
    triangle(p - a, p + b, p + a, c);
}
void Ink::star(vec2 p, float r, Color c) {
    for (int i = 0; i < 5; i++) {
        float a = 1.256637f * i;
        vec2 d(std::sin(a), -std::cos(a)), e(-d.y, d.x);
        triangle(p + d * r, p - d * (r * .31f) + e * (r * .222f), p - d * (r * .31f) - e * (r * .222f), c);
    }
}
void Ink::compass(vec2 p, float r, Color c, float turn) {
    circle(p, r * .73f, c, 1);
    circle(p, r * .59f, alpha(c, 130), 1);
    for (int i = 0; i < 8; i++) {
        float a = i * .785398f + turn;
        vec2 d(std::sin(a), -std::cos(a)), e(-d.y, d.x);
        float s = i % 2 ? r * .54f : r;
        triangle(p, p + d * s, p + (d + e) * (.13f * s), c);
        triangle(p, p + d * s, p + (d - e) * (.13f * s), alpha(c, 110));
    }
    circle(p, r * .12f, ink);
    diamond(p, r * .077f, c);
}
void Ink::ship(vec2 p, float r, Color c) {
    auto at = [&](float x, float y) { return p + vec2(x, y) * r; };
    triangle(at(-1, .38), at(.98, .38), at(.6, .79), c);
    triangle(at(-1, .38), at(.6, .79), at(-.68, .79), c);
    triangle(at(-.1, -.98), at(-.1, .24), at(-.84, .24), c);
    triangle(at(.05, -.65), at(.05, .24), at(.79, .24), c);
}
} // namespace globe
