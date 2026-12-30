#include "portrait.hpp"

namespace globe {
void portrait(Ink& ui, Box box, const Dynasty::Person& person, Color accent, bool crown) {
    // Miniature on a 100-unit die. Keep facial features legible at ledger sizes.
    float unit = std::min(box.w, box.h) / 100.f;
    if (unit <= 0 || person.name.empty())
        return;
    auto point = [&](float x, float y) { return box.center() + vec2(x - 50, y - 50) * unit; };
    auto disc = [&](float x, float y, float r, Color c) { ui.circle(point(x, y), r * unit, c); };
    auto stroke = [&](float x, float y, float a, float b, float w, Color c) {
        ui.line(point(x, y), point(a, b), c, w * unit);
    };
    auto facet = [&](float x, float y, float a, float b, float u, float v, Color c) {
        ui.triangle(point(x, y), point(a, b), point(u, v), c);
    };
    constexpr Color skin[]{rgb(0x794635), rgb(0x9f5d42), rgb(0xbf7952),
                           rgb(0xd99869), rgb(0xedb888), rgb(0xf6c999)};
    constexpr Color hair[]{rgb(0x1d1922), rgb(0x35212a), rgb(0x4b2d26),
                           rgb(0x813922), rgb(0x96582f), rgb(0xc28b46)};
    constexpr Color eyes[]{rgb(0x46282a), rgb(0x8c4c22), rgb(0x427665), rgb(0x386585)};
    Color tone = skin[person.expression(3) / 2];
    Color locks = person.age >= 55 ? rgb(0xa6a0a1) : hair[person.expression(4) / 2];
    Color iris = eyes[person.expression(5) / 3];
    float jaw = 6 + person.expression(6) * .65f;
    float curl = person.expression(7);
    Color shade = alpha(rgb(0x551b25), 80);
    disc(50, 50, 49, ink);
    disc(50, 50, 47, crown ? gold : accent);
    disc(50, 50, 45, ink);
    disc(50, 50, 42, alpha(accent, 74));
    for (float sign : {-1.f, 1.f}) {
        ui.diamond(point(50 + sign * 36, 45), unit * 3, gold);
        disc(50 + sign * 16, 44 + curl, 10, locks);
        disc(50 + sign * 17, 43, 9, locks);
        disc(50 + sign * 18, 49, 5, tone);
    }
    // Mantle, high collar and enamel clasp.
    facet(16, 76, 50, 59, 84, 76, accent);
    facet(16, 76, 50, 94, 84, 76, accent);
    facet(16, 76, 50, 94, 50, 59, alpha(ink, 104));
    for (float sign : {-1.f, 1.f}) {
        facet(50, 85, 50 + sign * 20, 64, 50, 70, paper);
        stroke(50 + sign * 22, 68, 50, 86, 2, gold);
    }
    ui.diamond(point(50, 86), 5 * unit, gold);
    ui.diamond(point(50, 86), 3 * unit, ink);
    stroke(50, 60, 50, 73, 16, tone);
    facet(42, 65, 58, 65, 42, 73, shade);
    disc(50, 38, 23, locks);
    disc(50, 43, 19, tone);
    for (float sign : {-1.f, 1.f}) {
        float cheek = 50 + sign * 18;
        facet(50, 43, cheek, 47, 50, 69, tone);
        facet(cheek, 47, 50 + sign * jaw, 63, 50, 69, tone);
        facet(50 + sign * jaw, 63, cheek, 47, 50 + sign * 10, 57, shade);
        float eye = 50 + sign * 8;
        stroke(eye - 4, 47, eye + 4, 47, 3, paper);
        disc(eye, 47, 2.7f, iris);
        disc(eye, 47, 1.5f, ink);
        stroke(eye - sign * 4, 43, eye + sign * 5, 41, 2.5f, locks);
        disc(50 + sign * 15, 30, 7 + curl * .3f, locks);
    }
    facet(50, 47, 50, 55, 54, 55, shade);
    stroke(45, 59, 55, 59, 2, rgb(0x843d35));
    facet(30, 34, 52, 22, 63, 31, locks);
    facet(30, 34, 42, 38, 62, 30, locks);
    if (person.age >= 45)
        for (float sign : {-1.f, 1.f})
            facet(50 + sign * 20, 34, 50 + sign * 15, 37, 50 + sign * 18, 46, dim);
    if (crown) {
        for (float x : {36.f, 50.f, 64.f}) {
            float tip = x == 50 ? 6 : 12;
            facet(x, tip, x - 7, 25, x + 7, 25, gold);
            facet(x, tip, x, 25, x + 7, 25, paper);
        }
        stroke(31, 26, 69, 26, 5, gold);
        ui.diamond(point(50, 23), 5 * unit, ink);
        ui.diamond(point(50, 23), 3 * unit, accent);
    }
}
} // namespace globe
