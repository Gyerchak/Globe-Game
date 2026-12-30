#include "portrait.hpp"
#include <tuple>

namespace globe {
namespace {
Color blend(Color a, Color b, float t) {
    Color result = 255;
    for (int shift : {24, 16, 8}) {
        float x = (a >> shift) & 255, y = (b >> shift) & 255;
        result |= unsigned(x + (y - x) * t + .5f) << shift;
    }
    return result;
}

// A miniature uses the same solid texel as Ink::triangle. Interpolating pigment
// across each fan gives the face and the burnished frame their light falloff.
struct Miniature {
    Ink& ui;
    vec2 origin;
    float scale;
    void vertex(vec2 p, Color c) { ui.vertices.push_back({origin + scale * p, vec2(2.f / Ink::side), c}); }
    void oval(float x, float y, float w, float h, Color light, Color edge, int count = 12) {
        vec2 center(x, y), size(w, h), focus = center - size * vec2(.26f, .32f);
        float angle = 6.2831853f / count;
        vec2 rot(std::cos(angle), std::sin(angle)), d(1, 0);
        for (int i = 0; i < count; ++i) {
            vec2 e(d.x * rot.x - d.y * rot.y, d.y * rot.x + d.x * rot.y);
            vertex(focus, light);
            vertex(center + size * d, edge);
            vertex(center + size * e, edge);
            d = e;
        }
    }
    void wash(vec2 focus, Color light, Color edge, std::initializer_list<vec2> contour) {
        vec2 last = *(contour.end() - 1);
        for (auto p : contour) {
            vertex(focus, light);
            vertex(last, edge);
            vertex(p, edge);
            last = p;
        }
    }
    // A tapered brush stroke follows a quadratic curve.
    void stroke(vec2 start, vec2 control, vec2 end, float width, Color color) {
        vec2 span = end - start;
        vec2 normal = glm::normalize(vec2(-span.y, span.x)) * width * .5f;
        vec2 upper = start, lower = start;
        for (int i = 1; i <= 6; ++i) {
            float t = i / 6.f, s = 1 - t;
            vec2 p = s * s * start + 2 * s * t * control + t * t * end, offset = normal * (4 * s * t);
            if (i > 1) {
                vertex(upper, color);
                vertex(lower, color);
                vertex(p + offset, color);
            }
            if (i < 6) {
                vertex(p + offset, color);
                vertex(lower, color);
                vertex(p - offset, color);
            }
            upper = p + offset;
            lower = p - offset;
        }
    }
};
} // namespace
void portrait(Ink& ui, Box box, const Dynasty::Person& person, Color accent, bool crown) {
    float scale = std::min(box.w, box.h) / 100.f;
    if (scale <= 0 || person.name.empty())
        return;
    Miniature m{ui, box.center() - vec2(50 * scale), scale};
    constexpr Color black = rgb(0x190f17), bronze = rgb(0x733e22), brass = rgb(0xe0a44c),
                    pearl = rgb(0xffedb5);
    float youth = std::clamp((20 - person.age) / 18.f, 0.f, 1.f);
    float silver = std::clamp((person.age - 36) / 34.f, 0.f, 1.f);
    float curl = person.expression(7);
    float jaw = 9 + person.expression(6) * .7f;
    float chin = 69 - 4 * youth;
    Color skin = blend(rgb(0x844835), rgb(0xffc694), person.expression(3) * .1f);
    Color shade = blend(skin, rgb(0x3c1419), .67f), blush = blend(skin, rgb(0xaf3523), .38f);
    Color sun = blend(skin, rgb(0xffe6bc), .43f);
    Color hair =
        blend(blend(rgb(0x211522), rgb(0xcd7734), person.expression(4) * .1f), rgb(0xd0c7ae), silver);
    Color dark = blend(hair, black, .65f), shine = blend(hair, pearl, .36f);
    constexpr Color irises[]{rgb(0x422624), rgb(0x955523), rgb(0x52745f), rgb(0x437898)};
    Color iris = irises[person.expression(5) / 3];
    Color robe = blend(accent, ink, .5f);
    bool longHair = person.genes[7][0] >= 3;
    bool beard = person.age >= 27 && !longHair;
    bool swept = curl < 5;
    float brow = person.genes[5][0] * .7f;
    float spacing = (person.expression(5) - 5) * .24f;
    // Cast rim, recessed enamel and gilded side ornaments.
    for (auto [radius, light, edge] : {std::tuple{49, bronze, black},
                                       {48, pearl, bronze},
                                       {46, black, black},
                                       {45, brass, pearl},
                                       {44, blend(accent, ink, .26f), rgb(0x11151e)}})
        m.oval(50, 50, radius, radius, light, edge, 48);
    for (float side : {-1.f, 1.f}) {
        float x = 50 + side * 37;
        m.wash({x, 48}, pearl, brass, {{x, 40}, {x + 2.6f, 48}, {x, 56}, {x - 2.6f, 48}});
        for (float y : {36.f, 60.f})
            m.oval(x, y, 1.3f, 1.3f, pearl, brass, 8);
    }

    m.oval(51, 37, 24, 24, hair, black, 26);
    for (float side : {-1.f, 1.f}) {
        float x = 51 + side * 19;
        for (int i = 0; i < (longHair ? 6 : (swept ? 2 : 4)); ++i) {
            float y = 35 + 6 * i;
            float dx = x + side * (i % 2) * curl * .24f;
            m.oval(dx, y, 5 + curl * .32f, 9, hair, dark);
            m.stroke({dx + side * 2, y - 6}, {dx - side * 5, y}, {dx + side * 2, y + 7}, 1.7f, shine);
        }
    }

    // Velvet mantle, linen collar and chain of office.
    m.wash({39, 75}, robe, ink,
           {{15, 76},
            {21, 70},
            {40, 62},
            {62, 62},
            {80, 70},
            {85, 76},
            {78, 84},
            {68, 90},
            {58, 93},
            {50, 94},
            {42, 93},
            {32, 90},
            {22, 84}});
    m.wash({46, 72}, skin, shade, {{39, 54}, {61, 54}, {62, 68}, {48, 80}, {37, 68}});
    for (float side : {-1.f, 1.f}) {
        float x = 50 + side * 20;
        m.wash({50 + side * 10, 72}, paper, rgb(0x93806a),
               {{x, 61}, {50 + side * 11, 64}, {48, 79}, {50 + side * 6, 84}, {x, 72}});
        for (int i = 0; i < 4; i++)
            m.stroke({x - side * i * 2, 63}, {x - side * (i + 3), 73}, {50 + side * (10 - i), 81}, 1,
                     alpha(black, 96));
        m.stroke({x + side * 5, 68}, {x, 79}, {49, 87}, 3, brass);
        m.stroke({x + side * 4, 68}, {x, 78}, {49, 86}, 1, pearl);
        for (int i = 0; i < 3; i++)
            m.stroke({x + side * (3 + i), 72}, {x + side * (6 - i), 76},
                     {x + side * (7 - 4 * i), 84 + i * 2.f}, 2, robe);
    }
    m.oval(49, 87, 5, 5, pearl, bronze);
    m.oval(49, 87, 3, 3, accent, ink);

    // Three-quarter view. The distant eye and temple are foreshortened.
    m.oval(69, 47, 4.6f, 7, skin, shade);
    m.stroke({67, 49}, {72, 39}, {70, 51}, 2, shade);
    m.wash({41, 39}, sun, shade,
           {{30, 33},
            {38, 24},
            {56, 23},
            {69, 32},
            {68, 48},
            {61 + jaw * .38f, 55},
            {49 + jaw, 61},
            {52, chin - 1},
            {46, chin},
            {40, chin - 1},
            {45 - jaw * .8f, 59},
            {29, 50},
            {29, 41}});
    m.oval(44, 34, 14, 9, sun, alpha(skin, 0), 20);
    float eyeY = 44 + 2 * youth;
    for (float side : {-1.f, 1.f}) {
        bool near = side > 0;
        float x = (near ? 54 : 36) + side * spacing, y = eyeY + (near ? 0 : .7f), r = near ? 5 : 3.9f;
        m.oval(x + side * 1.6f, y + 7, near ? 10 : 5, 8, blush, alpha(blush, 0));
        m.oval(x, y - 1, r + 2, 5, shade, alpha(shade, 0));
        m.stroke({x - r, y}, {x, y - 2}, {x + r, y}, 2.4f + youth, blend(sun, paper, .4f));
        m.oval(x - .4f, y - .8f, 1.88f, 1.67f, iris, black, 10);
        m.oval(x - .6f, y - .8f, .92f, 1.2f, black, black, 8);
        m.oval(x - 1, y - 1.5f, .67f, .62f, paper, paper, 6);
        m.stroke({x - r, y}, {x, y - 4}, {x + r, y - .5f}, 1.15f, black);
        m.stroke({x - r, y + 1}, {x, y + 3}, {x + r, y}, 1, shade);
        m.stroke({x - side * (r + 1), y - 3}, {x, y - 6 - brow}, {x + side * (r + 2), y - 2 - brow},
                 3.2f - brow * .36f, dark);
        m.stroke({x - r, y + 4}, {x, y + 3}, {x + r, y + 1}, 1.2f, sun);
        if (person.age >= 42)
            m.stroke({x - r, y + 3}, {x, y + 5}, {x + r, y + 2}, 1, shade);
    }
    m.wash({43, 51}, sun, skin, {{44, 40}, {46, 46}, {47, 53}, {41, 53}, {40, 52}});
    m.stroke({46, 42}, {46, 50}, {50, 54}, 2.8f, shade);
    m.stroke({40, 52}, {44, 56}, {49, 53}, 2.2f, shade);
    m.stroke({41, 52}, {43, 51}, {45, 52}, 1.5f, sun);
    m.stroke({49, 53}, {53, 56}, {54, 61}, 1.3f, alpha(shade, 160));
    m.oval(46, 63, 6, 3, skin, alpha(skin, 0));
    m.stroke({39, 58}, {45, 55}, {52, 58}, 2, blush);
    m.stroke({40, 58}, {45, 61}, {51, 58}, 2.1f, blush);
    m.stroke({38, 58}, {46, 58}, {53, 57.6f}, 1.4f, rgb(0x5b2223));
    m.stroke({42, 59}, {45, 60}, {48, 59}, 1, sun);
    if (beard) {
        float tip = chin + 2 + curl * .89f;
        m.wash({46, 66}, hair, dark,
               {{45 - jaw * .8f, 56},
                {41, 63},
                {49, 63},
                {57, 59},
                {67, 47},
                {63, 61},
                {53, tip - 1},
                {46, tip},
                {39, tip - 3}});
        for (float side : {-1.f, 1.f}) {
            m.stroke({45, 56}, {45 + side * 5, 54}, {45 + side * 10, 61}, 3.7f, dark);
            for (int i = 1; i < 4; ++i)
                m.stroke({46 + side * i * 3, 63}, {46 + side * i * 2, 68}, {46 + side * i, tip - i}, 1.1f,
                         blend(hair, shine, .58f));
        }
    }
    if (person.age >= 42)
        for (float y : {34.f, 36.f})
            m.stroke({35, y}, {45, y - 1}, {54, y}, .85f, alpha(shade, 116));

    if (longHair) {
        m.oval(70, 53, 1.3f, 1.5f, pearl, brass, 8);
        m.oval(70, 57, 1.85f, 2.7f, paper, brass, 10);
    }

    // Comb straight hair back from the part. Tight curls form a deeper fringe.
    if (swept) {
        m.oval(51, 23, 22, 10, hair, dark, 22);
        for (float side : {-1.f, 1.f}) {
            float outer = 50 + side * 23;
            m.stroke({43, 18}, {50 + side * 18, 15}, {outer, 35}, 11, hair);
            for (int i = 0; i < 4; i++)
                m.stroke({43, 17.f + i * 3}, {50 + side * 16, 13.f + i * 4}, {outer, 29.f + 3 * i}, 1.6f,
                         i % 2 ? dark : shine);
        }
    } else
        for (int i = 0; i < 4; ++i) {
            float x = 32 + 10 * i, y = (crown ? 26.f : 21.f) + std::abs(i - 1) * 1.5f + (i % 2) * .3f * curl;
            m.oval(x, y, 8 + curl * .27f, 8, hair, dark, 16);
            m.stroke({x - 8, y + 3}, {x - 4, y - 8}, {x + 7, y - 3}, 1.7f, shine);
            m.stroke({x - 7, y + 6}, {x - 3, y - 3}, {x + 8, y - 1}, 1, hair);
        }
    m.stroke({56, 24}, {68, 28}, {66, 47}, 7, dark);
    m.stroke({57, 24}, {69, 29}, {67, 44}, 2, shine);
    if (crown) {
        for (int i = -2; i <= 2; ++i) {
            float x = 49 + i * 9, y = 9 + std::abs(i) * 2.f;
            m.wash({x - 1, 18}, pearl, brass, {{x, y}, {x + 6, 25}, {x - 6, 25}});
            m.oval(x, y, 2, 2, pearl, bronze, 8);
        }
        m.wash({41, 21}, pearl, bronze,
               {{28, 21}, {44, 18}, {59, 19}, {70, 22}, {69, 29}, {51, 26}, {39, 26}, {29, 28}});
        m.stroke({29, 27}, {48, 22}, {70, 28}, 2, pearl);
        for (int i = -2; i <= 2; ++i) {
            float x = 46 + i * 8, y = 22 + .5f * i * i;
            float r = i == 0 ? 3.5f : 1.75f;
            m.oval(x, y, r, r, i == 0 ? accent : pearl, i == 0 ? ink : brass, 8);
        }
    }
}
} // namespace globe
