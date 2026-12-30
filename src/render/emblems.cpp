#include "emblems.hpp"
#include <initializer_list>

namespace globe {
namespace {
constexpr Color edge = rgb(0x171922), light = rgb(0xffedc4), bronze = rgb(0xa06236), jade = rgb(0x5cae9e),
                teal = rgb(0x236566), steel = rgb(0x9ebcc1), rust = rgb(0xcb6244);

// Engraved on a 32-unit square. Use convex facets for bevels and gems.
struct Die {
    Ink& draw;
    vec2 centre;
    float scale;
    void facet(Color color, std::initializer_list<vec2> points) const {
        auto a = points.begin();
        for (auto b = a + 1; b + 1 != points.end(); ++b)
            draw.triangle(centre + *a * scale, centre + *b * scale, centre + *(b + 1) * scale, color);
    }
    void bar(Color c, float w, vec2 a, vec2 b) const {
        draw.line(centre + a * scale, centre + b * scale, c, w * scale);
    }
    void inlay(Color c, float w, vec2 a, vec2 b) const {
        bar(edge, w + 3, a, b);
        bar(c, w, a, b);
    }
    void disc(Color c, float x, float y, float r) const {
        float s = .42f * r;
        facet(c, {{x - s, y - r},
                  {x + s, y - r},
                  {x + r, y - s},
                  {x + r, y + s},
                  {x + s, y + r},
                  {x - s, y + r},
                  {x - r, y + s},
                  {x - r, y - s}});
    }
    void gem(Color c, float x, float y, float w, float h) const {
        facet(c, {{x, y - h}, {x + w, y}, {x, y + h}, {x - w, y}});
    }
};
} // namespace

void emblem(Ink& draw, vec2 centre, float diameter, Emblem kind, Color accent) {
    const Die d{draw, centre, diameter / 32};
    using enum Emblem;
    switch (kind) {
    case Coin:
        d.disc(edge, 0, 0, 15);
        d.disc(bronze, 0, 0, 13);
        d.disc(accent, 0, -1, 11);
        d.gem(bronze, 0, 0, 6, 9);
        d.gem(light, 0, -2, 4, 6);
        d.bar(light, 2, {-10, -6}, {-5, -11});
        break;
    case People:
        for (float x : {-9.f, 9.f}) {
            d.facet(edge, {{x - 6, 9}, {x - 5, -1}, {x + 5, -1}, {x + 6, 9}});
            d.facet(jade, {{x - 4, 7}, {x - 3, 0}, {x + 3, 0}, {x + 4, 7}});
            d.disc(light, x, -5, 4);
        }
        d.facet(edge, {{-10, 14}, {-7, 1}, {7, 1}, {10, 14}});
        d.facet(accent, {{-7, 12}, {-5, 3}, {5, 3}, {7, 12}});
        d.disc(edge, 0, -6, 7);
        d.disc(light, 0, -6, 5);
        break;
    case Scales:
        d.inlay(accent, 3, {0, -11}, {0, 13});
        d.inlay(accent, 3, {-7, 13}, {7, 13});
        d.inlay(accent, 3, {-12, -7}, {12, -7});
        d.gem(light, 0, -9, 4, 6);
        for (float x : {-9.f, 9.f}) {
            for (float s : {-5.f, 5.f})
                d.bar(light, 1.8f, {x, -7}, {x + s, 4});
            d.facet(edge, {{x - 7, 2}, {x + 7, 2}, {x + 4, 9}, {x - 4, 9}});
            d.facet(accent, {{x - 6, 3}, {x + 6, 3}, {x + 3, 7}, {x - 3, 7}});
        }
        break;
    case Swords:
        for (float s : {-1.f, 1.f}) {
            d.inlay(bronze, 4, {-12 * s, 13}, {-5 * s, 6});
            d.facet(edge, {{-11 * s, 5}, {8 * s, -14}, {15 * s, -15}, {14 * s, -8}, {-5 * s, 11}});
            d.facet(light, {{-9 * s, 5}, {10 * s, -13}, {13 * s, -13}, {13 * s, -10}, {-5 * s, 9}});
            d.facet(steel, {{-7 * s, 7}, {13 * s, -13}, {13 * s, -10}, {-5 * s, 9}});
            d.inlay(accent, 3, {-12 * s, 1}, {-1 * s, 12});
        }
        break;
    case Scroll:
        d.facet(edge, {{-12, -14}, {13, -14}, {10, 14}, {-15, 14}});
        d.facet(light, {{-9, -12}, {11, -12}, {8, 12}, {-12, 12}});
        d.inlay(accent, 4, {-12, -11}, {15, -11});
        d.inlay(accent, 4, {-15, 11}, {10, 11});
        d.bar(bronze, 2, {-6, -4}, {7, -4});
        d.bar(bronze, 2, {-7, 1}, {1, 1});
        d.gem(rust, 5, 5, 5, 7);
        d.gem(light, 5, 4, 2, 3);
        break;
    case Crown:
        d.facet(edge, {{-16, -11}, {0, 1}, {-11, 12}});
        d.facet(edge, {{16, -11}, {0, 1}, {11, 12}});
        d.facet(edge, {{-11, 0}, {11, 0}, {11, 12}, {-11, 12}});
        d.facet(edge, {{-10, 4}, {0, -16}, {10, 4}});
        d.facet(accent, {{-14, -7}, {0, 4}, {-10, 8}});
        d.facet(accent, {{14, -7}, {0, 4}, {10, 8}});
        d.bar(accent, 4, {-10, 6}, {10, 6});
        d.facet(accent, {{-9, 6}, {0, -13}, {9, 6}});
        d.facet(light, {{-8, 5}, {0, -13}, {-3, 4}});
        d.gem(teal, 0, 0, 3, 5);
        d.bar(accent, 3, {-10, 10}, {10, 10});
        break;
    case Fort:
        d.bar(edge, 14, {-14, 5}, {14, 5});
        d.bar(accent, 10, {-12, 5}, {12, 5});
        for (float x : {-9.f, 9.f}) {
            d.inlay(light, 8, {x, -10}, {x, 13});
            d.bar(edge, 3, {x, -5}, {x, 2});
            for (float s : {-3.f, 3.f})
                d.bar(accent, 3, {x + s, -13}, {x + s, -8});
        }
        d.bar(edge, 6, {0, 4}, {0, 12});
        break;
    case Leaf:
        d.facet(edge, {{-12, 9}, {-12, -3}, {-4, -11}, {15, -15}, {11, 4}, {3, 11}});
        d.facet(jade, {{-10, 8}, {-10, -2}, {-3, -9}, {13, -13}, {9, 3}, {2, 9}});
        d.facet(teal, {{-9, 8}, {13, -13}, {9, 3}, {2, 9}});
        d.bar(light, 2.4f, {-14, 14}, {9, -9});
        d.bar(light, 2, {-4, 4}, {-5, -4});
        d.bar(light, 2, {1, -1}, {7, 0});
        break;
    case Quill:
        d.facet(edge, {{-9, 9}, {-7, -3}, {2, -13}, {15, -15}, {12, 0}, {2, 8}});
        d.facet(light, {{-7, 7}, {-5, -2}, {3, -11}, {13, -13}, {10, -1}, {2, 6}});
        d.facet(accent, {{-7, 7}, {13, -13}, {10, -1}, {2, 6}});
        d.facet(edge, {{-7, -6}, {0, -5}, {-7, -2}});
        d.facet(edge, {{4, 1}, {13, -3}, {11, 1}});
        d.bar(bronze, 2, {-12, 12}, {8, -8});
        d.bar(light, 2, {-14, 14}, {-6, 6});
        d.bar(accent, 3, {-3, 13}, {14, 13});
        break;
    case Book:
        for (float s : {-1.f, 1.f}) {
            d.facet(edge, {{0, -9}, {16 * s, -14}, {16 * s, 11}, {0, 15}});
            d.facet(accent, {{0, -6}, {14 * s, -11}, {14 * s, 9}, {0, 13}});
            d.facet(light, {{0, -7}, {12 * s, -12}, {12 * s, 6}, {0, 10}});
            for (float y : {-2.f, 3.f})
                d.bar(bronze, 2, {3 * s, y}, {10 * s, y - 2});
        }
        d.bar(teal, 2, {0, -7}, {0, 12});
        break;
    case Anchor:
        d.inlay(accent, 3, {0, -8}, {0, 14});
        d.inlay(light, 3, {-9, -3}, {9, -3});
        for (float s : {-1.f, 1.f}) {
            d.inlay(accent, 3, {0, 13}, {11 * s, 6});
            d.facet(light, {{15 * s, 0}, {12 * s, 10}, {6 * s, 5}});
        }
        d.disc(accent, 0, -10, 5);
        d.disc(edge, 0, -10, 2.5f);
        break;
    case Factory:
        d.inlay(rust, 6, {-10, -14}, {-10, 9});
        d.bar(light, 3, {-13, -10}, {-7, -10});
        d.bar(edge, 14, {-15, 7}, {15, 7});
        d.bar(accent, 10, {-13, 7}, {13, 7});
        for (float x : {2.f, 14.f}) {
            d.facet(edge, {{x - 13, 1}, {x, -9}, {x, 1}});
            d.facet(light, {{x - 10, 2}, {x - 2, -5}, {x - 2, 2}});
        }
        for (float x : {-9.f, -2.f, 5.f})
            d.bar(edge, 5, {x, 5}, {x, 10});
        break;
    case Wheat:
        d.inlay(accent, 2, {0, -9}, {0, 16});
        d.gem(light, 0, -9, 4, 7);
        for (float y : {-8.f, -1.f, 6.f})
            for (float s : {-1.f, 1.f}) {
                d.facet(edge, {{0, y + 7}, {2 * s, y}, {12 * s, y - 4}, {9 * s, y + 4}});
                d.facet(s > 0 ? accent : light,
                        {{1 * s, y + 6}, {3 * s, y + 1}, {10 * s, y - 2}, {8 * s, y + 3}});
            }
        break;
    case Fish:
        d.facet(edge, {{-16, 0}, {-6, -10}, {4, -8}, {12, 0}, {4, 8}, {-6, 10}});
        d.facet(edge, {{5, 0}, {16, -10}, {16, 10}});
        d.facet(accent, {{7, 0}, {14, -6}, {14, 6}});
        d.facet(jade, {{-14, 0}, {-6, -8}, {3, -6}, {10, 0}, {3, 6}, {-6, 8}});
        d.facet(light, {{-14, 0}, {10, 0}, {3, 6}, {-6, 8}});
        d.disc(edge, -7, -1, 2.5f);
        d.facet(teal, {{-2, -2}, {5, -3}, {3, 3}});
        break;
    case Timber:
        for (float y : {-5.f, 6.f}) {
            d.inlay(bronze, 10, {-8, y + 3}, {13, y - 3});
            d.bar(accent, 2, {-8, y}, {13, y - 6});
            d.disc(edge, -8, y + 3, 7);
            d.facet(light, {{-13, y + 3}, {-10, y - 2}, {-6, y - 2}, {-3, y + 3}, {-6, y + 8}, {-10, y + 8}});
            d.gem(bronze, -8, y + 3, 3, 3);
        }
        break;
    case Iron:
    case Copper: {
        Color face = kind == Iron ? steel : rgb(0xff9a62);
        Color side = kind == Iron ? teal : rust;
        d.facet(edge, {{-16, 6}, {-12, -6}, {3, -13}, {12, -10}, {16, 3}, {3, 13}});
        d.facet(face, {{-14, 5}, {-10, -4}, {0, -1}, {3, 10}});
        d.facet(side, {{0, -1}, {11, -8}, {14, 2}, {3, 10}});
        d.facet(light, {{-10, -4}, {3, -11}, {11, -8}, {0, -1}});
        d.bar(side, 2, {-9, 1}, {-3, 3});
        d.bar(accent, 1.8f, {4, 2}, {10, -2});
        break;
    }
    case Salt:
        for (float x : {-9.f, 9.f, 0.f}) {
            float y = x == 0 ? -3 : 3;
            d.gem(edge, x, y, 7, 13);
            d.gem(light, x, y, 5, 11);
            d.facet(steel, {{x, y - 11}, {x + 5, y}, {x, y + 11}});
        }
        d.bar(accent, 2, {-10, 13}, {10, 13});
        break;
    case Sun:
        for (int i = 0; i < 8; i++) {
            constexpr vec2 rays[] = {{0, -16}, {11, -11}, {16, 0},  {11, 11},
                                     {0, 16},  {-11, 11}, {-16, 0}, {-11, -11}};
            vec2 r = rays[i], n = vec2(-r.y, r.x) * .18f;
            d.facet(i % 2 ? light : accent, {r * .5f + n, r, r * .5f - n});
        }
        d.disc(edge, 0, 0, 10);
        d.disc(accent, 0, 0, 8);
        d.bar(light, 2, {-6, 0}, {-2, -5});
        break;
    case Flag:
        d.inlay(light, 2.5f, {-11, -14}, {-11, 16});
        d.facet(edge, {{-11, -13}, {13, -10}, {13, 7}, {-11, 4}});
        d.facet(accent, {{-9, -11}, {11, -8}, {11, 5}, {-9, 2}});
        d.facet(bronze, {{1, -10}, {5, -9}, {1, 4}});
        d.gem(light, -11, -12, 4, 4);
        break;
    case Shield:
        d.facet(edge, {{-14, -10}, {0, -16}, {14, -10}, {11, 7}, {0, 16}, {-11, 7}});
        d.facet(accent, {{-12, -9}, {0, -14}, {12, -9}, {9, 6}, {0, 13}, {-9, 6}});
        d.facet(teal, {{-9, -7}, {0, -11}, {9, -7}, {7, 5}, {0, 10}, {-7, 5}});
        d.facet(jade, {{-9, -7}, {0, -11}, {0, 10}, {-7, 5}});
        d.bar(light, 3, {-7, 4}, {7, -6});
        break;
    case Compass:
        d.disc(edge, 0, 0, 14);
        d.disc(accent, 0, 0, 12);
        d.disc(teal, 0, 0, 10);
        d.gem(light, 0, 0, 16, 3);
        d.gem(light, 0, 0, 3, 16);
        d.facet(rust, {{-4, -3}, {11, -12}, {4, 3}});
        d.facet(light, {{-4, -3}, {-11, 12}, {4, 3}});
        d.gem(edge, 0, 0, 3, 3);
        break;
    case City:
        for (float x : {-10.f, 10.f, 0.f}) {
            float y = x == 0 ? -12 : x < 0 ? -5 : -8;
            d.inlay(x == 0 ? accent : steel, 8, {x, y}, {x, 13});
            d.bar(light, 2, {x - 4, y}, {x + 4, y});
            for (float b = y + 4; b < 10; b += 6)
                d.bar(teal, 3, {x - 2, b}, {x + 2, b});
        }
        d.bar(light, 3, {0, -16}, {0, -11});
        break;
    case Hammer:
        d.inlay(bronze, 5, {-11, 13}, {7, -8});
        d.bar(accent, 2, {-12, 11}, {3, -6});
        d.facet(edge, {{-9, -11}, {0, -16}, {15, -3}, {8, 6}, {-3, -5}});
        d.facet(steel, {{-6, -11}, {0, -14}, {12, -3}, {8, 3}, {-2, -6}});
        d.bar(light, 3, {0, -13}, {10, -4});
        d.bar(accent, 4, {13, -5}, {6, 3});
        break;
    }
}
} // namespace globe
