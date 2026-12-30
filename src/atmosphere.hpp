#pragma once
#include "planet.hpp"
#include <algorithm>
#include <cmath>
#include <numbers>
#include <stdexcept>

namespace globe {
// Display estimates for a single hex. Wind speed and height use simulation units.
struct Atmosphere {
    int hour, minute, temperature, humidity, pressure, windSpeed, altitude;
    bool daylight;
    std::string_view windFrom, season, phase, terrain;
    Planet::Weather weather;
    bool operator==(const Atmosphere&) const = default;
};

inline Atmosphere observe(const Planet& p, int id) {
    if (id < 0 || id >= Planet::size || p.cells.size() != Planet::size)
        throw std::out_of_range("Expected a valid planet cell");
    const auto& c = p.cells[id];
    int x = id % Planet::w, y = id / Planet::w;
    int altitude = c.elevation - p.seaLevel;
    int relief = 0, water = 0;
    auto sample = [&](int col, int row) {
        const auto& n = p.cells[Planet::index(col, row)];
        if (!n.land())
            ++water;
        else
            relief = std::max(relief, std::abs(n.elevation - c.elevation));
    };
    sample(x - 1, y);
    sample(x + 1, y);
    int left = x - 1 + (y & 1);
    for (int row : {y - 1, y + 1})
        if (row >= 0 && row < Planet::h) {
            sample(left, row);
            sample(left + 1, row);
        }
    auto terrain = !c.land()        ? "Ocean"
                   : altitude > 72  ? "Mountains"
                   : water          ? "Coast"
                   : relief >= 12   ? "Hills"
                   : altitude >= 40 ? "Uplands"
                                    : "Plains";

    // Local solar time follows the center of the staggered hex, without civil time zones.
    constexpr double pi = std::numbers::pi;
    double longitude = (x + .5 + .5 * (y & 1)) / Planet::w - .5;
    double latitude = (.5 - (y + .5) / Planet::h) * pi;
    int offset = int(std::round(longitude * 1440));
    int minutes = (int(p.ticks % Planet::day) * 10 + offset + 1440) % 1440;
    int localYearMinute =
        (int(p.ticks % Planet::year) * 10 + offset + Planet::year * 10) % (Planet::year * 10);
    int month = localYearMinute / (Planet::month * 10);
    constexpr std::string_view seasons[]{"Winter", "Spring", "Summer", "Autumn"};
    int season = ((month + 1) / 3 + (latitude < 0 ? 2 : 0)) % 4;

    // Match the simulation's January and July solar extrema on its 360-day calendar.
    double declination = -23.44 * pi / 180 * std::cos(2 * pi * (p.ticks % Planet::year) / Planet::year);
    double angle = 2 * pi * (minutes - 720) / 1440;
    double mean = std::sin(latitude) * std::sin(declination);
    double swing = std::cos(latitude) * std::cos(declination);
    bool daylight = mean + swing * std::cos(angle) > 0;
    auto phase = mean > swing ? "Polar day" : mean < -swing ? "Polar night" : daylight ? "Day" : "Night";

    // Cell temperature already includes seasonal, elevation and frontal effects.
    // Peak warmth lags solar noon by three hours. Clouds and water damp that swing.
    double amplitude = !c.land() ? 2. : water ? 5. : 9.;
    int warming = int(std::round(amplitude * swing * (1 - .007 * c.cloud) * std::cos(angle - pi / 4)));
    int temperature = c.temperature + warming;
    int moisture = c.land() ? 22 + c.soil / 4 + c.forest / 8 + 2 * water : 72;
    int humidity = std::clamp(moisture + c.cloud / 3 + c.rain / 3 - 2 * warming, 5, 100);
    auto weather = c.weather;
    if (weather == Planet::Weather::Rain || weather == Planet::Weather::Snow)
        weather = temperature <= 0 ? Planet::Weather::Snow : Planet::Weather::Rain;

    // Wind vectors point east and south. Bearings name the direction of origin.
    constexpr std::string_view compass[]{"N", "NE", "E", "SE", "S", "SW", "W", "NW"};
    int bearing = int(std::round(std::atan2(-double(c.windX), double(c.windY)) * 4 / pi));
    int speed = int(std::round(std::hypot(c.windX, c.windY) * (1 + .03 * warming)));
    return {minutes / 60,
            minutes % 60,
            temperature,
            humidity,
            c.pressure - warming / 3,
            speed,
            altitude,
            daylight,
            speed ? compass[(bearing + 8) % 8] : "Calm",
            seasons[season],
            phase,
            terrain,
            weather};
}
} // namespace globe
