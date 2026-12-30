#include "ink.hpp"
#include <algorithm>
namespace globe {
namespace {
Box insetBox(Box b, float d) {
    return {b.x + d, b.y + d, b.w - 2 * d, b.h - 2 * d};
}
// The regular glyph atlas has positive coordinates. A negative u selects
// landscape art, while a negative v gives metal and cloth a fine grain.
void printQuad(Ink& ui, Box b, vec2 a, vec2 z, Color top, Color bottom) {
    if (b.w <= 0 || b.h <= 0)
        return;
    Vertex tl{{b.x, b.y}, a, top}, tr{{b.x + b.w, b.y}, {z.x, a.y}, top},
        bl{{b.x, b.y + b.h}, {a.x, z.y}, bottom}, br{{b.x + b.w, b.y + b.h}, z, bottom};
    auto n = ui.vertices.size();
    ui.vertices.resize(n + 6);
    auto v = ui.vertices.data() + n;
    v[0] = tl;
    v[1] = bl;
    v[2] = tr;
    v[3] = tr;
    v[4] = bl;
    v[5] = br;
}
} // namespace
void Ink::gradient(Box b, Color top, Color bottom, bool grain) {
    auto uv = grain ? vec2(0, -1) : vec2(2.f / side);
    printQuad(*this, b, uv, uv, top, bottom);
}
void Ink::overview(Box b) {
    printQuad(*this, b, {2, 0}, {3, 1}, rgb(0xffffff), rgb(0xffffff));
}
void Ink::picture(Box b, int tile, Color tint) {
    if (b.w <= 0 || b.h <= 0 || tile < 0 || tile >= 12)
        return;
    // Inset the atlas by more than the filter footprint on each edge.
    vec2 mid{.25f + (tile % 2) * .5f, (tile / 2 + .5f) / 6.f};
    float x = .246f, y = 1.f / 12 - .0035f;
    if (x / y > b.w / b.h)
        x = y * b.w / b.h;
    else
        y = x * b.h / b.w;
    printQuad(*this, b, {-mid.x + x, mid.y - y}, {-mid.x - x, mid.y + y}, tint, tint);
}
void Ink::ornament(vec2 c, float r, Color color) {
    for (float sign : {-1.f, 1.f}) {
        triangle(c + vec2(sign * r * .24f, 0), c + vec2(sign * r, -r * .45f), c + vec2(sign * r * .64f, 0),
                 color);
        triangle(c + vec2(sign * r * .24f, 0), c + vec2(sign * r, r * .45f), c + vec2(sign * r * .64f, 0),
                 mixInk(color, ink, 65));
        diamond(c + vec2(sign * r * 1.23f, 0), .14f * r, color);
    }
    diamond(c, r * .52f, color);
    diamond(c, r * .34f, ink);
    diamond(c, r * .19f, shell);
}
void Ink::medallion(vec2 c, float r, Color fill) {
    circle(c + vec2(0, 1.4f), r + 1, alpha(ink, 206));
    circle(c, r, gilt);
    circle(c, r - 1.25f, fill);
    circle(c, r - 2.6f, mixInk(gold, ink, 105), .85f);
}
void Ink::frame(Box b, bool elaborate) {
    rect({b.x + 4, b.y + 6, b.w, b.h}, 0x00081168);
    rect({b.x + 1, b.y + 2, b.w, b.h}, 0x050812a6);
    gradient(b, rgb(0x1d3039), rgb(0x0b161f), true);
    stroke(b, rgb(0x100e0b), 1.6f);
    stroke(insetBox(b, 1.5f), deepGold, 1.7f);
    rect({b.x + 2, b.y + 2, b.w - 4, 1.1f}, gold);
    rect({b.x + 2, b.y + 2, 1.1f, b.h - 4}, gilt);
    rect({b.x + 2, b.y + b.h - 3, b.w - 4, 1}, gilt);
    stroke(insetBox(b, 4), alpha(gold, 83));
    for (int x : {-1, 1})
        for (int y : {-1, 1}) {
            auto v = b.center() + vec2(x * (b.w * .5f - 3), y * (b.h * .5f - 3));
            if (elaborate) {
                vec2 a{-float(x), 0}, d{0, -float(y)};
                triangle(v, v + a * 20.f, v + d * 20.f, deepGold);
                triangle(v + vec2(-x, -y) * 2.f, v + a * 14.f + d, v + d * 14.f + a, ink);
                line(v + a * 19.f, v + d * 19.f, gilt, .9f);
                line(v + a * 25.f, v + a * 17.f + d * 4.f, gold, 1);
                line(v + d * 25.f, v + d * 17.f + a * 4.f, gold, 1);
                diamond(v + (a + d) * 5.f, 3.8f, gold);
                diamond(v + (a + d) * 5.f, 2.1f, deepGold);
            } else
                diamond(v, 2.6f, gold);
        }
}
void Ink::faceplate(Box b, bool primary, bool hover, bool enabled) {
    hover &= enabled;
    Color rim = primary ? rgb(0xbc9351) : rgb(0x776a4e);
    Color hi = primary ? rgb(0xffdf96) : rgb(0x364c58);
    Color low = primary ? rgb(0xb48543) : rgb(0x172b38);
    if (hover) {
        rim = shell;
        hi = mixInk(hi, shell, primary ? 80 : 37);
        low = mixInk(low, sea, primary ? 14 : 46);
    }
    if (!enabled) {
        hi = rgb(0x192a33);
        low = rgb(0x12212b);
        rim = rgb(0x38464b);
    }
    rect({b.x, b.y + 2, b.w, b.h}, alpha(ink, 150));
    gradient(b, hi, low, true);
    stroke(b, rim);
    rect({b.x + 1, b.y + 1, b.w - 2, 1}, alpha(paper, enabled ? primary ? 164 : 49 : 12));
    rect({b.x + 1, b.y + b.h - 2, b.w - 2, 1}, alpha(ink, 99));
    if (primary && enabled && b.w >= 80) {
        stroke(insetBox(b, 3), alpha(deepGold, 137));
        for (auto x : {b.x + 4, b.x + b.w - 4})
            diamond({x, b.y + .5f * b.h}, 2.4f, deepGold);
    }
}
} // namespace globe
