#include "miniatures.hpp"

namespace globe {
namespace {
constexpr auto outline = rgb(0x261e20), shadow = alpha(rgb(0x1d1521), 145), ivory = rgb(0xffedbf),
               stone = rgb(0xe4bf84), shade = rgb(0x936244), tile = rgb(0xb24b34), ridge = rgb(0xf78653),
               slate = rgb(0x47606b), brass = rgb(0xffc954);

// Draw in a 64-unit square. The horizontal origin runs through its centre.
struct Plate {
    Ink& draw;
    vec2 origin;
    float scale;
    Color faction;
    vec2 at(float x, float y) const { return origin + vec2{x, y} * scale; }
    void box(float x, float y, float w, float h, Color c) const {
        auto p = at(x, y);
        draw.rect({p.x, p.y, w * scale, h * scale}, c);
    }
    void tri(float x, float y, float a, float b, float u, float v, Color c) const {
        draw.triangle(at(x, y), at(a, b), at(u, v), c);
    }
    void bar(float x, float y, float a, float b, float width, Color c) const {
        draw.line(at(x, y), at(a, b), c, width * scale);
    }
    void pennant(float x, float y, bool royal) const {
        box(x - 1.5f, y, 3, 21, outline);
        tri(x, y, x + 24, y + 6, x, y + 14, outline);
        tri(x + 1, y + 2, x + 19, y + 6, x + 1, y + 11, faction);
        if (royal) {
            box(x - 3, y, 6, 5, brass);
            box(x - 0.7f, y + 4, 1.4f, 15, brass);
        }
    }
    // Sunlit front and a narrower return wall under a projecting cornice.
    void block(float x, float y, float w, float h, Color front, Color side) const {
        box(x, y, w, h, outline);
        box(x + 2, y + 2, w - 4, h - 4, front);
        box(x + w * .63f, y + 2, w * .37f - 2, h - 4, side);
        if (scale >= .625f)
            box(x + 1, y + 1.5f, w - 2, 2, ivory);
    }
    void gable(float x, float y, float r, float h, Color roof) const {
        tri(x - r, y, x, y - h, x + r, y, outline);
        tri(x - r + 4, y - 2, x, y - h + 4, x + r - 4, y - 2, roof);
        if (scale >= .625f)
            tri(x - r + 4, y - 2, x, y - h + 4, x - 2, y - 2, roof == tile ? ridge : ivory);
    }
    void keep(bool capital) const {
        block(-12, 21, 24, 29, stone, shade);
        if (capital) {
            gable(0, 24, 16, 13, tile);
        } else {
            box(-13, 19, 26, 6, outline);
            for (int x : {-12, -3, 6})
                box(x, 17, 6, 6, ivory);
        }
        box(-6, 27, 4, 8, outline);
        for (int x : {-19, 19}) {
            block(x - 8, 34, 16, 22, ivory, shade);
            gable(x, 37, 11, 15, tile);
            if (scale >= .5f)
                box(x - 4, 40, 3, 6, outline);
        }
        block(-14, 40, 28, 19, stone, shade);
        if (scale >= .5f)
            for (int x : {-13, -6, 1, 8})
                box(x, 37, 5, 6, ivory);
        box(-6, 48, 9, 10, outline);
        tri(-6, 48, -2, 44, 3, 48, outline);
    }
    void mill() const {
        for (int x : {-21, -9}) {
            block(x, x == -21 ? 23 : 15, 10, x == -21 ? 26 : 34, tile, shade);
            box(x - 1, x == -21 ? 21 : 13, 12, 5, outline);
            box(x + 1, x == -21 ? 27 : 19, 5, 4, ivory);
        }
        block(-27, 38, 53, 19, stone, shade);
        for (int x : {-26, -10, 6}) {
            tri(x - 2, 41, x + 15, 28, x + 15, 41, outline);
            tri(x + 3, 39, x + 13, 32, x + 13, 39, tile);
        }
        for (int x : {-22, -12, -2, 8})
            box(x, 44, 6, 9, outline);
        if (scale >= .625f)
            for (int x : {-21, -11, -1, 9})
                box(x, 45, 4, 4, brass);
    }
    void city() const {
        block(-26, 30, 17, 25, stone, shade);
        block(8, 24, 16, 31, ivory, slate);
        block(-10, 14, 17, 10, stone, slate);
        block(-14, 21, 25, 37, ivory, slate);
        for (int y = 27; y < 52; y += 7)
            box(-11, y, 10, 4, slate);
        if (scale >= .5f) {
            for (int y = 30; y <= 42; y += 6)
                box(14, y, 4, 3, shade);
            for (int y = 36; y <= 48; y += 6)
                box(-22, y, 5, 3, outline);
            box(-7, 25, 2, 29, stone);
            box(5, 25, 2, 29, brass);
        }
    }
    void district(const Planet::Cell& cell) const {
        if (cell.school) {
            block(13, 44, 17, 13, ivory, shade);
            gable(21, 46, 11, 10, slate);
            box(18, 49, 4, 7, outline);
        }
        if (cell.farm) {
            bar(-30, 56, -12, 60, 6, shade);
            for (int x : {-29, -24, -19, -14})
                bar(x, 59 + (x + 29) * .2f, x + 4, 53 + (x + 29) * .2f, 2, brass);
        }
        if (cell.market) {
            box(-17, 49, 18, 11, outline);
            box(-15, 56, 14, 3, stone);
            for (int x : {-17, -11, -5}) {
                bar(x, 53, x + 4, 48, 5, tile);
                bar(x + 3, 53, x + 7, 48, 4, ivory);
            }
        }
    }
};

void infantry(const Plate& p, int era) {
    // Split stance with the weapon carried over the right shoulder.
    p.bar(-6, 37, -12, 59, 11, outline);
    p.bar(-3, 37, 5, 59, 11, outline);
    p.bar(8, 46, 22, 6, 6, outline);
    p.bar(10, 44, 22, 8, 2, brass);
    if (!era)
        p.tri(15, 14, 25, 1, 25, 16, ivory);
    p.box(-17, 21, 24, 24, outline);
    p.box(-14, 24, 18, 16, p.faction);
    p.bar(-13, 24, 4, 38, 4, ivory);
    p.bar(-2, 33, 14, 29, 8, outline);
    p.box(10, 26, 6, 6, stone);
    p.box(-15, 8, 21, 16, outline);
    p.box(-9, 13, 12, 8, stone);
    if (era == 1) {
        p.box(-16, 2, 21, 12, outline);
        p.box(-14, 4, 17, 3, brass);
    } else {
        p.tri(-19, 13, -5, 0, 9, 13, outline);
        p.tri(-14, 11, -5, 4, 5, 11, era == 0 ? ivory : slate);
        p.box(-18, 11, 26, 4, outline);
    }
    if (!era) {
        p.tri(-23, 32, -4, 32, -15, 51, outline);
        p.box(-23, 25, 19, 10, outline);
        p.tri(-20, 33, -8, 33, -15, 45, p.faction);
        p.box(-20, 28, 12, 6, p.faction);
        p.box(-16, 28, 3, 11, brass);
    }
}

void fieldGun(const Plate& p) {
    p.bar(-26, 53, 6, 34, 10, outline);
    p.bar(-25, 52, 5, 34, 4, shade);
    p.bar(-15, 34, 27, 15, 14, outline);
    p.bar(-13, 32, 27, 14, 7, brass);
    p.bar(21, 8, 29, 22, 5, outline);
    p.box(-22, 12, 3, 33, outline);
    p.tri(-22, 7, 0, 13, -22, 22, outline);
    p.tri(-20, 10, -5, 13, -20, 18, p.faction);
    p.draw.circle(p.at(3, 43), 16 * p.scale, outline);
    p.draw.circle(p.at(3, 43), 12 * p.scale, stone);
    p.bar(-5, 35, 11, 51, 4, outline);
    p.bar(-5, 51, 11, 35, 4, outline);
    p.box(-1, 39, 8, 8, brass);
}

void armour(const Plate& p) {
    p.bar(1, 23, 31, 16, 8, outline);
    p.bar(2, 22, 30, 15, 3, stone);
    p.block(-15, 12, 26, 18, p.faction, slate);
    p.box(-11, 9, 12, 4, outline);
    p.box(-26, 27, 49, 16, outline);
    p.tri(22, 27, 31, 43, 22, 43, outline);
    p.box(-23, 30, 44, 9, p.faction);
    p.tri(18, 30, 25, 39, 18, 39, slate);
    p.bar(-23, 32, 20, 32, 2, ivory);
    p.box(-29, 41, 58, 8, outline);
    p.box(-23, 48, 46, 6, outline);
    for (int x : {-18, -6, 6, 18})
        p.box(x - 4, 44, 8, 7, slate);
}
} // namespace

void townMiniature(Ink& draw, vec2 ground, float size, int era, const Planet::Cell& cell, Color faction,
                   bool capital) {
    Plate p{draw, ground - vec2(0, size * (60.f / 64)), size / 64, faction};
    p.tri(-31, 54, 10, 45, 31, 55, shadow);
    p.tri(-31, 54, 31, 55, 1, 63, shadow);
    p.pennant(era == 1 ? -4 : 0, 1, capital);
    if (era == 0)
        p.keep(capital);
    else if (era == 1)
        p.mill();
    else
        p.city();
    if (size >= 40)
        p.district(cell);
}

void unitMiniature(Ink& draw, vec2 centre, float size, int era, int model, Color faction) {
    Plate p{draw, centre - vec2(0, size * .5f), size / 64, faction};
    p.bar(-24, 56, 25, 56, 9, shadow);
    if (model == 2)
        armour(p);
    else if (model == 1)
        fieldGun(p);
    else
        infantry(p, era);
}
} // namespace globe
