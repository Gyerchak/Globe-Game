#include "../src/map.hpp"
#include <cassert>
#include <iostream>
using namespace globe;
int main() {
    Camera c;
    c.frame({640, 380}, 760);
    auto sweden = c.project(normal(18.07, 59.33)), cape = c.project(normal(18.42, -33.92));
    assert(sweden && cape && sweden->y > 0 && cape->y < 760 && sweden->y < cape->y);
    assert(!c.pick({0, 0}) && !c.project(-c.out));
    for (float a : {.0014f, .12f, .75f, 2.3f, 11.f, 28.f})
        for (float lat : {-89.9f, -45.f, 0.f, 80.f}) {
            c.lat = lat;
            c.lon = 179.9f;
            c.roll = .9f;
            c.altitude = a;
            c.pan = {-.19, .05};
            c.frame({640, 380}, 760);
            for (int i = -5; i <= 5; i++) {
                vec2 p = c.center + vec2(i * 15, i * 10) * std::min(1.f, c.radius() / 110.f);
                auto n = c.pick(p);
                assert(n && glm::distance(*c.project(*n), p) < .25f);
            }
        }
    c.zoom(15);
    assert(c.target == 28.f);
    c.update(1.f);
    assert(c.altitude == 28.f && c.radius() > 30);
    c.zoom(-30);
    assert(c.target == .0014f);
    std::cout << "Camera projection, visibility, roll, pan, dateline and inverse picking passed\n";
}
